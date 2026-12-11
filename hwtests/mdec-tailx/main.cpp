/*
 * mdec/mdec-tailx - a decode's DMA1 end by the padding behind its last block and DMA1's block size (2026-12-11, the MDEC session; the
 * owner is AngryEmpath).
 *
 * THIS PROGRAM: mdec-dma1xr on three consoles - at bs 8 a mono decode's last 24 words come 8 per ~256 after the decoder should be
 * done, as if it went on making blocks (the KNOWN-OPEN phantom blocks?). DMA1 is given 32 words MORE than the decode makes (x32):
 * do words past the end arrive, when, and what are they. Printed T:mark = first T with DMA1 past mark words (out-24, out-8, out,
 * out+8, +16, +32), end = words at the last D, then the first extra words of a long run.
 *
 * WHY (mdec-padbs). hwtests/mdec-dma1x2 on the SCPH-7001, 7501-u2 and 7502: a mono decode of 4 DC-only blocks (4 words + 4 of FE00FE00 padding)
 * ends +750 late at DMA1 block size 8 with the CPU doing nothing on the bus at all (nops), +0 at block size 32; colour, 1 macroblock
 * (6 words + 2 padding), +1,375. mdec-dma1x's 8-block mono and 4-macroblock colour (no padding) end +-20 / +121. Padding behind the
 * last block, or the block count?
 *
 * WHAT IT DOES. DMA0 in (block size = the word count, one block), DMA1 out at bs 8 or 32; then D register-only passes and one read of
 * DMA1's MADR and the timer; D swept until every word is in. Printed per case the end bracket "a<b" (the last T with words to come <
 * the first T with all, cycles from the command). Cases: mono 8 bpp n blocks with p padding words (n4 p0 / p4 / p12, n8 p0 / p8, n2 p6),
 * colour 15 bpp 1 macroblock p2 / p10, 4 macroblocks p0 / p8.
 *
 * READ IT LIKE THIS. The padding is the decoder's to eat; if the late end follows p at bs 8 only, DMA1's small blocks and the decoder's
 * padding interact. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-padbs --raw`.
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

static int g_depth, g_mb, g_bs, g_w, g_extra;
static uint32_t g_outw;
static void prep(int pad) {
    const int blocks = g_depth >= 2 ? g_mb * 6 : g_mb;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; for (int i = 0; i < pad; i++) in[w++] = 0xFE00FE00u;
    g_w = w;
    g_outw = g_depth == 2 ? 192u * g_mb : g_depth == 3 ? 128u * g_mb : 16u * g_mb;
}
static uint32_t r_T, r_w;
static void __attribute__((noinline)) one(uint32_t d) {
    for (uint32_t i = 0; i < g_outw + 64; i++) out[i] = 0xA5A5A5A5u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | (uint32_t)g_w);
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    write32(DMA1_MADR, m0);
    write32(DMA1_BCR, (((g_outw + g_extra) / g_bs) << 16) | (uint32_t)g_bs);
    const uint16_t t0 = T2;
    write32(0x1F801820, (1u << 29) | ((uint32_t)g_depth << 27) | (uint32_t)g_w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    const uint32_t m = VR32(DMA1_MADR);
    const uint16_t t1 = T2;
    r_T = (uint16_t)(t1 - t0); r_w = ((m & 0xFFFFFF) - m0) >> 2;
    uint32_t g = 0; while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 3000) { }
    if ((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) {
        write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~0x01000000u);
        write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
    }
    mdec_ctrl(0);
}
/* the first T at which DMA1 has moved >= each mark (words), D swept in steps of 64 until 40 words short, then 8 (24 cycles), to 3,600 */
static void cell(const char *name, int depth, int mb, int pad, int bs, int extra) {
    g_depth = depth; g_mb = mb; g_bs = bs; g_extra = extra; prep(pad);
    printf("%s p%d bs%d x%d:", name, pad, bs, extra);
    const uint32_t mark[6] = { g_outw - 24, g_outw - 8, g_outw, g_outw + 8, g_outw + 16, g_outw + 32 };
    int mi = 0; uint32_t last = 0;
    for (uint32_t d = 1; d < 3600 && mi < 6; d += (last + 40 < g_outw ? 64 : 8)) {
        flushCache();
        one(d); resetMdec();
        one(d); resetMdec();
        last = r_w;
        while (mi < 6 && (mark[mi] > g_outw + (uint32_t)extra || r_w >= mark[mi])) {
            if (mark[mi] <= g_outw + (uint32_t)extra) printf(" %u:%u", (unsigned)r_T, (unsigned)mark[mi]);
            mi++;
        }
    }
    printf(" end%u;", (unsigned)last);
    /* the words past the decode output, from a run left long */
    one(3600); resetMdec();
    for (int i = 0; i < extra && i < 16; i += 4) printf(" %08x", (unsigned)out[g_outw + i]);
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-tailx\n");
    printf("A decode's DMA1 end by padding words behind the last block and DMA1's block size (one MADR read after a register-only\n");
    printf("delay): the last T with words to come < the first T with all, cycles from the command. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    cell("m8 n8", 1, 8, 0, 8, 0);
    cell("m8 n8", 1, 8, 0, 8, 32);
    cell("m8 n8", 1, 8, 8, 8, 32);
    cell("m8 n8", 1, 8, 0, 32, 32);
    cell("m8 n4", 1, 4, 4, 8, 32);
    cell("c15 1", 3, 1, 2, 8, 32);
    cell("c15 1", 3, 1, 2, 32, 32);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-tailx: Done.\n");
    for (;;) VSync(0);
}
