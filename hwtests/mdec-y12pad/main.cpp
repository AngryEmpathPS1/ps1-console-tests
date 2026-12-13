/*
 * mdec/mdec-y12pad - does a colour decode's first output wait on the command's LENGTH (its input words), not only its content?
 * (2026-12-13, the MDEC session, from cold-io's mrv map; the owner is AngryEmpath)
 *
 * WHY. cold-io's mrv (one DC-only 24 bpp macroblock, a 32-word command: 6 data words and 26 of FE00h padding) puts the consoles' first
 * DMA1 block ~60 cycles LATER than v0.377.465 at every refresh phase (experiments/mdec1/mrvlock/map-4lock.txt), where mdec-y12gap
 * (the same kind of macroblock, an 8-word command) puts it where the core does (1817 / 1815 on the 7001). The core decodes both alike:
 * it takes a DMA0 block's words at once and times the decode from the command. If the consoles' decode waits for the input words to
 * arrive (or to be read through), a longer command starts its output later.
 *
 * WHAT. mdec-y12gap's probe (a register-only countdown, then ONE status read and DMA1's MADR; T from the command) on ONE macroblock,
 * its command padded with FE00FE00h to P words (8, 16, 32, 64) in ONE DMA0 block. Rows: DMA1 bs 32 at each P; DMA1 off at each P (the
 * 32-word request, 6C00, with no pull in the way).
 *
 * FORECAST (frozen before any console run, docs/status-pending/mdec.md): v0.377.465 prints the same T at every P. A decode clocked from
 * the last input word moves the first block / the 6C00 by ~2.5 cycles a padding word (P 32 ~+60, P 64 ~+140).
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-y12pad --raw`.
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
static uint32_t out[600];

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
    printf("Y mb%d bs%d p%d:", mb, bs, g_w);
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
    printf("\nmdec/mdec-y12pad\n");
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
    row(1, 32, 16, 380, 1500);
    row(1, 32, 32, 380, 1500);
    row(1, 32, 64, 380, 1500);
    row(1, 0, 8, 380, 900);
    row(1, 0, 16, 380, 900);
    row(1, 0, 32, 380, 900);
    row(1, 0, 64, 380, 900);
    row(1, 32, 8, 380, 1500);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-y12pad: Done.\n");
    for (;;) VSync(0);
}
