/*
 * mdec/mdec-place24 - where a colour decode's extra ~67 cycles fall: each DMA1 block's arrival and busy's clear, one read a run
 * (2026-12-11, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-busy24 on the SCPH-7001, 7501-u2 and 7502: every padded 24 bpp decode (DMA0 in, DMA1 out at bs 32) ends
 * +62..+72 after v0.377.446's, flat in macroblocks (1, 2, 4) - one constant a decode (pm4's ~45 a mono decode is its family). At
 * the start (first block late), in the middle (a macroblock's first block), or at the end (the last block, busy)?
 *
 * WHAT IT DOES. The decode, then D register-only passes (3 cycles each, cached), then ONE read of DMA1's MADR, the MDEC status and the
 * timer: T:w:b = cycles from the command, words DMA1 has moved, busy (bit 29). D swept in steps of 8 (24 cycles); printed only where
 * w or b changes. Rows: 24 bpp n1 / n2, 15 bpp n1 / n2, each padded to 32 words with FE00FE00 (games' way).
 *
 * READ IT LIKE THIS. Against your emulator: a constant on every T = the start; on the later ones only = a macroblock's start; on the
 * last w and b only = the end. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-place24 --raw`.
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

static uint32_t in[64];
static uint32_t out[800];

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }

static int g_w, g_depth;
static uint32_t g_outw;
static void prep(int depth, int mb) {
    const int blocks = mb * 6;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; while (w % 32) in[w++] = 0xFE00FE00u;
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
    uint32_t g = 0; while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 20000) { }
    if ((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) {
        write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~0x01000000u);
        write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
    }
    mdec_ctrl(0);
}
static void row(const char *name, int depth, int mb) {
    prep(depth, mb);
    printf("%s n%d:", name, mb);
    uint32_t lw = 0xFFFFFFFFu, lb = 2;
    for (uint32_t d = 1; d < 3000; d += 8) {
        flushCache();
        one(d); resetMdec();
        one(d); resetMdec();
        if (r_w != lw || r_b != lb) { printf(" %u:%u:%u", (unsigned)r_T, (unsigned)r_w, (unsigned)r_b); lw = r_w; lb = r_b; }
        if (r_b == 0 && r_w >= g_outw) break;
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-place24\n");
    printf("A padded colour decode, DMA1 at bs 32; one read of DMA1's MADR and the MDEC status after a register-only delay:\n");
    printf("T:words:busy where words or busy changes, T from the command. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    row("24", 2, 1);
    row("24", 2, 2);
    row("15", 3, 1);
    row("15", 3, 2);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-place24: Done.\n");
    for (;;) VSync(0);
}
