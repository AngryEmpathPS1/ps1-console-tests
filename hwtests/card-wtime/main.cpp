/*
 * card-wtime - AN OFFICIAL MEMORY CARD'S WRITE, BYTE BY BYTE: each byte's /ACK time and pulse (zero-reach, 2026-12-17; owner
 * AngryEmpath). src/psx.js CARD_TIMING: "A write's and Get ID's bytes: unmeasured (cards here are read only) - the data bytes'":
 * the core times a write's bytes as a read's. hwtests/card-commit's one write line on the SCPH-1001's Sony card (2026-12-09, a
 * poll loop as wide as the effect) read the address byte ~80 cycles later than the core and 5Dh ~36 earlier. Mode 1 here: the
 * target sector read (its 128 bytes kept), then eight times: a timed READ of it and a timed WRITE of the same 128 bytes back (the
 * card's contents never change), 30 ms apart (an official card is busy ~9.9 ms after a write). Every byte as hwtests/card-fetch2:
 * written, then JOY_STAT polled against Timer 2 until its /ACK - the level (bit 7) or the latch (bit 9) - and the pulse's end.
 * Printed in card-fetch2's form, a block for the read and one for the write, then the sector read back against what it held.
 * Everything else is card-commit's, unchanged: its guard, its orders block (experiments/card-commit-job.js runs it:
 * --exe=card-wtime), its modes 0, 2 and 3.
 *
 * (card-commit's own header follows.) card-commit - WHEN A MEMORY CARD KEEPS WHAT IS WRITTEN TO IT, AND WHAT IT SAYS TO A SECTOR
 * NUMBER PAST 3FFh (external audit 2026-12-09, findings F and E; owner AngryEmpath).
 *
 * *** FOR A SACRIFICIAL CARD ONLY, IN SLOT 2 (or slot 1 when the orders say so). IT WRITES TO THE CARD. *** It reads the card's header and directory first and
 * REFUSES a card with any directory entry in use (a save), or with no "MC" header (unless the orders say the whole card read
 * back uniform); it never writes a slot the orders do not name. Still: back the whole card up first - experiments/card-commit-job.js does that,
 * verifies the backup, and puts the card back. It writes sector 3F0h (a data frame of the 15th block) and puts it back as read.
 * An invalid sector is only WRITTEN when the orders ask (eWrites): a card that wraps would take it on frame 0 or 3FFh.
 *
 * F, a write (81h 57h 00h 00h MSB LSB, 128 data, checksum, 00h 00h 00h) broken in a known way, then the sector read back after
 * a 100 ms settle: "new" bytes are the broken write's, "old" the sector's before it. Trials: a bad checksum, and a deselect after
 * N bytes past the address (1, 64, 127, 128 = all the data, 129 = the checksum, 130 = 5Ch, 131 = 5Dh), with a good write last.
 * Beside them: each write byte's /ACK time (unmeasured), how long after a write the card answers again, and the FLAG byte.
 * E: reads of 3FFh, 400h, 401h, 8000h, FFFFh (every byte until the card stops /ACKing), then writes of 400h and FFFFh.
 *
 * SIO0 by hand as hwtests/card-io (psx-spx "Memory Card Read/Write Commands"), interrupts off, every wait bounded.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <stdio.h>

#define JOY_DATA 0x1F801040
#define JOY_STAT 0x1F801044
#define JOY_MODE 0x1F801048
#define JOY_CTRL 0x1F80104A
#define JOY_BAUD 0x1F80104E
#define LIMIT 600000
#define REPS 8
#define NB 140
#define SLOT (orders.slot & 1u)   /* 1: slot 2, the default */
#define TARGET (orders.target)
#define IMG 0x800C0000u      /* mode 3: the card as it should be, loaded as a data-only exe */
#define DUMP 0x800E0000u     /* mode 2: every frame's 128 data bytes, for the PC to fetch */

struct Orders {
    uint32_t magic;          /* 'CMMT' 544D4D43h */
    uint32_t mode;           /* 0: the directory and E reads, nothing written; 1: the F test; 2: a raw dump; 3: write back what differs from IMG */
    uint32_t pcChecked;      /* the PC read the whole card, kept it and judged it expendable: no directory guard here */
    uint32_t eWrites;        /* also write sectors 400h and FFFFh (a card that wraps takes them on frames 0 and 3FFh) */
    uint32_t target;         /* the F test's sector */
    uint32_t slot;           /* 0: slot 1, 1: slot 2 */
    uint32_t endMagic;       /* 'ENDC' 43444E45h */
};
__attribute__((used)) volatile struct Orders orders = { 0x544D4D43u, 1, 0, 0, 0x3F0u, 1u, 0x43444E45u };

static inline uint16_t t2() { return read16(0x1F801120); }
static void wait(uint32_t cycles) { uint32_t e = 0; uint16_t last = t2(); while (e < cycles) { const uint16_t n = t2(); e += (uint16_t)(n - last); last = n; } }
static void waitMs(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) wait(33869); }

static uint32_t gAckT;          /* cycles from the last byte's write to its /ACK being seen (coarse: the poll loop) */
static int gReply;              /* the last byte's reply, kept when no /ACK followed it */
/* One byte out, its reply back; -1: no reply, or no /ACK where one was awaited. */
static int sendByte(uint8_t tx, bool last) {
    while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
    write16(JOY_CTRL, 0x1013 | (SLOT << 13));
    const uint16_t t0 = t2();
    write8(JOY_DATA, tx);
    uint32_t e = 0; uint16_t lastT = t0;
    int reply = -1;
    bool sawAck = false;
    gAckT = 0;
    for (;;) {
        const uint32_t st = read32(JOY_STAT);
        const uint16_t n = t2(); e += (uint16_t)(n - lastT); lastT = n;
        if (reply < 0 && (st & 2)) reply = read8(JOY_DATA);
        if (!sawAck && ((st & 0x80) || (st & 0x200))) { sawAck = true; gAckT = e; }
        if (reply >= 0 && (last || (sawAck && !(st & 0x80)))) break;
        if (e > (last ? 4000u : LIMIT)) break;
    }
    if (reply < 0 && (read32(JOY_STAT) & 2)) reply = read8(JOY_DATA);
    gReply = reply;
    if (!last && !sawAck) return -1;
    return reply;
}
static void select_() {
    write16(JOY_CTRL, 0x0040);
    write16(JOY_MODE, 0x000D);
    write16(JOY_BAUD, 0x0088);
    write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x0003 | (SLOT << 13));
    wait(1500);
}
static void deselect_() { write16(JOY_CTRL, 0x0000); }

static uint8_t gFlag, gEnd;
/* The write's data-phase /ACK times, and the three bytes after. */
static uint32_t gAckMin, gAckMax, gAckSum, gAckCmd, gAck5C, gAck5D, gAckAddr;

/*
 * A write of `d` to `frame`, stopped after `after` bytes past the address (132 = whole; 0..127 data, then CHK, 5Ch, 5Dh, end).
 * Returns the bytes sent past the address that got their reply, or -1 if the card did not take the header.
 */
static int writeFrame(uint32_t frame, const uint8_t *d, int after, bool badSum) {
    const uint8_t msb = (uint8_t)(frame >> 8), lsb = (uint8_t)frame;
    select_();
    const uint8_t head[6] = { 0x81, 0x57, 0x00, 0x00, msb, lsb };
    for (int i = 0; i < 6; i++) {
        const int r = sendByte(head[i], false);
        if (r < 0) { deselect_(); return -1; }
        if (i == 1) gFlag = (uint8_t)r;
        if (i == 5) gAckAddr = gAckT;
    }
    gAckMin = 0xFFFFFFFFu; gAckMax = 0; gAckSum = 0;
    uint8_t x = msb ^ lsb;
    for (int i = 0; i < 128; i++) x ^= d[i];
    if (badSum) x ^= 0x01;
    int sent = 0;
    gEnd = 0;
    while (sent < after) {
        const uint8_t tx = sent < 128 ? d[sent] : sent == 128 ? x : 0x00;
        const bool end = sent == 131;
        const int r = sendByte(tx, end);
        if (r < 0) break;
        if (sent < 128) { if (gAckT < gAckMin) gAckMin = gAckT; if (gAckT > gAckMax) gAckMax = gAckT; gAckSum += gAckT; }
        if (sent == 128) gAckCmd = gAckT;
        if (sent == 129) gAck5C = gAckT;
        if (sent == 130) gAck5D = gAckT;
        if (end) gEnd = (uint8_t)r;
        sent++;
    }
    deselect_();
    return sent;
}

/* A read, every byte kept until the card stops /ACKing or 140 are in. Returns how many replies came. */
static uint8_t gRaw[140];
static int readRaw(uint32_t frame) {
    const uint8_t msb = (uint8_t)(frame >> 8), lsb = (uint8_t)frame;
    for (int i = 0; i < 140; i++) gRaw[i] = 0xEE;
    select_();
    const uint8_t head[6] = { 0x81, 0x52, 0x00, 0x00, msb, lsb };
    int n = 0;
    for (; n < 140; n++) {
        const bool last = n == 139;
        const uint8_t tx = n < 6 ? head[n] : 0x00;
        const int r = sendByte(tx, last);
        if (r < 0) {                       /* no /ACK: this reply is the card's last */
            if (gReply >= 0) { gRaw[n] = (uint8_t)gReply; n++; }
            break;
        }
        gRaw[n] = (uint8_t)r;
    }
    deselect_();
    return n;
}
/* The frame's 128 bytes into out; true when the card answered a whole good read. The checksum and 47h are checked. */
static bool readFrame(uint32_t frame, uint8_t *out) {
    for (int t = 0; t < 3; t++) {
        const int n = readRaw(frame);
        if (n == 140 && gRaw[139] == 0x47) {
            uint8_t x = (uint8_t)((frame >> 8) ^ frame);
            for (int i = 0; i < 128; i++) { out[i] = gRaw[10 + i]; x ^= out[i]; }
            if (x == gRaw[138]) { gFlag = gRaw[1]; return true; }
        }
        waitMs(30);
    }
    return false;
}
static bool writeGood(uint32_t frame, const uint8_t *d) {
    for (int t = 0; t < 3; t++) {
        const int s = writeFrame(frame, d, 132, false);
        const uint8_t end = gEnd;
        waitMs(100);
        if (s == 132 && end == 0x47) return true;
    }
    return false;
}
static bool same(const uint8_t *a, const uint8_t *b) { for (int i = 0; i < 128; i++) if (a[i] != b[i]) return false; return true; }

static uint8_t gBase[128], gTry[128], gBack[128], gOrig[128], gZero[128], gLast[128], gTmp[128];

/*
 * THE WHOLE CARD AS IT ANSWERS: each frame's 128 data bytes, whatever its checksum byte says (a third-party card on the PSone,
 * 2026-12-09, computed frames 1FFh up without the address's high byte, so a checked read refused half the card). Whether the
 * bytes are right is the PC's to judge, by reading twice. Returns how many frames did not come back whole.
 */
static int dumpAll(uint8_t *dst) {
    int broken = 0;
    for (uint32_t f = 0; f < 1024; f++) {
        int n = 0;
        for (int t = 0; t < 3; t++) { n = readRaw(f); if (n == 140 && gRaw[139] == 0x47) break; waitMs(30); }
        if (n != 140 || gRaw[139] != 0x47) broken++;
        for (int i = 0; i < 128; i++) dst[f * 128 + i] = gRaw[10 + i];
    }
    return broken;
}
static uint32_t fnv(const uint8_t *p, uint32_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }

/* One broken write against the base sector, and what the sector holds afterwards. */
static void trial(int k, int after, bool badSum) {
    if (!writeGood(TARGET, gBase)) { printf("trial %d: could not set the base sector\n", k); return; }
    for (int i = 0; i < 128; i++) gTry[i] = (uint8_t)(gBase[i] ^ (0x80 | k));
    const int sent = writeFrame(TARGET, gTry, after, badSum);
    const uint8_t flagW = gFlag, end = gEnd;
    waitMs(100);
    /* The read back is taken RAW: a third-party card on the PSone (2026-12-09) answered every read after a broken write with a
     * checksum that did not match its data, so a checked read threw the evidence away. chk: the byte the card sent; sum: what
     * this sector's address and data give. Read twice, 1 s apart (a late commit would move the counts). */
    for (int pass = 0; pass < 2; pass++) {
        const int n = readRaw(TARGET);
        if (n != 140) { printf("F trial %d after=%d bad=%d: sent=%d end=%02x flag_w=%02x; read %d broken, replies=%d\n", k, after, badSum, sent, end, flagW, pass, n); waitMs(1000); continue; }
        int nNew = 0, nOld = 0, nOther = 0, firstOld = -1;
        uint8_t sum = (uint8_t)((TARGET >> 8) ^ TARGET), sumTry = (uint8_t)((TARGET >> 8) ^ TARGET);
        for (int i = 0; i < 128; i++) {
            const uint8_t b = gRaw[10 + i];
            sum ^= b; sumTry ^= gTry[i];
            if (b == gTry[i]) nNew++;
            else if (b == gBase[i]) { nOld++; if (firstOld < 0) firstOld = i; }
            else nOther++;
        }
        printf("F trial %d.%d after=%d bad=%d: sent=%d end=%02x new=%d old=%d other=%d firstold=%d flag_w=%02x flag_next=%02x chk=%02x sum=%02x sum_of_write=%02x endb=%02x\n",
               k, pass, after, badSum, sent, end, nNew, nOld, nOther, firstOld, flagW, gRaw[1], gRaw[138], sum, sumTry, gRaw[139]);
        waitMs(1000);
    }
}

static uint32_t getSr() { uint32_t v; __asm__ volatile("mfc0 %0, $12\n\tnop" : "=r"(v)); return v; }
static void setSr(uint32_t v) { __asm__ volatile("mtc0 %0, $12\n\tnop" :: "r"(v)); }

/* E and the card as it answers, READS ONLY: valid numbers either side of the middle and the end, then numbers past 3FFh - every
 * byte until the card stops /ACKing, twice each. sum: a hash of the 128 data bytes (equal sums: the same data, so 400h that
 * sums as frame 0 wrapped). xor: the data bytes' XOR; chk_raw / chk_conf: does the checksum byte match it with the number asked,
 * or with the one the card confirmed. */
static void eReads() {
    static const uint32_t list[] = { 0x000, 0x001, 0x03F, 0x0AD, 0x1FE, 0x1FF, 0x200, 0x201, 0x23F, 0x3FE, 0x3FF, 0x400, 0x401, 0x600, 0x8000, 0xFFFF };
    for (unsigned i = 0; i < sizeof(list) / sizeof(list[0]); i++) {
        const uint32_t n = list[i];
        for (int t = 0; t < 2; t++) {
            const int got = readRaw(n);
            uint8_t x = 0;
            uint32_t h = 2166136261u;
            for (int k = 0; k < 128; k++) { x ^= gRaw[10 + k]; h = (h ^ gRaw[10 + k]) * 16777619u; }
            printf("E read %x.%d: replies=%d flag=%02x confirm=%02x%02x ack=%02x%02x data=%02x%02x%02x%02x sum=%08x xor=%02x chk=%02x end=%02x chk_raw=%d chk_conf=%d\n",
                   n, t, got, gRaw[1], gRaw[8], gRaw[9], gRaw[6], gRaw[7], gRaw[10], gRaw[11], gRaw[12], gRaw[13], h, x, gRaw[138], gRaw[139],
                   got == 140 && gRaw[138] == (uint8_t)(x ^ (n >> 8) ^ n), got == 140 && gRaw[138] == (uint8_t)(x ^ gRaw[8] ^ gRaw[9]));
            waitMs(30);
        }
    }
}

/* card-fetch2's byte: the reply, the /ACK time from the write (-1: none), the pulse (-1: none, or the latch alone saw it) */
struct ByteStat { int ackMin, ackMax, pulseMin, pulseMax, acked, silent, reply; int ackSum; int latchOnly; };
static int loopCycles = 0;
static int oneByte(uint8_t tx, int *ackAt, int *pulse, int *viaLatch) {
    while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
    write16(JOY_CTRL, 0x1013 | (read16(JOY_CTRL) & 0x2000));
    uint16_t last = t2();
    write8(JOY_DATA, tx);
    int elapsed = 0, low = -1, high = -1, passes = 0, reply = -1, latch = 0;
    for (;;) {
        const uint32_t st = read32(JOY_STAT);
        const uint16_t now = t2();
        elapsed += (uint16_t)(now - last); last = now;
        passes++;
        if (reply < 0 && (st & 2)) reply = read8(JOY_DATA);
        if (low < 0 && (st & 0x280)) { low = elapsed; latch = !(st & 0x80); }
        if (low >= 0 && high < 0 && !(st & 0x80)) high = elapsed;
        if (high >= 0 || elapsed > 100000) break;
    }
    if (passes > 1 && elapsed / passes > loopCycles && elapsed < 20000) loopCycles = elapsed / passes;
    if (reply < 0 && (read32(JOY_STAT) & 2)) reply = read8(JOY_DATA);
    *ackAt = low; *pulse = (low >= 0 && high >= 0 && !latch) ? high - low : -1; *viaLatch = latch;
    return reply;
}
/* One timed transaction: 52h ('R', 140 bytes) or 57h ('W', 138: the data from d). Returns the end byte (-1: the card stopped). */
static int timed(uint8_t cmd, uint32_t frame, const uint8_t *d, ByteStat *s) {
    const int n = cmd == 0x57 ? 138 : 140;
    const uint8_t msb = (uint8_t)(frame >> 8), lsb = (uint8_t)frame;
    uint8_t x = msb ^ lsb;
    for (int i = 0; i < 128; i++) x ^= d[i];
    write16(JOY_CTRL, 0x0040);
    write16(JOY_MODE, 0x000D);
    write16(JOY_BAUD, 0x0088);
    write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x1003 | (SLOT << 13));
    wait(1500);
    int end = -1;
    for (int b = 0; b < n; b++) {
        uint8_t tx = 0;
        if (b == 0) tx = 0x81; else if (b == 1) tx = cmd; else if (b == 4) tx = msb; else if (b == 5) tx = lsb;
        else if (cmd == 0x57 && b >= 6 && b < 134) tx = d[b - 6]; else if (cmd == 0x57 && b == 134) tx = x;
        int ack, pulse, viaLatch;
        const int r = oneByte(tx, &ack, &pulse, &viaLatch);
        ByteStat &t = s[b];
        t.reply = r;
        if (b == n - 1) end = r;
        if (ack >= 0) {
            t.acked++; t.ackSum += ack; t.latchOnly += viaLatch;
            if (ack < t.ackMin) t.ackMin = ack;
            if (ack > t.ackMax) t.ackMax = ack;
            if (pulse >= 0) { if (pulse < t.pulseMin) t.pulseMin = pulse; if (pulse > t.pulseMax) t.pulseMax = pulse; }
        } else {
            t.silent++;
            if (b < n - 1) { end = -1; break; }
        }
    }
    write16(JOY_CTRL, 0x0010);
    write16(JOY_CTRL, 0x0000);
    write32(0x1F801070, ~0x80u);
    return end;
}
/* card-fetch2's report: bytes 1 to the data one by one, the data as one row, the bytes after it one by one */
static void report(const char *what, const ByteStat *s, int n, int d0, const int *ends) {
    printf("%s: end bytes", what);
    for (int r = 0; r < REPS; r++) { if (ends[r] >= 0) printf(" %02x", ends[r]); else printf(" --"); }
    printf("\n");
    for (int b = 0; b < n; b++) {
        if (b >= d0 && b < d0 + 128) {
            if (b != d0) continue;
            int mn = 999999, mx = -1, pmn = 999999, pmx = -1, k = 0, sil = 0, lat = 0, sum = 0;
            for (int i = d0; i < d0 + 128; i++) {
                if (s[i].acked) { if (s[i].ackMin < mn) mn = s[i].ackMin; if (s[i].ackMax > mx) mx = s[i].ackMax; sum += s[i].ackSum; k += s[i].acked; lat += s[i].latchOnly; }
                if (s[i].pulseMax >= 0) { if (s[i].pulseMin < pmn) pmn = s[i].pulseMin; if (s[i].pulseMax > pmx) pmx = s[i].pulseMax; }
                sil += s[i].silent;
            }
            if (k) printf("  data %d-%d  /ACK +%6d..%6d mean %d (%d acks, %d silent, %d latch only)  pulse %3d..%3d\n", d0 + 1, d0 + 128, mn, mx, sum / k, k, sil, lat, pmn, pmx);
            else printf("  data never reached\n");
            continue;
        }
        if (!s[b].acked && !s[b].silent) break;
        printf("  byte %3d -> ", b + 1);
        if (s[b].reply >= 0) printf("%02xh", s[b].reply & 0xFF); else printf("-- ");
        if (s[b].acked) {
            printf("  /ACK +%6d..%6d mean %d (%d of %d)", s[b].ackMin, s[b].ackMax, s[b].ackSum / s[b].acked, s[b].acked, s[b].acked + s[b].silent);
            if (s[b].pulseMax >= 0) printf("  pulse %3d..%3d", s[b].pulseMin, s[b].pulseMax);
            if (s[b].latchOnly) printf("  latch only %d", s[b].latchOnly);
        } else printf("  no /ACK (%d)", s[b].silent);
        printf("\n");
    }
}
static ByteStat gRs[NB], gWs[NB];
static int gRe[REPS], gWe[REPS];

static void run() {
    if (orders.magic != 0x544D4D43u || orders.endMagic != 0x43444E45u || orders.target >= 1024 || orders.target < 64) { printf("REFUSED: the orders\n"); return; }
    if (orders.mode == 2) {
        const int broken = dumpAll((uint8_t *)DUMP);
        printf("dump: broken=%d fnv=%08x\n", broken, fnv((const uint8_t *)DUMP, 0x20000));
        return;
    }
    if (orders.mode == 3) {
        dumpAll((uint8_t *)DUMP);
        int differ = 0, put = 0;
        for (uint32_t f = 0; f < 1024; f++) {
            const uint8_t *want = (const uint8_t *)IMG + f * 128;
            if (same((const uint8_t *)DUMP + f * 128, want)) continue;
            differ++;
            if (writeGood(f, want)) put++; else printf("restore: frame %x not taken (end=%02x)\n", f, gEnd);
        }
        printf("restore: frames differing=%d written=%d\n", differ, put);
        return;
    }
    if (!readFrame(0, gTmp)) { printf("REFUSED: no card in slot %u, or frame 0 does not read\n", SLOT + 1); return; }
    printf("frame0=%02x%02x flag=%02x mode=%u ewrites=%u target=%x\n", gTmp[0], gTmp[1], gFlag, orders.mode, orders.eWrites, orders.target);
    if (!orders.mode) {
        for (uint32_t f = 1; f <= 15; f++) {          /* the directory in words, so the card's owner knows what is on it */
            if (!readFrame(f, gTmp)) { printf("dir %u: does not read\n", f); continue; }
            if (gTmp[0] == 0xA0) continue;
            char name[21];
            for (int i = 0; i < 20; i++) { const uint8_t c = gTmp[10 + i]; name[i] = c >= 32 && c < 127 ? (char)c : c ? '?' : 0; }
            name[20] = 0;
            printf("dir %u: state=%02x name=%s\n", f, gTmp[0], name);
        }
        eReads();
        return;
    }
    /* the guard: the header says "MC" and all fifteen directory entries are free (A0h) - or the PC has the card and judged it */
    if (!orders.pcChecked) {
        if (gTmp[0] != 'M' || gTmp[1] != 'C') { printf("REFUSED: the card has no MC header (format it blank first)\n"); return; }
        for (uint32_t f = 1; f <= 15; f++) {
            if (!readFrame(f, gTmp)) { printf("REFUSED: directory frame %u does not read\n", f); return; }
            if (gTmp[0] != 0xA0) { printf("REFUSED: the card holds a save (directory entry %u is %02x). Use a BLANK sacrificial card.\n", f, gTmp[0]); return; }
        }
    }
    if (!readFrame(TARGET, gOrig)) { printf("REFUSED: the target sector does not read\n"); return; }
    printf("sector %x read; flag=%02x\n", TARGET, gFlag);
    for (int i = 0; i < 128; i++) gBase[i] = (uint8_t)i;

    /* the timed reads and writes: the sector's own bytes written back, so the card keeps what it held */
    for (int i = 0; i < NB; i++) { gRs[i] = { 999999, -1, 999999, -1, 0, 0, -1, 0, 0 }; gWs[i] = gRs[i]; }
    for (int r = 0; r < REPS; r++) {
        gRe[r] = timed(0x52, TARGET, gOrig, gRs);
        waitMs(30);
        gWe[r] = timed(0x57, TARGET, gOrig, gWs);
        waitMs(30);
    }
    report("read", gRs, 140, 10, gRe);
    report("write", gWs, 138, 6, gWe);
    printf("resolution: one pass of the polling loop, at most %d cycles\n", loopCycles);
    printf("sector %x after: %s\n", TARGET, readFrame(TARGET, gTmp) && same(gTmp, gOrig) ? "as it was" : "CHANGED - restoring");
    if (!same(gTmp, gOrig)) printf("restore sector %x: %s\n", TARGET, writeGood(TARGET, gOrig) && readFrame(TARGET, gTmp) && same(gTmp, gOrig) ? "done" : "FAILED - restore the card from its backup");
    return;
    /* card-commit's F test below is not reached in card-busy */
    if (!writeGood(TARGET, gBase)) { printf("STOPPED: a good write did not end 47h (end=%02x)\n", gEnd); return; }
    writeFrame(TARGET, gBase, 132, false);
    printf("write ack cycles: addr=%u data min=%u mean=%u max=%u chk=%u 5c=%u 5d=%u end=%02x flag=%02x\n",
           gAckAddr, gAckMin, gAckSum / 128, gAckMax, gAckCmd, gAck5C, gAck5D, gEnd, gFlag);
    waitMs(100);

    /* how long after a write the card answers its next command */
    static const uint32_t delays[] = { 0, 2, 5, 8, 9, 10, 11, 12, 15, 20, 30 };
    for (unsigned i = 0; i < sizeof(delays) / sizeof(delays[0]); i++) {
        writeFrame(TARGET, gBase, 132, false);
        const uint8_t end = gEnd;
        waitMs(delays[i]);
        select_();
        const int a = sendByte(0x81, false);
        deselect_();
        printf("busy: %u ms after a write (end=%02x) the card %s\n", delays[i], end, a < 0 ? "does not answer" : "answers");
        waitMs(100);
    }

    static const int cuts[] = { 1, 64, 127, 128, 129, 130, 131 };
    trial(1, 132, true);                                        /* whole transaction, bad checksum */
    for (unsigned i = 0; i < sizeof(cuts) / sizeof(cuts[0]); i++) trial(2 + i, cuts[i], false);
    trial(9, 128, true);
    trial(10, 132, false);                                      /* control: a whole good write */

    eReads();
    /* E: invalid sector numbers, written (only when asked) - and what frames 0 and 3FFh hold after (a wrapping card writes them) */
    static const uint32_t wbad[] = { 0x400, 0xFFFF };
    static const uint32_t onto[] = { 0x000, 0x3FF };
    for (int k = 0; k < 2 && orders.eWrites; k++) {
        if (!readFrame(onto[k], gLast)) { printf("E write %x: frame %x does not read, skipped\n", wbad[k], onto[k]); continue; }
        for (int i = 0; i < 128; i++) gZero[i] = (uint8_t)(gLast[i] ^ 0x5A);
        const int sent = writeFrame(wbad[k], gZero, 132, false);
        const uint8_t end = gEnd;
        waitMs(100);
        const bool ok = readFrame(onto[k], gTmp);
        printf("E write %x: sent=%d end=%02x; frame %x %s\n", wbad[k], sent, end, onto[k],
               !ok ? "DOES NOT READ" : same(gTmp, gLast) ? "unchanged" : same(gTmp, gZero) ? "OVERWRITTEN (restoring)" : "CHANGED (restoring)");
        if (ok && !same(gTmp, gLast)) printf("  restore frame %x: %s\n", onto[k], writeGood(onto[k], gLast) ? "done" : "FAILED - restore the card from its backup");
    }

    printf("restore sector %x: %s\n", TARGET, writeGood(TARGET, gOrig) && readFrame(TARGET, gTmp) && same(gTmp, gOrig) ? "done" : "FAILED - restore the card from its backup");
}

int main() {
    printf("\ncard-wtime (slot %u, a SACRIFICIAL blank card)\n", SLOT + 1);
    const uint32_t sr = getSr(); setSr(sr & ~1u);
    run();
    deselect_();
    setSr(sr);
    printf("Done.\n");
    return 0;
}
