/*
 * card-badsum1 - THE END BYTE OF A MEMORY CARD WRITE THAT THE CARD REFUSES (queue session, 2026-12-21; mutation batch 5's survivor card-badsum-status-4e: the core answers a
 * write with a wrong checksum 4Eh, and nothing printed by any test had read that byte on a console). psx-spx "Memory Card Write": the end byte is 47h good, 4Eh bad checksum,
 * FFh bad sector.
 * THE CARD IS NEVER CHANGED: each write sends the frame's OWN CURRENT BYTES (read first), so a card that wrongly ACCEPTED the write would store what is already there. Only
 * a console whose slot is marked "use":"rig" in tools/peripherals.json runs it (the 1001's slot 1, the FreePSXBoot card). Slot 1 (orders.slot 0).
 *   CB frame=<n> chk=<good|bad+1|bad+80|bad+FF> end=<the end byte or -1> same=<the frame read back equals what was sent: 1 / 0>
 * Frames: 3Fh (a free frame on a card of any use is not assumed: the frame is only read back), 3FFh, and 400h and 0FFFFh (no such sector: FFh). No assertions.
 * Protocol and timing are hwtests/card-io's. THE RULE: `node tools/hwrunner.js card-badsum1 --emu --lock` first (the emulator's slot 1 holds no card: the rows read "no card").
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

static inline uint16_t t2() { return read16(0x1F801120); }
static void wait(uint32_t cycles) { const uint16_t t0 = t2(); uint32_t e = 0; uint16_t last = t0; while (e < cycles) { const uint16_t n = t2(); e += (uint16_t)(n - last); last = n; } }

static int sendByte(uint8_t tx, bool last) {
    while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
    write16(JOY_CTRL, 0x1013);
    write8(JOY_DATA, tx);
    uint32_t e = 0; uint16_t lastT = t2();
    int reply = -1;
    bool sawAck = false;
    for (;;) {
        const uint32_t st = read32(JOY_STAT);
        const uint16_t n = t2(); e += (uint16_t)(n - lastT); lastT = n;
        if (reply < 0 && (st & 2)) reply = read8(JOY_DATA);
        if ((st & 0x80) || (st & 0x200)) sawAck = true;
        if (reply >= 0 && (last || (sawAck && !(st & 0x80)))) break;
        if (e > LIMIT) break;
    }
    if (reply < 0 && (read32(JOY_STAT) & 2)) reply = read8(JOY_DATA);
    if (!last && !sawAck) return -1;
    return reply;
}

static int gEnd;
/* 'R': read a frame into data (0 ok). 'W': write data with the checksum xored by `badxor` (0: the true one), the end byte into gEnd (rc 0 whatever it was). */
static int transact(char cmd, uint32_t frame, uint8_t *data, uint8_t badxor) {
    write16(JOY_CTRL, 0x0040); write16(JOY_MODE, 0x000D); write16(JOY_BAUD, 0x0088); write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x0003);
    wait(1500);
    const uint8_t msb = (uint8_t)(frame >> 8), lsb = (uint8_t)frame;
    int r, rc = 0; gEnd = -1;
    r = sendByte(0x81, false); if (r < 0) { rc = 1; goto out; }
    r = sendByte(cmd == 'R' ? 0x52 : 0x57, false); if (r < 0) { rc = 2; goto out; }
    r = sendByte(0, false); if (r < 0) { rc = 3; goto out; }
    r = sendByte(0, false); if (r < 0) { rc = 4; goto out; }
    r = sendByte(msb, false); if (r < 0) { rc = 5; goto out; }
    r = sendByte(lsb, false); if (r < 0) { rc = 6; goto out; }
    if (cmd == 'R') {
        for (int i = 0; i < 4; i++) { r = sendByte(0, false); if (r < 0) { rc = 7 + i; goto out; } }
        for (int i = 0; i < 128; i++) { r = sendByte(0, false); if (r < 0) { rc = 20 + i; goto out; } data[i] = (uint8_t)r; }
        r = sendByte(0, false); if (r < 0) { rc = 160; goto out; }
        r = sendByte(0, true); if (r < 0) { rc = 161; goto out; }
        gEnd = r;
    } else {
        uint8_t x = msb ^ lsb;
        for (int i = 0; i < 128; i++) { r = sendByte(data[i], false); if (r < 0) { rc = 7 + i; goto out; } x ^= data[i]; }
        r = sendByte((uint8_t)(x ^ badxor), false); if (r < 0) { rc = 135; goto out; }
        r = sendByte(0, false); if (r < 0) { rc = 136; goto out; }
        r = sendByte(0, false); if (r < 0) { rc = 137; goto out; }
        r = sendByte(0, true); if (r < 0) { rc = 138; goto out; }
        gEnd = r;
    }
out:
    write16(JOY_CTRL, 0x0000);
    return rc;
}

static uint32_t getSr() { uint32_t v; __asm__ volatile("mfc0 %0, $12\n\tnop" : "=r"(v)); return v; }
static void setSr(uint32_t v) { __asm__ volatile("mtc0 %0, $12\n\tnop" :: "r"(v)); }

int main() {
    printf("\ncard-badsum1\n");
    printf("memory card writes the card refuses: the end byte (the card's own bytes are sent back, nothing can change)\n\n");
    const uint32_t sr = getSr(); setSr(sr & ~1u);
    static uint8_t a[128], b[128];
    static const uint32_t frames[4] = { 0x3F, 0x3FF, 0x400, 0xFFFF };
    static const uint8_t bads[4] = { 0x00, 0x01, 0x80, 0xFF };
    for (int fi = 0; fi < 4; fi++) {
        const uint32_t f = frames[fi];
        int rr = 1;
        for (int t = 0; t < 3 && rr; t++) rr = transact('R', f, a, 0);
        const int readEnd = gEnd;
        if (rr && f < 0x400) { printf("CB frame=%u no card or no read (rc=%d)\n", f, rr); continue; }
        if (f >= 0x400) for (int i = 0; i < 128; i++) a[i] = 0xA5;     /* no such frame: nothing to read back, nothing it can store */
        for (int bi = 0; bi < 4; bi++) {
            int w = 1, same = -1;
            for (int t = 0; t < 3 && w; t++) { w = transact('W', f, a, bads[bi]); if (w) wait(34000); }
            const int endw = gEnd;
            wait(3400000 / 10);                                        /* the card finishes whatever it began (100 ms) */
            if (f < 0x400) {
                int r2 = 1;
                for (int t = 0; t < 3 && r2; t++) r2 = transact('R', f, b, 0);
                same = !r2; if (!r2) for (int i = 0; i < 128; i++) if (a[i] != b[i]) same = 0;
            }
            printf("CB frame=%u bad=%02x write rc=%d end=%02x (readend=%02x) same=%d\n", f, bads[bi], w, endw, readEnd, same);
        }
    }
    setSr(sr);
    printf("\ncard-badsum1: Done.\n");
    for (;;) VSync(0);
    return 0;
}
