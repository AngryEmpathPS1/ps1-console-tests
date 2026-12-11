/*
 * mdec/mdec-drain2 - DMA1 from a FULL output FIFO, probed by ONE read K cycles after its CHCR store (2026-12-11, the MDEC session;
 * the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-drain: a one-block DMA1 (8, 16 or 32 words, the decode finished before DMA1 is armed) reads CHCR clear +20..+27
 * later on the SCPH-7001, 7501-u2 and 7502 than v0.377.443, flat in the word count; the rows of several blocks are worse and not
 * monotone, and mdec-edge3 showed the consoles' DMA register reads answering in the middle of a block (MADR seen 4 words in). A poll
 * loop is an observer there. So: no loop. After the store, K cached nops, ONE read of the probe, the timer around it.
 *
 * WHAT IT DOES. A 4 bpp decode of 1 or 4 DC-only blocks (8 or 32 words), DMA0 of its padded 32 words, finished; DMA1 armed at 4,096
 * cycles, block size bs. Then K = 0, 4 ... 124 nops and one read of: c DMA1's CHCR, m DMA1's MADR, r the last output word (uncached),
 * i DICR. Each run twice (the second, cached, is printed). Printed per K: T/v - T = timer cycles from the store to after the read
 * (it includes the read's own wait), v = what it read (c: 1 busy 0 clear; m: words moved; r: 1 arrived; i: 1 flag set).
 *
 * READ IT LIKE THIS. The block on the bus a few cycles after the store, done ~0.8 cycles a word later. An end cost: r arrives at the
 * block's end, c clears later. A late start: r and c late together. A read that waits for the block: T jumps where K falls inside
 * the block. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-drain2 --raw`.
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
#define DICR      0x1F8010F4
#define MDEC_STAT 0x1F801824
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)

static uint32_t in[64];
static uint32_t out[64];
static int g_w, g_ow, g_bs;

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void build(int n) {
    uint16_t *hw = (uint16_t *)in;
    int h = 0;
    for (int b = 0; b < n; b++) { hw[h++] = (1 << 10) | ((b * 37 + 11) & 0xFF); hw[h++] = 0xFE00; }
    int w = h / 2;
    while (w < 32) in[w++] = 0xFE00FE00;
    g_w = w;
}
static uint32_t g_T, g_v;

template <int K, char P> static void __attribute__((noinline)) probe() {
    for (int i = 0; i < 64; i++) out[i] = 0xA5A5A5A5u;
    write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00800000u) | (1u << 17) | (1u << 25));
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | g_w);
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    write32(DMA1_MADR, m0);
    write32(DMA1_BCR, ((g_ow / g_bs) << 16) | g_bs);
    volatile uint32_t *lastw = (volatile uint32_t *)(((uint32_t)&out[g_ow - 1] & 0x1FFFFFFF) | 0xA0000000);
    write32(0x1F801820, (1u << 29) | (g_w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    { uint32_t c = 0; uint16_t lt = T2; while (c < 4096) { const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t; } }
    uint32_t v;
    const uint16_t t0 = T2;
    VR32(DMA1_CHCR) = 0x01000200;
    __asm__ volatile(".set noreorder\n.rept %0\nnop\n.endr\n.set reorder" : : "i"(K) : "memory");
    switch (P) {
        case 'c': v = (VR32(DMA1_CHCR) >> 24) & 1; break;
        case 'm': v = (VR32(DMA1_MADR) - m0) >> 2; break;
        case 'r': v = *lastw != 0xA5A5A5A5u; break;
        default:  v = (VR32(DICR) >> 25) & 1; break;
    }
    const uint16_t t1 = T2;
    g_T = (uint16_t)(t1 - t0); g_v = v;
    { uint32_t g = 0; while ((VR32(DMA1_CHCR) & 0x01000000u) && ++g < 100000) { } }
    if (VR32(DMA1_CHCR) & 0x01000000u) write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
    mdec_ctrl(0);
    write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00820000u) | (1u << 25));
}
typedef void (*Fn)();
#define K8(P, b) probe<b, P>, probe<b + 4, P>, probe<b + 8, P>, probe<b + 12, P>, probe<b + 16, P>, probe<b + 20, P>, probe<b + 24, P>, probe<b + 28, P>
#define KS(P) { K8(P, 0), K8(P, 32), K8(P, 64), K8(P, 96) }
static const Fn FC[32] = KS('c'), FM[32] = KS('m'), FR[32] = KS('r'), FI[32] = KS('i');

static void row(int n, int bs) {
    build(n); g_ow = n * 8; g_bs = bs;
    static const char PN[] = "cmri";
    const Fn *F[4] = { FC, FM, FR, FI };
    for (int p = 0; p < 4; p++) {
        printf("w%d bs%d %c:", g_ow, bs, PN[p]);
        for (int k = 0; k < 32; k++) {
            flushCache();
            F[p][k](); resetMdec();
            F[p][k](); resetMdec();
            printf(" %u/%u", (unsigned)g_T, (unsigned)g_v);
        }
        printf("\n");
    }
}

int main() {
    printf("\nmdec/mdec-drain2\n");
    printf("DMA1 from a full output FIFO, one read K = 0, 4 ... 124 nops after its CHCR store (c CHCR busy, m MADR words moved,\n");
    printf("r last word arrived, i DICR ch1 flag): per K, T/v = timer cycles from the store to after the read / the value. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    row(1, 8);
    row(4, 32);
    row(4, 16);
    row(4, 8);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-drain2: Done.\n");
    for (;;) VSync(0);
}
