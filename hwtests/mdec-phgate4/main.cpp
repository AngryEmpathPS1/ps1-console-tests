/*
 * mdec/mdec-phgate4 - DOES THE RAM BEHIND DMA0's BLOCK DECIDE THE bs 8 TAIL? (2026-12-20, the zero-reach session; the owner is AngryEmpath)
 *
 * WHY. hwtests/mdec-phgate3 on the SCPH-7001 and 7502: a raw n4 decode's tail follows the prep decodes - but every prep that removed
 * it also left FE00FE00h in the program's own input array right behind the measured command's 4 words, and every n8 row (none with
 * the tail) ran after a prep that filled that array with FE00 to word 31; mdec-first2 (tail at n8) has zeros there, never written.
 * So the tail may come from RAM DMA0 was never asked for (a read past BCR), not from the MDEC's own past.
 *
 * WHAT IT DOES. 8 bpp, DMA1 bs 8, one block in DMA0 of exactly the command's words. Per cell: a fresh table load, NO prep decode,
 * the input array's words behind the command set (by CPU stores; the MDEC never sees them), then one decode read at a fixed delay
 * (T:words), three times. Behind n4 p0 (array words 4-7 / 8-31) and n8 p0 (8-15 / 16-31): FE00FE00h, zero, or the sparse block word.
 *
 * READ IT LIKE THIS. n4: 64 words at D1 = no tail. n8: 128 at D2 = no tail. If the rows differ, what DMA0 was not asked for decides.
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate4 --raw`.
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
#define LIMIT     60000u
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))

static uint32_t in[64];
static uint32_t out[800];

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void stopAll() {
    write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~0x01000000u);
    write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
}
static inline void skew(int k) {
    switch (k) {
        case 0: break;
        case 1: __asm__ volatile(".set noreorder\n.rept 5\nnop\n.endr\n.set reorder" ::: "memory"); break;
        case 2: __asm__ volatile(".set noreorder\n.rept 10\nnop\n.endr\n.set reorder" ::: "memory"); break;
        default: __asm__ volatile(".set noreorder\n.rept 15\nnop\n.endr\n.set reorder" ::: "memory"); break;
    }
}

static uint32_t hit, miss;
static int g_dicr = 1, g_pad = -1;
/* one decode, polling one edge e: 'c' CHCR clear, 'r' last word in RAM, 'b' MDEC busy clear, 'i' DICR ch1 flag, 'm' MADR moved */
static void __attribute__((noinline)) run(int depth, int mb, int bs, char e, int k) {
    const int blocks = depth >= 2 ? mb * 6 : mb;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; while (w & 7) in[w++] = 0xFE00FE00u;
    const uint32_t outw = depth == 2 ? 192u * mb : depth == 3 ? 128u * mb : 16u * mb;
    for (uint32_t i = 0; i < outw; i++) out[i] = 0xA5A5A5A5u;
    if (g_dicr) write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00800000u) | (1u << 17) | (1u << 25));
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | (uint32_t)w);
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    write32(DMA1_MADR, m0);
    write32(DMA1_BCR, ((outw / bs) << 16) | (uint32_t)bs);
    volatile uint32_t *lastw = (volatile uint32_t *)(((uint32_t)&out[outw - 1] & 0x1FFFFFFF) | 0xA0000000);
    uint32_t c = 0; uint16_t lt = *(volatile uint16_t *)0xBF801120;
    write32(0x1F801820, (1u << 29) | ((uint32_t)depth << 27) | (uint32_t)w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    skew(k);
    uint32_t prev = 0;
    for (;;) {
        const uint16_t t = *(volatile uint16_t *)0xBF801120; c += (uint16_t)(t - lt); lt = t;
        bool done;
        switch (e) {
            case 'c': done = !(VR32(DMA1_CHCR) & 0x01000000u); break;
            case 'r': done = *lastw != 0xA5A5A5A5u; break;
            case 'b': done = !(VR32(MDEC_STAT) & 0x20000000u); break;
            case 'i': done = (VR32(DICR) & (1u << 25)) != 0; break;
            default:  done = VR32(DMA1_MADR) != m0; break;
        }
        if (done) { hit = c; miss = prev; break; }
        prev = c;
        if (c > LIMIT) { hit = 0; miss = prev; break; }
    }
    // let everything end before the next run
    { uint32_t g = 0; while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 200000) { } }
    if (hit == 0) stopAll();
    mdec_ctrl(0);
    if (g_dicr) write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00820000u) | (1u << 25));
}
/* padbs's method: a register-only delay d, then one DMA1 MADR read; returns the words moved */
static uint32_t __attribute__((noinline)) oneD(int depth, int mb, int bs, uint32_t d) {
    const int blocks = depth >= 2 ? mb * 6 : mb;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; if (g_pad >= 0) { for (int i = 0; i < g_pad; i++) in[w++] = 0xFE00FE00u; } else while (w & 7) in[w++] = 0xFE00FE00u;
    const uint32_t outw = depth == 2 ? 192u * mb : depth == 3 ? 128u * mb : 16u * mb;
    for (uint32_t i = 0; i < outw; i++) out[i] = 0xA5A5A5A5u;
    if (g_dicr) write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00800000u) | (1u << 17) | (1u << 25));
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | (uint32_t)w);
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    write32(DMA1_MADR, m0);
    write32(DMA1_BCR, ((outw / bs) << 16) | (uint32_t)bs);
    const uint16_t t0 = *(volatile uint16_t *)0xBF801120;
    write32(0x1F801820, (1u << 29) | ((uint32_t)depth << 27) | (uint32_t)w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    const uint32_t m = VR32(DMA1_MADR);
    const uint16_t t1 = *(volatile uint16_t *)0xBF801120;
    hit = (uint16_t)(t1 - t0);
    { uint32_t g = 0; while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 200000) { } }
    if ((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) stopAll();
    mdec_ctrl(0);
    if (g_dicr) write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00820000u) | (1u << 25));
    return ((m & 0xFFFFFF) - m0) >> 2;
}


/* the library's mdec_reset / quantTable / idctTable, without their log lines (the same words, the same order) */
static void feed(uint32_t v) { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 30)) && ++g < 20000) { } write32(0x1F801820, v); }
static void tables() {
    resetMdec();
    feed((2u << 29) | 1u);
    for (int i = 0; i < 32; i++) feed(quant[i * 4] | (quant[i * 4 + 1] << 8) | (quant[i * 4 + 2] << 16) | ((uint32_t)quant[i * 4 + 3] << 24));
    { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 29)) && ++g < 20000) { } }
    feed(3u << 29);
    for (int i = 0; i < 32; i++) feed((uint16_t)idct[i * 2] | ((uint32_t)(uint16_t)idct[i * 2 + 1] << 16));
    { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 29)) && ++g < 20000) { } }
    resetMdec();
}
static void prep(int k) {
    g_dicr = 0;
    switch (k) {
        case 0: break;
        case 1: g_pad = 0; oneD(1, 1, 8, 9000); resetMdec(); break;
        case 2: g_pad = 0; oneD(1, 2, 8, 9000); resetMdec(); break;
        case 3: g_pad = 0; oneD(1, 4, 8, 9000); resetMdec(); break;
        case 4: g_pad = 4; oneD(1, 4, 8, 9000); resetMdec(); break;
        case 5: g_pad = 28; oneD(1, 4, 8, 9000); resetMdec(); break;
        case 6: g_pad = 0; oneD(1, 8, 8, 9000); resetMdec(); break;
        case 7: g_pad = 0; oneD(1, 4, 8, 9000); resetMdec(); oneD(1, 4, 8, 9000); resetMdec(); break;
        default: {   /* a raw 32-word command of FE00FE00h: CPU-fed, then reset */
            mdec_ctrl(0);
            write32(0x1F801820, (1u << 29) | (1u << 27) | 32u);
            for (int i = 0; i < 32; i++) { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 30)) && ++g < 20000) { } write32(0x1F801820, 0xFE00FE00u); }
            uint32_t g = 0; while (++g < 4000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) VR32(0x1F801820); }
            resetMdec(); break;
        }
    }
    g_pad = -1;
}
static const char *PN[] = { "-", "n1p0", "n2p0", "n4p0", "n4p4", "n4p28", "n8p0", "n4p0x2", "fe32" };
static uint32_t dFor(int mb, uint32_t target) {
    g_pad = 0; uint32_t d = 1;
    for (; d < 9000; d += 8) { flushCache(); oneD(1, mb, 8, d); resetMdec(); if (hit >= target) break; }
    g_pad = -1; return d;
}

int main() {
    printf("\nmdec/mdec-phgate4\n");
    printf("The input array behind DMA0's block (first, rest: F FE00, 0 zero, S a block), one bs 8 decode at a fixed delay: T:words. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    const uint32_t d1 = dFor(4, 2620), d2 = dFor(8, 4700);
    printf("d1 %u d2 %u\n", (unsigned)d1, (unsigned)d2);
    static const uint32_t V[3] = { 0xFE00FE00u, 0u, (0xFE00u << 16) | (1u << 10) | 11u };
    static const char *VN[3] = { "F", "0", "S" };
    for (int mb = 4; mb <= 8; mb += 4) {
        for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) {
            printf("B %s%s n%d", VN[a], VN[b], mb);
            for (int r = 0; r < 3; r++) {
                tables();
                for (int i = mb; i < 64; i++) in[i] = (i < 2 * mb) ? V[a] : V[b];
                flushCache(); g_pad = 0; g_dicr = 0;
                const uint32_t wv = oneD(1, mb, 8, mb == 4 ? d1 : d2); resetMdec(); g_pad = -1;
                printf(" %u:%u", (unsigned)hit, (unsigned)wv);
            }
            printf("\n");
        }
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-phgate4: Done.\n");
    for (;;) VSync(0);
}
