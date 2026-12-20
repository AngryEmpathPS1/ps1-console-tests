/*
 * mdec/mdec-powerup - WHAT THE MDEC's INPUT RAM HOLDS AT POWER-ON, as the bs 8 tail sees it (2026-12-20, the zero-reach session; the
 * owner is AngryEmpath; main's ask).
 *
 * WHY. hwtests/mdec-phgate3 / phgate5 on the SCPH-7001 and 7502: behind a raw mono command the decoder reads the input RAM's stale
 * words to word 31, past FE00FE00h, and any other word there gives DMA1's bs 8 decode a +768 tail; a reset and the table loads keep
 * the words. So a program's first raw decode depends on what the RAM held before it - at power-on, unmeasured.
 *
 * WHAT IT DOES. RUN IT FIRST AFTER A POWER-ON (nothing that uses the MDEC before it). Tables loaded (they write none of the words).
 * D (2026-12-20, main's ask: the words, not only the tail): a CPU-fed raw 1-word command (one sparse block; it writes word 0 only), DMA1
 * off, the data port read whenever status bit 31 is clear until ~25,000 cycles pass with nothing (at most 600 words): the blocks that
 * come out beyond the one sent are the power-on words 1-31's whole phantom blocks - their count and every word (8 bpp, 16 a block),
 * since the input RAM cannot be read back raw. Then
 * for L = 1 .. 31 IN THAT ORDER a raw 8 bpp command of L sparse blocks (L words: it writes words 0 .. L-1 only, so words L .. 31 are
 * still the power-on ones), DMA0 one block, DMA1 bs 8, its end swept as mdec-padbs does (delay + one MADR read): "L n lo<hi".
 *
 * READ IT LIKE THIS. Without the tail the end grows ~512 a block; with it ~768 more. The tail for L <= h and not above says power-on
 * word h is the last one that is not FE00FE00h (none at all: every word FE00FE00h, or the decoder reads them as such). No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-powerup --raw`.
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
    printf("\nmdec/mdec-powerup\n");
    printf("Power-on input RAM: raw 8 bpp commands of L = 1..31 blocks in order, DMA1 bs 8 end lo<hi. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    {   /* D: the phantoms of a 1-word command */
        mdec_ctrl(0);
        write32(0x1F801820, (1u << 29) | (1u << 27) | 1u);
        write32(0x1F801820, (0xFE00u << 16) | (1u << 10) | 11u);
        uint32_t n = 0, idle = 0; uint16_t lt = *(volatile uint16_t *)0xBF801120;
        while (n < 600 && idle < 25000) {
            const uint16_t t = *(volatile uint16_t *)0xBF801120; const uint16_t dt = (uint16_t)(t - lt); lt = t;
            if (!(VR32(MDEC_STAT) & 0x80000000u)) { out[n++] = VR32(0x1F801820); idle = 0; } else idle += dt;
        }
        resetMdec();
        printf("D words %u blocks %u\n", (unsigned)n, (unsigned)(n / 16));
        for (uint32_t b = 0; b * 16 < n; b++) {
            printf("D b%u", (unsigned)b);
            for (uint32_t i = b * 16; i < b * 16 + 16 && i < n; i++) printf(" %08x", (unsigned)out[i]);
            printf("\n");
        }
    }
    for (int L = 1; L <= 31; L++) {
        uint32_t lo = 0, hi = 0;
        g_pad = 0; g_dicr = 0;
        for (uint32_t d = 1; d < 9000; d += 4) {
            flushCache();
            const uint32_t wv = oneD(1, L, 8, d); resetMdec();
            if (wv < 16u * L) lo = hit; else { hi = hit; break; }
        }
        g_pad = -1;
        printf("L %d %u<%u\n", L, (unsigned)lo, (unsigned)hi);
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-powerup: Done.\n");
    for (;;) VSync(0);
}
