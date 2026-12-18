/*
 * sio/card-wrap2 - what a third-party card's odd sectors past 3FFh are made of, byte by byte against the two frames they could be
 * (zero-reach, 2026-12-17). READ ONLY: the only command sent is 52h ('R').
 *
 * WHY. hwtests/card-wrap x2 on the SCPH-101's slot-2 card (console-logs/2026-12-17-SCPH-101-card-wrap-r1, r2): the sector number
 * repeats every 1000h, and bits 11-9 pick frames 0-1FFh (000), 200h-3FFh (001, 011, 101) or FFh (010, 100, 110, 111) - but A01h,
 * A40h-A7Fh, E00h and E01h read data that is neither. A40h-A7Fh sit over frames 40h-7Fh (data) and 240h-27Fh (FFh): two halves
 * selected at once, ANDed on the bus, would do it. Here each such sector is compared byte by byte, on the console, with A = frame
 * (s AND 1FFh), B = frame (s AND 1FFh) + 200h, A AND B, A OR B and FFh - no card data printed, only the counts.
 *
 * A LINE: "<sector> end <end byte> =A <n> =B <n> =A&B <n> =A|B <n> =FF <n> (of 128)". No assertions.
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
#define SLOT 1   /* slot 2 */

static inline uint16_t t2() { return read16(0x1F801120); }
static void wait(int cycles) { const uint16_t t0 = t2(); while ((uint16_t)(t2() - t0) < cycles) { } }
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
static int gEnd;
static int readSector(uint32_t sector, uint8_t *d) {
    write16(JOY_CTRL, 0x0040);
    write16(JOY_MODE, 0x000D);
    write16(JOY_BAUD, 0x0088);
    write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x1003 | (SLOT << 13));
    wait(1500);
    gEnd = -1;
    int n = 0, r;
    for (int b = 0; b < 140; b++) {
        const uint8_t tx = b == 0 ? 0x81 : b == 1 ? 0x52 : b == 4 ? (uint8_t)(sector >> 8) : b == 5 ? (uint8_t)sector : 0x00;
        const int a = xfer(tx, &r);
        n++;
        if (b >= 10 && b < 138) d[b - 10] = (uint8_t)r;
        if (b == 139) gEnd = r & 0xFF;
        if (a < 0) break;
    }
    write16(JOY_CTRL, 0x0010);
    write16(JOY_CTRL, 0x0000);
    write32(0x1F801070, ~0x80u);
    return n;
}
static const uint16_t SECT[] = { 0xA00, 0xA01, 0xA02, 0xA3F, 0xA40, 0xA41, 0xA50, 0xA7F, 0xA80, 0xB00, 0xBFF,
                                 0xE00, 0xE01, 0xE02, 0xE40, 0xE41, 0xE7F, 0xF00,
                                 0x800, 0x801, 0x840, 0x400, 0x401, 0x440, 0xC00, 0xC01, 0xC40, 0x600, 0x601, 0x640 };
static uint8_t S[128], A[128], B[128];
int main() {
    printf("\nsio/card-wrap2 (slot %d)\n", SLOT + 1);
    printf("READ ONLY. <sector> end <end byte> =A =B =A&B =A|B =FF: bytes of 128 equal to frame (s AND 1FFh), frame (s AND 1FFh) + 200h, ...\n");
    initTimer(2, 0);
    for (unsigned i = 0; i < sizeof(SECT) / sizeof(SECT[0]); i++) {
        const uint32_t s = SECT[i], a = s & 0x1FF, b = a | 0x200;
        EnterCriticalSection();
        const int ns = readSector(s, S); const int es = gEnd;
        const int na = readSector(a, A);
        const int nb = readSector(b, B);
        ExitCriticalSection();
        if (ns < 140 || na < 140 || nb < 140) { printf("%x: stop (%d %d %d)\n", s, ns, na, nb); continue; }
        int eA = 0, eB = 0, eAnd = 0, eOr = 0, eFF = 0;
        for (int k = 0; k < 128; k++) {
            eA += S[k] == A[k]; eB += S[k] == B[k]; eAnd += S[k] == (A[k] & B[k]); eOr += S[k] == (A[k] | B[k]); eFF += S[k] == 0xFF;
        }
        printf("%x end %02x =A %d =B %d =A&B %d =A|B %d =FF %d\n", s, es, eA, eB, eAnd, eOr, eFF);
    }
    printf("sio/card-wrap2: Done.\n");
    for (;;) VSync(0);
}
