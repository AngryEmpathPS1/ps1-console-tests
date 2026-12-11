/*
 * mdec/mdec-first2 - is DMA1 at block size 8 slow only after earlier decodes, or at one RAM address? (2026-12-11, the MDEC session; the
 * owner is AngryEmpath).
 *
 * WHY (this program): mdec-padbs ends every mono decode ~+730 late at block size 8 whatever the padding and block count, yet
 * mdec-dma1x's first row - the same m8 n8 decode - ended on time on all three consoles. The same decode first, again, into another
 * buffer, after a table reload, and last. The cells below are mdec-padbs's, its header kept for the method.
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
static uint32_t outA[600];
static uint32_t outB[1400];
static uint32_t *out = outA;

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }

static int g_depth, g_mb, g_bs, g_w;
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
    for (uint32_t i = 0; i < g_outw; i++) out[i] = 0xA5A5A5A5u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | (uint32_t)g_w);
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    write32(DMA1_MADR, m0);
    write32(DMA1_BCR, ((g_outw / g_bs) << 16) | (uint32_t)g_bs);
    const uint16_t t0 = T2;
    write32(0x1F801820, (1u << 29) | ((uint32_t)g_depth << 27) | (uint32_t)g_w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    const uint32_t m = VR32(DMA1_MADR);
    const uint16_t t1 = T2;
    r_T = (uint16_t)(t1 - t0); r_w = ((m & 0xFFFFFF) - m0) >> 2;
    uint32_t g = 0; while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 200000) { }
    if ((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) {
        write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~0x01000000u);
        write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
    }
    mdec_ctrl(0);
}
static void cell(const char *name, int depth, int mb, int pad) {
    g_depth = depth; g_mb = mb;
    printf("%s p%d", name, pad);
    for (int bs = 8; bs <= 32; bs *= 4) {
        g_bs = bs; prep(pad);
        uint32_t lo = 0, hi = 0;
        for (uint32_t d = 1; d < 9000; d += 8) {
            flushCache();
            one(d); resetMdec();
            one(d); resetMdec();
            if (r_w < g_outw) lo = r_T; else { hi = r_T; break; }
        }
        printf(" bs%d %u<%u", bs, (unsigned)lo, (unsigned)hi);
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-first2\n");
    printf("A decode's DMA1 end by padding words behind the last block and DMA1's block size (one MADR read after a register-only\n");
    printf("delay): the last T with words to come < the first T with all, cycles from the command. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    cell("first m8 n8", 1, 8, 0);
    cell("again m8 n8", 1, 8, 0);
    out = outB + 1024; cell("outB m8 n8", 1, 8, 0); out = outA;
    mdec_reset(); mdec_quantTable(quant, true); mdec_idctTable(idct); resetMdec();
    cell("reload m8 n8", 1, 8, 0);
    cell("m8 n4", 1, 4, 0);
    out = outB + 1024; cell("outB m8 n4", 1, 4, 0); out = outA;
    cell("c15 1", 3, 1, 2);
    cell("c15 4", 3, 4, 0);
    cell("last m8 n8", 1, 8, 0);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-first2: Done.\n");
    for (;;) VSync(0);
}
