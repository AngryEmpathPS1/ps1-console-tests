/*
 * mdec/mdec-shape24 - which decodes end ~50 late: DC-only blocks or real ones, short decodes or a column (2026-12-11, the MDEC session;
 * the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-place24 / busy24 on the SCPH-7001, 7501-u2 and 7502: a short padded decode of DC-only blocks ends +~50 late (its
 * first DMA1 block on time). hwtests/mdec-slices / mdec-replay (FF9's own command and DMA timetable, six consoles identical): its last
 * column ends with no such delay. v0.377.448 put the +50 on every decode and read FF9 worse at every phase; v0.377.450 took it off.
 * What separates them - the blocks (DC-only against FF9's own), or the length (1-2 macroblocks against a 14-macroblock column)?
 *
 * WHAT IT DOES. As mdec-place24 (one read of DMA1's MADR, the MDEC status and Timer 2 after D register-only passes; T:w:b where words
 * or busy change), 24 bpp, DMA0 in and DMA1 out at bs 32, one DMA1 start for the whole decode, every command padded to 32 words with
 * FE00FE00h. Rows: DC n1 / n2 / n14 (place24's DC-only blocks) and FF n1 / n2 / n14 (FF9's first macroblocks, its own run-levels,
 * experiments/mdec1/mkshape24.js -> ff9mb.h; a macroblock ending mid-word has FE00h in the word's other half). A 14-macroblock row
 * sweeps D only around its end, from where a polled run saw busy clear (P: that T) - 600 cycles before it on.
 *
 * READ IT LIKE THIS. Against your emulator: the last w and the busy clear of each row. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-shape24 --raw`.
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

#include "ff9mb.h"
static uint32_t in[768];
static uint32_t out[2700];

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }

static int g_w, g_depth;
static uint32_t g_outw;
static void prep(int depth, int mb, int ff) {
    int w;
    if (ff) {
        const int h = ff9end[mb - 1];
        w = (h + 1) / 2;
        for (int k = 0; k < w; k++) in[k] = ff9mb[k];
        if (h & 1) in[w - 1] = (in[w - 1] & 0xFFFFu) | 0xFE000000u;
    } else {
        const int blocks = mb * 6;
        for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
        w = blocks;
    }
    while (w % 32) in[w++] = 0xFE00FE00u;
    g_w = w; g_depth = depth; g_outw = (depth == 2 ? 192u : 128u) * mb;
}
static uint32_t r_T, r_w, r_b;
static void __attribute__((noinline)) one(uint32_t d) {
    for (uint32_t i = 0; i < g_outw; i++) out[i] = 0xA5A5A5A5u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((uint32_t)(g_w / 32) << 16) | 32u);
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    write32(DMA1_MADR, m0);
    write32(DMA1_BCR, ((g_outw / 32) << 16) | 32u);
    const uint16_t t0 = T2;
    write32(0x1F801820, (1u << 29) | ((uint32_t)g_depth << 27) | (uint32_t)g_w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    const uint32_t m = VR32(DMA1_MADR);
    const uint32_t st = VR32(MDEC_STAT);
    const uint16_t t1 = T2;
    r_T = (uint16_t)(t1 - t0); r_w = ((m & 0xFFFFFF) - m0) >> 2; r_b = (st >> 29) & 1;
    uint32_t g = 0; while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 200000) { }
    if ((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) {
        write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~0x01000000u);
        write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
    }
    mdec_ctrl(0);
}
static uint32_t polledEnd() {
    for (uint32_t i = 0; i < g_outw; i++) out[i] = 0xA5A5A5A5u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((uint32_t)(g_w / 32) << 16) | 32u);
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((g_outw / 32) << 16) | 32u);
    const uint16_t t0 = T2;
    write32(0x1F801820, (1u << 29) | ((uint32_t)g_depth << 27) | (uint32_t)g_w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    uint32_t g = 0; uint16_t t1 = t0;
    while (++g < 200000) { if (!((VR32(MDEC_STAT) >> 29) & 1)) { t1 = T2; break; } }
    while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 400000) { }
    mdec_ctrl(0); resetMdec();
    return (uint16_t)(t1 - t0);
}
static void row(const char *name, int depth, int mb, int ff) {
    prep(depth, mb, ff);
    printf("%s n%d:", name, mb);
    uint32_t d0 = 1;
    if (mb > 2) { flushCache(); polledEnd(); const uint32_t p = polledEnd(); printf(" P%u", (unsigned)p); d0 = p > 900 ? (p - 600) / 3 : 1; }
    uint32_t lw = 0xFFFFFFFFu, lb = 2;
    for (uint32_t d = d0; d < d0 + 3000; d += 8) {
        flushCache();
        one(d); resetMdec();
        one(d); resetMdec();
        if (r_w != lw || r_b != lb) { printf(" %u:%u:%u", (unsigned)r_T, (unsigned)r_w, (unsigned)r_b); lw = r_w; lb = r_b; }
        if (r_b == 0 && r_w >= g_outw) break;
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-shape24\n");
    printf("24 bpp, DC-only blocks or FF9's own, 1 / 2 / 14 macroblocks, padded; one read of DMA1's MADR and the status after a delay:\n");
    printf("T:words:busy where words or busy changes, T from the command. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    row("DC", 2, 1, 0);
    row("DC", 2, 2, 0);
    row("DC", 2, 14, 0);
    row("FF", 2, 1, 1);
    row("FF", 2, 2, 1);
    row("FF", 2, 14, 1);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-shape24: Done.\n");
    for (;;) VSync(0);
}
