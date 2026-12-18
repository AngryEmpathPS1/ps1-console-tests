/*
 * sio/card-wrap - which frame a memory card reads for a sector number past 3FFh: every sector 0-7FFh and every multiple of 400h
 * to FC00h (and FFFFh) - since r2 every sector 0-1FFFh and every 200h above - each as a hash of its 128 bytes (zero-reach, 2026-12-17). READ ONLY: the only command sent is 52h ('R').
 *
 * WHY. experiments/CARD-COMMIT.md, the SCPH-101's unbranded third-party card (2026-12-09): reads of 400h, 401h and FFFFh gave FFh
 * data, 600h frame 200h's, 8000h frame 0's - "no refusal and no plain mask", and an erased frame reads FFh too, so one read a number
 * cannot say which frame answered. src/psx.js's KNOWN-OPEN "A THIRD-PARTY CARD" owes the card a type of its own and this rule.
 * Here every number is read in the same run as every frame it could be, and the PC matches the hashes.
 *
 * WHAT IT DOES. SIO0 by hand (hwtests/card-fetch2's set-up, interrupts off, 250 kHz, every wait bounded), the card in the slot the
 * SLOT define names (2 by default): a full read (81h 52h 00h 00h MSB LSB, then 00h to the end byte) of sectors 0..1FFFh and of
 * 2000h, 2200h ... FE00h and FFFFh (r1: 0..7FFh and every 400h; 600h-7FFh read 200h-3FFh, 400h-5FFh FFh, every 1000h frame 0). A sector that stops answering is printed as such and the run goes on.
 *
 * A LINE: "s <sector hex> <confirmed address hex> <end byte hex> <fnv1a of the 128 data bytes, hex> <checksum byte hex>" - eight to
 * a line to keep the log small. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js card-wrap`.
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
#ifndef SLOT
#define SLOT 1   /* 0: slot 1, 1: slot 2 */
#endif

static inline uint16_t t2() { return read16(0x1F801120); }
static void wait(int cycles) { const uint16_t t0 = t2(); while ((uint16_t)(t2() - t0) < cycles) { } }
/* one byte out, its reply back: -1 when the card did not acknowledge it (the reply is still taken) */
static int xfer(uint8_t tx, int *reply) {
    while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
    write16(JOY_CTRL, 0x1013 | (SLOT << 13));
    write8(JOY_DATA, tx);
    uint16_t last = t2();
    int elapsed = 0, ack = 0;
    *reply = -1;
    for (;;) {
        const uint32_t st = read32(JOY_STAT);
        const uint16_t now = t2();
        elapsed += (uint16_t)(now - last); last = now;
        if (*reply < 0 && (st & 2)) *reply = read8(JOY_DATA);
        if (st & 0x280) ack = 1;
        if ((ack && *reply >= 0 && !(st & 0x80)) || elapsed > 100000) break;
    }
    if (*reply < 0 && (read32(JOY_STAT) & 2)) *reply = read8(JOY_DATA);
    return ack ? 0 : -1;
}
static uint32_t gFnv; static int gEnd, gConf, gSum;
/* a whole read of `sector`; returns the bytes the card answered */
static int readSector(uint32_t sector) {
    write16(JOY_CTRL, 0x0040);
    write16(JOY_MODE, 0x000D);
    write16(JOY_BAUD, 0x0088);
    write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x1003 | (SLOT << 13));
    wait(1500);
    gFnv = 2166136261u; gEnd = -1; gConf = -1; gSum = -1;
    int n = 0, r, hi = -1;
    for (int b = 0; b < 140; b++) {
        const uint8_t tx = b == 0 ? 0x81 : b == 1 ? 0x52 : b == 4 ? (uint8_t)(sector >> 8) : b == 5 ? (uint8_t)sector : 0x00;
        const int a = xfer(tx, &r);
        n++;
        if (b == 8) hi = r;
        if (b == 9) gConf = ((hi & 0xFF) << 8) | (r & 0xFF);
        if (b >= 10 && b < 138) gFnv = (gFnv ^ (uint8_t)r) * 16777619u;
        if (b == 138) gSum = r & 0xFF;
        if (b == 139) gEnd = r & 0xFF;
        if (a < 0) break;
    }
    write16(JOY_CTRL, 0x0010);
    write16(JOY_CTRL, 0x0000);
    write32(0x1F801070, ~0x80u);
    return n;
}
static void one(uint32_t s, int *col) {
    const int n = readSector(s);
    if (n < 140) printf(" s %x stop@%d %02x", s, n, gEnd & 0xFF);
    else printf(" s %x %x %02x %08x %02x", s, gConf, gEnd, gFnv, gSum);
    if (++*col == 8) { printf("\n"); *col = 0; }
}
int main() {
    printf("\nsio/card-wrap (slot %d)\n", SLOT + 1);
    printf("READ ONLY. Each read: s <sector> <confirmed address> <end byte> <fnv1a of the data> <checksum byte>; stop@N: no /ACK after N bytes.\n");
    initTimer(2, 0);
    int col = 0;
    EnterCriticalSection();
    { int r; readSector(0); if (gEnd < 0) { ExitCriticalSection(); printf("no card in slot %d\n", SLOT + 1); printf("sio/card-wrap: Done.\n"); for (;;) VSync(0); } (void)r; }
    ExitCriticalSection();
    for (uint32_t s = 0; s < 0x2000; s++) { EnterCriticalSection(); one(s, &col); ExitCriticalSection(); }
    for (uint32_t s = 0x2000; s < 0x10000; s += 0x200) { EnterCriticalSection(); one(s, &col); ExitCriticalSection(); }
    EnterCriticalSection(); one(0xFFFF, &col); ExitCriticalSection();
    if (col) printf("\n");
    printf("sio/card-wrap: Done.\n");
    for (;;) VSync(0);
}
