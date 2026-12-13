/*
 * mdec/mdec-y12pad3 - the start AND the end of the same decodes, at a command's natural length and padded to 32 words
 * (2026-12-13, the MDEC session; the owner is AngryEmpath)
 *
 * WHY. hwtests/mdec-y12pad / y12pad2 (7001, 7501-u2, 1001 identical): a 32-word command's 32-word request (DMA1 off) comes 18-36 cycles
 * later than an 8-word one's, whatever its content. A uniform start delay in the core (experiments/mdec1/_mkburst.js, any rate) fits that
 * and loses slice24 / FF9's seed, whose long decodes v0.377.465 already ends right (experiments/mdec1/burst2/sides.txt). Does the delay
 * carry to the decode's END on the console, or does the decode catch it up (a start that waits, then stages that run on time)?
 *
 * WHAT. mdec-y12pad's probe (a register-only countdown, ONE status read and DMA1's MADR; T from the command), swept to past the busy end:
 * M = 1 macroblock at 8 and at 32 words, M = 4 at 24 and at 32 words (FE00h padding), DMA1 at bs 32 and off. The end is the first 8404 /
 * 2c04 -> idle status (bs 32) or the last stage step (off).
 *
 * FORECAST (frozen before any console run, docs/status-pending/mdec.md): CARRIES - every stage step and the end ~18-36 later at 32 words
 * than at the natural length, M 1 and M 4 alike. CATCHES UP - the first request later, the end the same. v0.377.465 prints the natural
 * and padded rows alike (hwtests/mdec-y12pad3/PREDICTED.txt).
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-y12pad3 --raw`.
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

static uint32_t in[160];
static uint32_t out[1024];   /* 5 macroblocks x 192 words */

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }

static int g_mb, g_bs, g_w, g_p;
static uint32_t g_outw;
static void prep() {
    const int blocks = g_mb * 6;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; while (w < g_p || (w & 7)) in[w++] = 0xFE00FE00u;
    g_w = w;
    g_outw = 192u * g_mb;
}
static inline uint16_t start() {
    for (uint32_t i = 0; i < g_outw; i++) out[i] = 0xA5A5A5A5u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | (uint32_t)g_w);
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
static void row(int mb, int bs, int p, uint32_t d0, uint32_t d1) {
    g_mb = mb; g_bs = bs; g_p = p; prep();
    printf("Y mb%d bs%d p%d:", mb, bs, g_w);   /* g_outw covers M macroblocks */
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
    printf("\nmdec/mdec-y12pad3\n");
    printf("Y: one 24 bpp macroblock padded to p words, ONE read of the MDEC status and DMA1's MADR after a register-only delay; T:status-top:words where\n");
    printf("either changes. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    row(1, 32, 8, 380, 1500);
    row(1, 32, 32, 380, 1500);
    row(1, 0, 8, 380, 1500);
    row(1, 0, 32, 380, 1500);
    row(4, 32, 24, 380, 4500);
    row(4, 32, 32, 380, 4500);
    row(4, 0, 24, 380, 4500);
    row(4, 0, 32, 380, 4500);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-y12pad3: Done.\n");
    for (;;) VSync(0);
}
