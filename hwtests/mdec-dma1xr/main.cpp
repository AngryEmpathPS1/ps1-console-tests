/*
 * mdec/mdec-dma1xr - DMA1's staircase inside one long decode, and what a CPU poll of each target does to it (2026-12-11, the MDEC
 * session; an AI's 2026-12-11b section 3 experiments A and B; the owner is AngryEmpath).
 *
 * THIS COPY (mdec-dma1xr): mdec-dma1x's first row ended on time on three consoles where mdec-padbs / mdec-first2, the same
 * decode and code, end ~+730 late; it adds every sample (R rows) around the end, before and after a repeat of that row.
 *
 * WHY. v0.377.446: DMA1's blocks from a full FIFO are 8 cycles apart (mdec-drain2). Two things stay open. (1) Blocks paced by the decode
 * end +27..+37 late at block size 32 (mdec-edge2) with the first block on time: a one-time shift, a cost per block hidden by the
 * decode's slack, or the last block only give the same END - only the time of each block inside one DMA tells them apart. (2) A loop
 * reading DMA1's MADR at block size 8 slows the console's DMA1 by 700-1,400 cycles (mdec-edge3): DMA1's own register, or any bus read?
 *
 * A - STAIRCASE. A decode (DMA0 in, DMA1 out at block size bs), then a register-only countdown of D iterations (3 cycles each,
 * cached), then ONE read of DMA1's MADR and the timer: "T:w" = cycles from the command to after the read, words moved. No poll loop.
 * Rows: m8 = mono 8 bpp DC-only blocks (16 words each), c15 = colour 15 bpp macroblocks (128 words each).
 *
 * B - POLL TARGETS. The same decode; the CPU loops { read the target; read the timer; read the last output word } until that word
 * arrives (or a limit). Printed per target: E/n = cycles from the command to seeing the last word / loop passes. Targets: - none
 * (the loop without a target read), sp scratchpad, ram an unrelated uncached RAM word, ist I_STAT, bcr / chc / mad DMA1's BCR / CHCR /
 * MADR, m0 DMA0's MADR, m2 DMA2's MADR (idle), dpc DPCR, mst MDEC status. Four skews (0/5/10/15 nops) each.
 *
 * READ IT LIKE THIS. A: each block's first appearance against your core's. B: a slowdown on every bus read = a handback cost; on
 * DMA1's registers only = a register interlock. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-dma1x --raw`.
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
#define DMA2_MADR 0x1F8010A0
#define DPCR      0x1F8010F0
#define DICR      0x1F8010F4
#define I_STAT    0x1F801070
#define MDEC_STAT 0x1F801824
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)
#define LIMIT 60000u

static uint32_t in[160];
static uint32_t out[600];
static uint32_t other[4];

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static inline void skew(int k) {
    switch (k) {
        case 0: break;
        case 1: __asm__ volatile(".set noreorder\n.rept 5\nnop\n.endr\n.set reorder" ::: "memory"); break;
        case 2: __asm__ volatile(".set noreorder\n.rept 10\nnop\n.endr\n.set reorder" ::: "memory"); break;
        default: __asm__ volatile(".set noreorder\n.rept 15\nnop\n.endr\n.set reorder" ::: "memory"); break;
    }
}

static int g_depth, g_mb, g_bs, g_w;
static uint32_t g_outw;
static void prep() {
    const int blocks = g_depth >= 2 ? g_mb * 6 : g_mb;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; while (w & 7) in[w++] = 0xFE00FE00u;
    g_w = w;
    g_outw = g_depth == 2 ? 192u * g_mb : g_depth == 3 ? 128u * g_mb : 16u * g_mb;
}
/* arms everything and stores the command; returns the timer value at the command */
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

/* A: one MADR read after D countdown iterations */
static uint32_t a_T, a_w;
static void __attribute__((noinline)) stairOne(uint32_t d) {
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    const uint16_t t0 = start();
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    const uint32_t m = VR32(DMA1_MADR);
    const uint16_t t1 = T2;
    a_T = (uint16_t)(t1 - t0); a_w = ((m & 0xFFFFFF) - m0) >> 2;
    finish();
}
/* every sample, T:w:busy, m8 n8 bs8 */
static void rawRow(uint32_t d0, uint32_t d1, uint32_t st) {
    g_depth = 1; g_mb = 8; g_bs = 8; prep();
    printf("R m8 n8 bs8:");
    for (uint32_t d = d0; d < d1; d += st) { flushCache(); stairOne(d); resetMdec(); stairOne(d); resetMdec(); printf(" %u:%u", (unsigned)a_T, (unsigned)a_w); }
    printf("\n");
}
static void stairRow(const char *name, int depth, int mb, int bs, uint32_t step, int pts) {
    g_depth = depth; g_mb = mb; g_bs = bs; prep();
    printf("A %s bs%d step%u:", name, bs, (unsigned)step);
    uint32_t lastW = 0xFFFFFFFFu;
    for (int i = 0; i < pts; i++) {
        const uint32_t d = 1 + step * (uint32_t)i;
        flushCache();
        stairOne(d); resetMdec();
        stairOne(d); resetMdec();
        if (a_w != lastW) { printf(" %u:%u", (unsigned)a_T, (unsigned)a_w); lastW = a_w; }
        if (a_T > LIMIT) break;
    }
    printf("\n");
}

/* B: poll a target until the last output word arrives */
static uint32_t b_E, b_n;
template <int TG> static void __attribute__((noinline)) pollOne(int k) {
    volatile uint32_t *lastw = (volatile uint32_t *)(((uint32_t)&out[g_outw - 1] & 0x1FFFFFFF) | 0xA0000000);
    volatile uint32_t *tg;
    switch (TG) {
        case 1: tg = (volatile uint32_t *)0x1F800100; break;                                         /* scratchpad */
        case 2: tg = (volatile uint32_t *)(((uint32_t)&other[0] & 0x1FFFFFFF) | 0xA0000000); break;  /* unrelated RAM, uncached */
        case 3: tg = (volatile uint32_t *)(0xA0000000u | I_STAT); break;
        case 4: tg = (volatile uint32_t *)(0xA0000000u | DMA1_BCR); break;
        case 5: tg = (volatile uint32_t *)(0xA0000000u | DMA1_CHCR); break;
        case 6: tg = (volatile uint32_t *)(0xA0000000u | DMA1_MADR); break;
        case 7: tg = (volatile uint32_t *)(0xA0000000u | DMA0_MADR); break;
        case 8: tg = (volatile uint32_t *)(0xA0000000u | DMA2_MADR); break;
        case 9: tg = (volatile uint32_t *)(0xA0000000u | DPCR); break;
        case 10: tg = (volatile uint32_t *)(0xA0000000u | MDEC_STAT); break;
        default: tg = 0; break;
    }
    uint32_t acc = 0, c = 0, n = 0;
    uint16_t lt = start();
    skew(k);
    for (;;) {
        if (TG) acc += *tg;
        const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t; n++;
        if (*lastw != 0xA5A5A5A5u) break;
        if (c > LIMIT) { c = 0; break; }
    }
    b_E = c; b_n = n; other[3] = acc;
    finish();
}
typedef void (*PF)(int);
static const PF PFN[11] = { pollOne<0>, pollOne<1>, pollOne<2>, pollOne<3>, pollOne<4>, pollOne<5>, pollOne<6>, pollOne<7>, pollOne<8>, pollOne<9>, pollOne<10> };
static const char *const PNAME[11] = { "-", "sp", "ram", "ist", "bcr", "chc", "mad", "m0", "m2", "dpc", "mst" };
static void pollRow(const char *name, int depth, int mb, int bs) {
    g_depth = depth; g_mb = mb; g_bs = bs; prep();
    printf("B %s bs%d", name, bs);
    for (int t = 0; t < 11; t++) {
        printf(" %s", PNAME[t]);
        for (int k = 0; k < 4; k++) {
            flushCache();
            PFN[t](k); resetMdec();
            PFN[t](k); resetMdec();
            printf(" %u/%u", (unsigned)b_E, (unsigned)b_n);
        }
        printf(";");
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-dma1xr\n");
    printf("A: one DMA1 MADR read after a register-only delay, T:words from the command. B: a poll of each target until the last\n");
    printf("word arrives, E/loop passes per skew. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    stairRow("m8 n8", 1, 8, 8, 24, 72);
    rawRow(1400, 1800, 6);
    stairRow("m8 n8", 1, 8, 8, 24, 72);
    rawRow(1400, 1800, 6);
    stairRow("m8 n8", 1, 8, 32, 24, 72);
    stairRow("c15 4", 3, 4, 32, 48, 96);
    stairRow("c15 4", 3, 4, 8, 48, 96);
    pollRow("m8 n4", 1, 4, 8);
    pollRow("m8 n4", 1, 4, 32);
    pollRow("c15 1", 3, 1, 8);
    pollRow("c15 1", 3, 1, 32);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-dma1xr: Done.\n");
    for (;;) VSync(0);
}
