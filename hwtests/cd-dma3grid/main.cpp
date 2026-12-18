/*
 * cdrom/cd-dma3grid - one CPU access N nops after an unchopped DMA3's CHCR store, every N from 0 to 8, at four positions of the code in
 * its cache line (2026-12-18, spu-fuzz at main's ask; the owner is AngryEmpath).
 *
 * WHY. The console fuzzer's prefix ladder (r495, experiments/spuwgap/ladsteps.js): a CD status read two instructions after an unchopped
 * DMA3's CHCR store beats the transfer on the SCPH-7001 and waits the whole of it here (r3 900012-309 op 2: 63 words, -1539 cycles, paid
 * back at the next GP0 store, +1542; 900010-308 op 16 -1036; 900014-307 op 7 -726 - about 24 cycles a word). hwtests/cd-dma3free on the
 * 7001 x3 put the console's beat / wait edge between 3 and 4 nops (N0 waits, N2 beats, N4 waits) where this core waits from N0 and beats
 * to N4; cd-dma3start put it elsewhere, so the CD session read the edge as "one cycle of where the code sits" (src KNOWN-OPEN v0.377.428
 * (2), STATUS "A CPU read beside a chopped DMA3 out of the CD"). This test steps N by one and moves the code by K nops before the first
 * timer read - K shifts where the CHCR store and the probe sit in their 16-byte line without changing N - so a cycle count from the
 * store and a line position read differently.
 *
 * WHAT IT DOES. cd-dma3free's load (a sector in the data FIFO, the drive paused). Then rows, each run once with CHCR 0 first (its code
 * into the cache): MADR, BCR 32 stored, K nops, Timer 2 read, CHCR 11000000h stored, N nops, ONE probe P, Timer 2 read; CHCR polled until
 * Busy clears (bounded), the time read again.
 *   P: T none (the second timer read itself, on-die), D DMA3 BCR (lw 1F8010B4h, on-die), C CD status (lbu 1F801800h, as the fuzzer's stat
 *      op), R uncached RAM load (lw A0xxxxxxh), W uncached RAM store (sw), G GP0 store of a NOP command (sw 1F801810h, as the fuzzer's gp0 op)
 *   N 0..8, K 0..3. Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "P<p> K<k>: N0 .. N8" each t/end - cycles from before the CHCR store to after the second timer read, and to Busy seen
 * clear. A probe that beats the transfer reads small t; one that waits reads about the transfer. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3grid --disc --ntsc --settle=600 --frames=12000 --quiet=6000`.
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
static volatile uint32_t ramword;
struct Row { uint16_t t, end; };
#define T2 0x1F801120u

#define DEFROW(P, PRB) template <int N, int K> static void __attribute__((noinline, aligned(16))) row##P(uint32_t ch, uint32_t ad, Row *r) { \
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF; \
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 32); \
    uint32_t s, e; \
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n move $t9, %3\n .rept %5\n nop\n.endr\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n" \
                     ".rept %4\n nop\n.endr\n" PRB " lhu %1, 0x1120($t8)\n nop\n .set reorder\n" \
                     : "=&r"(s), "=&r"(e) : "r"(ch), "r"(ad), "i"(N), "i"(K) : "t1", "t8", "t9", "memory"); \
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { } \
    const uint16_t f = *(volatile uint16_t *)T2; \
    r->t = (uint16_t)(e - s); r->end = (uint16_t)(f - s); }
DEFROW(T, "")
DEFROW(D, "lw $t1, 0x10B4($t8)\n")
DEFROW(C, "lbu $t1, 0x1800($t8)\n")
DEFROW(R, "lw $t1, 0($t9)\n")
DEFROW(W, "sw $t8, 0($t9)\n")
DEFROW(G, "sw $zero, 0x1810($t8)\n")
typedef void (*RowFn)(uint32_t, uint32_t, Row *);
#define NROW(P, K) { row##P<0, K>, row##P<1, K>, row##P<2, K>, row##P<3, K>, row##P<4, K>, row##P<5, K>, row##P<6, K>, row##P<7, K>, row##P<8, K> }
#define PROW(P) { NROW(P, 0), NROW(P, 1), NROW(P, 2), NROW(P, 3) }
static const RowFn FN[6][4][9] = { PROW(T), PROW(D), PROW(C), PROW(R), PROW(W), PROW(G) };
static const char PN[6] = { 'T', 'D', 'C', 'R', 'W', 'G' };
static Row rows[6][4][9];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

int main() {
    printf("\ncdrom/cd-dma3grid\n");
    printf("A 32-word unchopped DMA3 out of the CD FIFO; K nops of code offset, N nops after its CHCR store, ONE probe, then Timer 2.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F8010F0));
    const uint32_t ram = ((uint32_t)&ramword & 0x1FFFFFFF) | 0xA0000000u;
    Row scratch;
    for (int p = 0; p < 6; p++)
        for (int k = 0; k < 4; k++)
            for (int n = 0; n < 9; n++) {
                if (!need()) goto out;
                FN[p][k][n](0, ram, &scratch);   /* no transfer: the row's code into the cache */
                FN[p][k][n](0x11000000u, ram, &rows[p][k][n]);
            }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int p = 0; p < 6; p++)
        for (int k = 0; k < 4; k++) {
            printf("P%c K%u:", PN[p], k);
            for (int n = 0; n < 9; n++) { const Row &r = rows[p][k][n]; printf(" N%u:%u/%u", n, r.t, r.end); }
            printf("\n");
        }
    printf("\nDone.\n");
    for (;;) {}
}
