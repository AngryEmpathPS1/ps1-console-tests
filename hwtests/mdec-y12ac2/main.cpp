/*
 * mdec/mdec-y12ac2 - mdec-y12ac with DMA0 in blocks of 32 (y12ac sent 96 / 192 words as ONE block: the consoles
 * sat at B405, asking for input; ac 0 and ac 8 read the same to the cycle on every console). mdec-y12gap with AC coefficients: does the colour stream's pace depend on what the blocks hold?
 * (2026-12-12, the MDEC session, from FF9's own macroblocks; the owner is AngryEmpath)
 *
 * WHY (y12ac, 2026-12-12). mdec-y12gap's DC-only rows fit a word clock of ~8.4 cycles a word slowed ~2 a word by DMA1's pulls
 * (experiments/mdec1/_mkwclock.js), but FF9's own macroblocks (mdecseed:ff9, real AC blocks) want ~3.2 for the status timeline and ~2.3
 * for DMA1's end: the pace is not uniform. This sweeps the AC count per block (0, 8, 24, 62 coefficients, run 0, levels 1 and 3FFh)
 * at bs 32 and with DMA1 off, so content-dependent decode time and the pull stall come apart. The rest is y12gap's:
 *
 * WHY (y12gap). mdecseed:ff9 (FF9's macroblocks, the consoles agreeing; FF7's player decodes the same shape): with 18 MDEC status reads ~40 cycles
 * apart, every console reads the output FIFO EMPTY between Y1's words and Y2's (6400 6400 E400 6401, bit 31). v0.377.453 never does, and
 * its DMA1 ends 1-4 poll turns early. With DMA1 blocks of 32 and 48-word quadrants (24 bpp) the FIFO cannot run empty there if a block
 * waits for 32 words, which is what this core does. It can if DMA1, once a block starts, takes each word as it is made. That would also
 * explain hwtests/mdec-tail2, where no console shows the out request (bit 27) in the last ~160 cycles before DMA1's end.
 *
 * WHAT. One 24 bpp decode (1 or 2 macroblocks of DC-only blocks), DMA0 in, then a register-only countdown of D iterations (3 cycles each,
 * cached), then ONE read of the MDEC status, ONE of DMA1's MADR and the timer. D is swept in steps of 6 (18 cycles) from before the
 * first word to after the last. Each point runs twice after a cache flush and the second is printed. A row prints "T:SSSS:w" only where
 * the status' top half (SSSS) or the words moved (w) changes: T = cycles from the command to after the reads.
 * Rows: DMA1 at block size 32, at 8, and DMA1 off (the FIFO fills and holds: the control).
 *
 * READ IT LIKE THIS. With bs 32: E4xx (bit 31, FIFO empty) between a block's start and the quadrant's end = words taken as made; 6Cxx /
 * 64xx through a quadrant until 32 are out = whole blocks. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-y12ac2 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DMA1_MADR 0x1F801090
#define DMA1_BCR  0x1F801094
#define DMA1_CHCR 0x1F801098
#define DPCR      0x1F8010F0
#define MDEC_STAT 0x1F801824
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)

static uint32_t in[1200];
static uint32_t out[600];

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }

static int g_mb, g_bs, g_w, g_ac;
static uint32_t g_outw;
static void prep() {
    const int blocks = g_mb * 6;
    uint16_t *h = (uint16_t *)in; int n = 0;
    for (int b = 0; b < blocks; b++) { h[n++] = (uint16_t)((1u << 10) | ((b * 37 + 11) & 0xFF)); for (int k = 0; k < g_ac; k++) h[n++] = (uint16_t)(((k * 5 + b) & 3) == 0 ? 0x3FF : 1); h[n++] = 0xFE00; }
    while (n & 63) h[n++] = 0xFE00;   /* padded to 32 words, as games pad */
    int w = n / 2;
    g_w = w;
    g_outw = 192u * g_mb;
}
static inline uint16_t start() {
    for (uint32_t i = 0; i < g_outw; i++) out[i] = 0xA5A5A5A5u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((uint32_t)(g_w / 32) << 16) | 32u);   /* games' DMA0: bs 32 */
    if (g_bs) { write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF); write32(DMA1_BCR, ((g_outw / g_bs) << 16) | (uint32_t)g_bs); }
    const uint16_t t0 = T2;
    write32(0x1F801820, (1u << 29) | (2u << 27) | (uint32_t)g_w);   /* decode, 24 bpp */
    write32(DMA0_CHCR, 0x01000201);
    if (g_bs) write32(DMA1_CHCR, 0x01000200);
    return t0;
}
static void finish() {
    uint32_t g = 0; while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 200000) { }
    if ((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) {
        write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~0x01000000u);
        write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
    }
    mdec_ctrl(0);
}

static uint32_t a_T, a_s, a_w;
static void __attribute__((noinline)) one(uint32_t d) {
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    const uint16_t t0 = start();
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    const uint32_t s = VR32(MDEC_STAT);
    const uint32_t m = VR32(DMA1_MADR);
    const uint16_t t1 = T2;
    a_T = (uint16_t)(t1 - t0); a_s = s >> 16; a_w = g_bs ? ((m & 0xFFFFFF) - m0) >> 2 : 0;
    finish();
}
static void row(int mb, int bs, uint32_t d0, uint32_t d1) {
    g_mb = mb; g_bs = bs; prep();
    printf("Y mb%d bs%d ac%d:", mb, bs, g_ac);
    uint32_t ls = 0xFFFFFFFFu, lw = 0xFFFFFFFFu;
    for (uint32_t d = d0; d < d1; d += 6) {
        flushCache();
        one(d); resetMdec();
        one(d); resetMdec();
        if (a_s != ls || a_w != lw) { printf(" %u:%04x:%u", (unsigned)a_T, (unsigned)a_s, (unsigned)a_w); ls = a_s; lw = a_w; }
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-y12ac2\n");
    printf("Y: one 24 bpp decode, ONE read of the MDEC status and DMA1's MADR after a register-only delay; T:status-top:words where\n");
    printf("either changes. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    static const int AC[3] = { 0, 24, 62 };
    for (int i = 0; i < 3; i++) { g_ac = AC[i]; row(1, 32, 380, 1800); row(1, 0, 380, 1800); }
    g_ac = 24; row(2, 32, 380, 2700);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-y12ac2: Done.\n");
    for (;;) VSync(0);
}
