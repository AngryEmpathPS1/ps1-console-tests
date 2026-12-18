/*
 * sio/card-getid - a memory card's Get ID (53h, 'S'), byte by byte: each reply and each byte's /ACK time and pulse (zero-reach,
 * 2026-12-17). READ ONLY: the only commands sent are 81h 53h and 00h; nothing here can write a card.
 *
 * WHY. src/psx.js CARD_TIMING: "Get ID's bytes: unmeasured - the data bytes'"; psx-spx "Get Memory Card ID Command": 5Ah 5Dh 5Ch 5Dh
 * 04h 00h 00h 80h, "supported only by original Sony memory cards. Not sure if all sony cards are responding with the same values".
 * MemoryCard.getId answers that on every card type with the read's data delay on every byte.
 *
 * WHAT IT DOES. hwtests/card-fetch2's set-up and byte timing exactly (SIO0 by hand, interrupts off, 250 kHz, each byte written then
 * JOY_STAT polled against Timer 2: the reply, the /ACK by its level or its latch, the pulse), for each port with a card: 81h 53h,
 * then 00h until the card stops acknowledging or twelve bytes, sixteen times. Then the same card's read command's first two bytes
 * (81h 52h, then deselect) sixteen times, as the reference for byte 2.
 *
 * WHAT IT PRINTS: per port, card-fetch2's rows for Get ID's bytes (reply, /ACK min..max mean, pulse) and the 52h reference.
 * No assertions - compare against your emulator, and say which cards were in the slots.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define JOY_DATA 0x1F801040
#define JOY_STAT 0x1F801044
#define JOY_MODE 0x1F801048
#define JOY_CTRL 0x1F80104A
#define JOY_BAUD 0x1F80104E
#define REPS 16
#define I_STAT 0x1F801070
#define NBYTES 12
#define LIMIT 300000
#define NFRAMES 2

static const int frames[NFRAMES] = { 0, -1 };

struct ByteStat { int ackMin, ackMax, pulseMin, pulseMax, acked, silent, reply; long long ackSum; int latchOnly; };

static inline uint16_t t2() { return read16(0x1F801120); }

static void wait(int cycles) {
    const uint16_t t0 = t2();
    while ((uint16_t)(t2() - t0) < cycles) { }
}

static int loopCycles = 0;

/* One byte: returns the reply (or -1) and its /ACK delay and pulse (-1 when none within LIMIT, or when only the latch saw the
 * /ACK: *viaLatch 1). */
static int oneByte(uint8_t tx, int* ackAt, int* pulse, int* viaLatch) {
    while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
    write16(JOY_CTRL, 0x1013 | (read16(JOY_CTRL) & 0x2000));   /* acknowledge any old flag (bits 3, 9), the latch on, keep the port */
    uint16_t last = t2();
    write8(JOY_DATA, tx);
    int elapsed = 0, low = -1, high = -1, passes = 0, reply = -1, latch = 0;
    for (;;) {
        const uint32_t st = read32(JOY_STAT);
        const uint16_t now = t2();
        elapsed += (uint16_t)(now - last); last = now;
        passes++;
        if (reply < 0 && (st & 2)) reply = read8(JOY_DATA);
        if (low < 0 && (st & 0x280)) { low = elapsed; latch = !(st & 0x80); }   /* the level, or the latch alone (bit 9) */
        if (low >= 0 && high < 0 && !(st & 0x80)) high = elapsed;
        if (high >= 0 || elapsed > LIMIT) break;
        if (low < 0 && reply >= 0 && elapsed > 4000 && tx == 0x47) break;   /* never: the end byte is not sent by us */
    }
    if (passes > 1 && elapsed / passes > loopCycles && elapsed < 20000) loopCycles = elapsed / passes;
    if (reply < 0 && (read32(JOY_STAT) & 2)) reply = read8(JOY_DATA);
    *ackAt = low; *pulse = (low >= 0 && high >= 0 && !latch) ? high - low : -1; *viaLatch = latch;
    return reply;
}

/* One read of a frame on `port`. Returns 1 if the checksum matched. */
static int readFrame(int port, int frame, ByteStat* s, int* endByte) {
    write16(JOY_CTRL, 0x0040);
    write16(JOY_MODE, 0x000D);
    write16(JOY_BAUD, 0x0088);
    write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x1003 | (port << 13));
    wait(1500);
    const uint8_t msb = (uint8_t)(frame >> 8), lsb = (uint8_t)frame;
    uint8_t x = msb ^ lsb, sum = 0;
    int ok = 0;
    for (int b = 0; b < NBYTES; b++) {
        const uint8_t tx = b == 0 ? 0x81 : b == 1 ? (frame < 0 ? 0x52 : 0x53) : 0x00;   /* 53h 'S' (frame < 0: 52h, its first two bytes only) - READ ONLY */
        if (frame < 0 && b == 2) break;
        int ack, pulse, viaLatch;
        const int r = oneByte(tx, &ack, &pulse, &viaLatch);
        ByteStat& t = s[b];
        if (b < 10 || b >= NBYTES - 2) t.reply = r;
        *endByte = r;
        if (ack >= 0) {
            t.acked++; t.ackSum += ack; t.latchOnly += viaLatch;
            if (ack < t.ackMin) t.ackMin = ack;
            if (ack > t.ackMax) t.ackMax = ack;
            if (pulse >= 0) { if (pulse < t.pulseMin) t.pulseMin = pulse; if (pulse > t.pulseMax) t.pulseMax = pulse; }
        } else {
            t.silent++;
            break;                                           /* the card stopped: the command is over */
        }
    }
    ok = 1; (void)x; (void)sum;
    write16(JOY_CTRL, 0x0010);                               /* acknowledge JOY_STAT bit 9, deselect */
    write16(JOY_CTRL, 0x0000);
    write32(I_STAT, ~0x80u);                                 /* and I_STAT bit 7 (IRQ7): nothing pending when interrupts return */
    return ok;
}

static void report(int port, int frame, const ByteStat* s, int okCount, const int* ends) {
    printf("port %d, %s: last replies", port + 1, frame < 0 ? "52h (the read's first two bytes, the reference)" : "53h Get ID"); (void)okCount;
    for (int r = 0; r < REPS; r++) { if (ends[r] >= 0) printf(" %02x", ends[r]); else printf(" --"); }
    printf("\n");
    for (int b = 0; b < NBYTES; b++) {
        if (!s[b].acked && !s[b].silent) break;
        printf("  byte %3d -> ", b + 1);
        if (s[b].reply >= 0) printf("%02xh", s[b].reply); else printf("-- ");
        if (s[b].acked) {
            printf("  /ACK +%6d..%6d mean %d (%d of %d)", s[b].ackMin, s[b].ackMax, (int)(s[b].ackSum / s[b].acked), s[b].acked, s[b].acked + s[b].silent);
            if (s[b].pulseMax >= 0) printf("  pulse %3d..%3d", s[b].pulseMin, s[b].pulseMax);
            if (s[b].latchOnly) printf("  latch only %d", s[b].latchOnly);
        } else printf("  no /ACK (%d)", s[b].silent);
        printf("\n");
        if (0) {
            int mn = 999999, mx = -1, pmn = 999999, pmx = -1, n = 0, sil = 0, lat = 0; long long sum = 0;
            for (int d = 10; d < 138; d++) {
                if (s[d].acked) { if (s[d].ackMin < mn) mn = s[d].ackMin; if (s[d].ackMax > mx) mx = s[d].ackMax; sum += s[d].ackSum; n += s[d].acked; lat += s[d].latchOnly; }
                if (s[d].pulseMax >= 0) { if (s[d].pulseMin < pmn) pmn = s[d].pulseMin; if (s[d].pulseMax > pmx) pmx = s[d].pulseMax; }
                sil += s[d].silent;
            }
            if (n) printf("  data 11-138  /ACK +%6d..%6d mean %d (%d acks, %d silent, %d latch only)  pulse %3d..%3d\n", mn, mx, (int)(sum / n), n, sil, lat, pmn, pmx);
            else printf("  data 11-138  never reached\n");
        }
    }
}

int main() {
    printf("\nsio/card-getid\n");
    printf("A memory card's Get ID (53h), byte by byte (READ ONLY): cycles from each byte's write (Timer 2 at the system clock),\n");
    printf("an /ACK seen by its level (JOY_STAT bit 7) or by its latch alone (bit 9, \"latch only\": its pulse unknown).\n");
    printf("There are no assertions - compare against your emulator.\n\n");
    static ByteStat st[NBYTES];
    static int ends[REPS];
    const uint16_t prevT2 = initTimer(2, 0);
    for (int port = 0; port < 2; port++) {
        for (int f = 0; f < NFRAMES; f++) {
            for (int b = 0; b < NBYTES; b++) st[b] = { 999999, -1, 999999, -1, 0, 0, -1, 0, 0 };
            int ok = 0;
            EnterCriticalSection();
            for (int r = 0; r < REPS; r++) { ends[r] = -1; ok += readFrame(port, frames[f], st, &ends[r]); }
            ExitCriticalSection();
            if (!st[0].acked) { printf("port %d: no card (no /ACK to 81h)\n", port + 1); break; }
            report(port, frames[f], st, ok, ends);
        }
    }
    restoreTimer(2, prevT2);
    printf("\nresolution: one pass of the polling loop, at most %d cycles\n", loopCycles);
    printf("\nsio/card-getid: Done.\n");
    for (;;) VSync(0);
}
