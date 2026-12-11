/*
 * mdec/mdec-dma1x2 - which CPU access, repeated during a DMA1 of block size 8, makes it slow (2026-12-11, the MDEC session; the owner
 * is AngryEmpath).
 *
 * WHY. hwtests/mdec-dma1x on the SCPH-7001, 7501-u2 and 7502: a loop polling ANY target - none included - until the last output word
 * arrives makes a decode's DMA1 at block size 8 end +710 (mono) / +1,375 (colour) late; block size 32 hardly; with no loop (one read
 * after a register-only delay) it ends on time. Each pass of that loop read Timer 2 (I/O) and the last word (uncached RAM).
 *
 * WHAT IT DOES. The decode as in mdec-dma1x; then D passes of a loop whose body is ONE kind of access: alu (none), tmr Timer 2's count,
 * ram an unrelated uncached RAM word, sp the scratchpad, ist I_STAT, wr an uncached RAM store; then one read of DMA1's MADR and the
 * timer. D is swept; printed per row and access: the end bracket "a<b" - the last T (cycles from the command, after the MADR read) with
 * words still to come and the first T with all of them - and P = cycles a pass.
 *
 * READ IT LIKE THIS. The access that moves the end is the one DMA1 waits for at block size 8. No assertions - compare against your
 * emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-dma1x2 --raw`.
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
#define I_STAT    0x1F801070
#define MDEC_STAT 0x1F801824
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)

static uint32_t in[160];
static uint32_t out[600];
static uint32_t other[4];

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }

static int g_depth, g_mb, g_bs, g_w;
static uint32_t g_outw;
static void prep() {
    const int blocks = g_depth >= 2 ? g_mb * 6 : g_mb;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; while (w & 7) in[w++] = 0xFE00FE00u;
    g_w = w;
    g_outw = g_depth == 2 ? 192u * g_mb : g_depth == 3 ? 128u * g_mb : 16u * g_mb;
}
static inline uint16_t start() {
    for (uint32_t i = 0; i < g_outw; i++) out[i] = 0xA5A5A5A5u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | (uint32_t)g_w);
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((g_outw / g_bs) << 16) | (uint32_t)g_bs);
    const uint16_t t0 = T2;
    write32(0x1F801820, (1u << 29) | ((uint32_t)g_depth << 27) | (uint32_t)g_w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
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

static uint32_t r_T, r_w;
template <int L> static void __attribute__((noinline)) one(uint32_t d) {
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    volatile uint32_t *ram = (volatile uint32_t *)(((uint32_t)&other[0] & 0x1FFFFFFF) | 0xA0000000);
    volatile uint32_t *sp = (volatile uint32_t *)0x1F800100;
    volatile uint32_t *ist = (volatile uint32_t *)(0xA0000000u | I_STAT);
    uint32_t acc = 0;
    const uint16_t t0 = start();
    for (uint32_t i = 0; i < d; i++) {
        switch (L) {
            case 0: __asm__ volatile("nop"); break;
            case 1: acc += T2; break;
            case 2: acc += *ram; break;
            case 3: acc += *sp; break;
            case 4: acc += *ist; break;
            default: *ram = i; break;
        }
    }
    const uint32_t m = VR32(DMA1_MADR);
    const uint16_t t1 = T2;
    r_T = (uint16_t)(t1 - t0); r_w = ((m & 0xFFFFFF) - m0) >> 2;
    other[3] = acc;
    finish();
}
typedef void (*F)(uint32_t);
static const F FN[6] = { one<0>, one<1>, one<2>, one<3>, one<4>, one<5> };
static const char *const LN[6] = { "alu", "tmr", "ram", "sp", "ist", "wr" };

static void row(const char *name, int depth, int mb, int bs) {
    g_depth = depth; g_mb = mb; g_bs = bs; prep();
    printf("%s bs%d", name, bs);
    for (int l = 0; l < 6; l++) {
        /* the pass's cost first: 64 passes with no transfer running is not possible here, so take it from two D */
        uint32_t lo = 0, hi = 0, tA = 0, tB = 0;
        flushCache(); FN[l](40); resetMdec(); FN[l](40); resetMdec(); tA = r_T;
        FN[l](80); resetMdec(); tB = r_T;
        /* D from 1 upward in steps until all words are in */
        const uint32_t step = l == 0 ? 24 : 6;
        for (uint32_t d = 1; d < 6000; d += step) {
            FN[l](d); resetMdec();
            FN[l](d); resetMdec();
            if (r_w < g_outw) lo = r_T; else { hi = r_T; break; }
        }
        printf(" %s %u<%u P%u;", LN[l], (unsigned)lo, (unsigned)hi, (unsigned)((tB - tA) / 40));
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-dma1x2\n");
    printf("A decode's DMA1 end under D passes of one CPU access (alu, Timer 2, uncached RAM read, scratchpad, I_STAT, RAM store):\n");
    printf("the last T with words to come < the first T with all, P = cycles a pass (from 40 vs 80 passes). No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    row("m8 n4", 1, 4, 8);
    row("c15 1", 3, 1, 8);
    row("m8 n4", 1, 4, 32);
    row("c15 1", 3, 1, 32);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-dma1x2: Done.\n");
    for (;;) VSync(0);
}
