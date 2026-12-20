/*
 * mdec/mdec-phgate - WHAT DECIDES A MONO DECODE'S bs 8 TAIL (+768 at 8 bpp on the consoles in padbs / first2 / dma1x B / edge4, none in
 * edge2 and dma1x A) - the same decode, the differences between those programs toggled one at a time (2026-12-20, the zero-reach session;
 * the owner is AngryEmpath).
 *
 * WHY. mdec-padbs's m8 n4 p4 bs 8 (4 sparse blocks + 4 FE00FE00h words, DMA1 at block size 8) ends at 3201 on the 7001 / 7501-u2 / 7502,
 * mdec-edge2's m8 n4 bs 8 - the same 8 input words, the same DMA setup - at ~2490, as at bs 32 (2433). This core puts both near 2490;
 * experiments/zr/_mkphantom2.js (phantom words raise DMA1's request past the decode's end) puts both at ~3180. edge2 differs from padbs
 * in: a DICR write (ch1 IRQ enable, flag reset, master off) around each decode; the end read by a tight poll (CHCR, or the last word in
 * RAM) from the command on, not a register-only delay and one MADR read; and its run order.
 *
 * WHAT IT DOES. 8 bpp, n 4 and 8 sparse blocks padded with FE00FE00h to a multiple of 8 words, DMA1 at bs 8 and 32. Per cell, with and
 * without edge2's DICR writes (Dy / Dn): r and c as edge2 (four skews, hit/last-miss cycles from the command), and d = padbs's method
 * (a register-only delay swept by 8, one DMA1 MADR read: "lo<hi", the last delay with words to come < the first with all).
 *
 * READ IT LIKE THIS. A cell whose bs 8 r / c / d sits ~768 over bs 32 has the tail; compare Dy with Dn, and r / c with d.
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate --raw`.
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
static int g_dicr = 1;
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


static void row(const char *name, int depth, int mb, int bs) {
    static const char E[] = "rc";
    const uint32_t outw = depth == 2 ? 192u * mb : depth == 3 ? 128u * mb : 16u * mb;
    for (int dy = 1; dy >= 0; dy--) {
        g_dicr = dy;
        printf("%s bs%d D%c", name, bs, dy ? 'y' : 'n');
        for (int ei = 0; ei < 2; ei++) {
            printf(" %c", E[ei]);
            for (int k = 0; k < 4; k++) {
                flushCache();
                run(depth, mb, bs, E[ei], k); resetMdec();
                run(depth, mb, bs, E[ei], k); resetMdec();
                printf(" %u/%u", (unsigned)hit, (unsigned)miss);
            }
            printf(";");
        }
        uint32_t lo = 0, hi = 0;
        for (uint32_t d = 1; d < 9000; d += 8) {
            flushCache();
            oneD(depth, mb, bs, d); resetMdec();
            const uint32_t wv = oneD(depth, mb, bs, d); resetMdec();
            if (wv < outw) lo = hit; else { hi = hit; break; }
        }
        printf(" d %u<%u\n", (unsigned)lo, (unsigned)hi);
    }
}

int main() {
    printf("\nmdec/mdec-phgate\n");
    printf("A mono decode's bs 8 tail by DICR writes (Dy / Dn) and end method (r / c polled, d delay + one MADR read). No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    for (int pass = 0; pass < 2; pass++) {
        const int bs = pass ? 32 : 8;
        row("m8 n4", 1, 4, bs);
        row("m8 n8", 1, 8, bs);
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-phgate: Done.\n");
    for (;;) VSync(0);
}
