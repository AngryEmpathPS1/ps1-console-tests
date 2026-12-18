/*
 * cdrom/cd-dma3grid2 - round 2 of cd-dma3grid: a GTE command between the CHCR store and the probe, chopped DMA3s, and BCR's upper half
 * (2026-12-18, spu-fuzz; the owner is AngryEmpath).
 *
 * WHY. cd-dma3grid on the SCPH-7001 x3 (hwtests/cd-dma3grid/FORECAST.md): beside an unchopped 32-word DMA3, loads wait the whole transfer
 * as the core says, while a store issued in the first slot or two does not. But the fuzz ladder's r3 900012-309 has a CD status read
 * beat the transfer on the console (op 2, -1539) with the GP0 op after it paying (+1542), and the grid's CD read never beat. The case
 * differs in two ways: a GTE command (4A092020h, NCT) sits between the CHCR store and the read, and its BCR is 1003Fh (upper half 1).
 * The CD session's pattern 2 (a CD-register or FIFO read beside a CHOPPED DMA3 waits here and not on the console: 900013-306 op 14,
 * 900010-309 ops 6/7) asks for the chopped CHCRs in the same grid.
 *
 * WHAT IT DOES. cd-dma3grid's rows without the code offset: MADR, BCR stored, Timer 2 read, CHCR stored, N nops, ONE probe P, Timer 2
 * read; CHCR polled until Busy clears (bounded), the time read again. Each row run once with CHCR 0 first (its code into the cache).
 *   P: T none, C CD status (lbu 1F801800h), G GP0 NOP store (sw 1F801810h), X NCT 4A092020h then the CD status read, Y NCT then the
 *      GP0 store
 *   CHCR 11000000h (unchopped), 11000100h (1-word pieces / 1-cycle windows), 11430100h (8 / 16); BCR 20h and 10020h; N 0..8.
 * COP2 on (SR bit 30), interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<chcr> B<bcr> P<p>: N0 .. N8" each t/end - cycles from before the CHCR store to after the second timer read, and
 * to Busy seen clear. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3grid2 --disc --ntsc --settle=600 --frames=14000 --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static uint8_t bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { uint16_t t = readTimer(2); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint8_t waitInt(uint32_t limit) {
    const uint32_t t0 = now();
    for (;;) {
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) f = irqFlag();
        if (f) return f;
        if (now() - t0 > limit) return 0;
    }
}
static uint8_t cmd(uint8_t c, const uint8_t *p, int np, uint32_t limit = 3386880) {
    idx(0); for (int i = 0; i < np; i++) param(p[i]);
    idx(0); *CD1 = c;
    const uint8_t f = waitInt(limit);
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    return f;
}
static uint32_t load(uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t loc[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    if (cmd(0x02, loc, 3) != 3) return 1;
    if (cmd(0x06, 0, 0) != 3) return 2;
    if (waitInt(135476000u) != 1) return 3;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0); *CD3 = 0x00; *CD3 = 0x80;
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0);
    return (*CD0 & 0x40) ? 0 : 6;
}

static uint32_t buf[64];
struct Row { uint16_t t, end; };
#define T2 0x1F801120u

#define DEFROW(P, PRB) template <int N> static void __attribute__((noinline, aligned(16))) row##P(uint32_t ch, uint32_t bcr, Row *r) { \
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF; \
    write32(0x1F8010B0, dst); write32(0x1F8010B4, bcr); \
    uint32_t s, e; \
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n" \
                     ".rept %3\n nop\n.endr\n" PRB " lhu %1, 0x1120($t8)\n nop\n .set reorder\n" \
                     : "=&r"(s), "=&r"(e) : "r"(ch), "i"(N) : "t1", "t8", "memory"); \
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { } \
    const uint16_t f = *(volatile uint16_t *)T2; \
    r->t = (uint16_t)(e - s); r->end = (uint16_t)(f - s); }
DEFROW(T, "")
DEFROW(C, "lbu $t1, 0x1800($t8)\n")
DEFROW(G, "sw $zero, 0x1810($t8)\n")
DEFROW(X, ".word 0x4A092020\n lbu $t1, 0x1800($t8)\n")
DEFROW(Y, ".word 0x4A092020\n sw $zero, 0x1810($t8)\n")
typedef void (*RowFn)(uint32_t, uint32_t, Row *);
#define NROW(P) { row##P<0>, row##P<1>, row##P<2>, row##P<3>, row##P<4>, row##P<5>, row##P<6>, row##P<7>, row##P<8> }
static const RowFn FN[5][9] = { NROW(T), NROW(C), NROW(G), NROW(X), NROW(Y) };
static const char PN[5] = { 'T', 'C', 'G', 'X', 'Y' };
static const uint32_t CHCRS[3] = { 0x11000000u, 0x11000100u, 0x11430100u };
static const uint32_t BCRS[2] = { 0x20u, 0x10020u };
static Row rows[3][2][5][9];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}
static uint32_t getSR() { uint32_t v; __asm__ volatile("mfc0 %0, $12" : "=r"(v)); return v; }
static void setSR(uint32_t v) { __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(v)); }

int main() {
    printf("\ncdrom/cd-dma3grid2\n");
    printf("A 32-word DMA3 out of the CD FIFO (unchopped / chopped, BCR upper half 0 / 1); N nops after its CHCR store, ONE probe (GTE first in X / Y).\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    setSR(getSR() | 0x40000000u);
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x DPCR %08x SR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F8010F0), getSR());
    Row scratch;
    for (int c = 0; c < 3; c++)
        for (int b = 0; b < 2; b++)
            for (int p = 0; p < 5; p++)
                for (int n = 0; n < 9; n++) {
                    if (!need()) goto out;
                    FN[p][n](0, BCRS[b], &scratch);   /* no transfer: the row's code into the cache */
                    FN[p][n](CHCRS[c], BCRS[b], &rows[c][b][p][n]);
                }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int c = 0; c < 3; c++)
        for (int b = 0; b < 2; b++)
            for (int p = 0; p < 5; p++) {
                printf("%08x B%x P%c:", CHCRS[c], BCRS[b], PN[p]);
                for (int n = 0; n < 9; n++) { const Row &r = rows[c][b][p][n]; printf(" N%u:%u/%u", n, r.t, r.end); }
                printf("\n");
            }
    printf("\nDone.\n");
    for (;;) {}
}
