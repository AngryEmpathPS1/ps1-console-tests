/*
 * mdec/mdec-edge4 - does the ~30-54-cycle tail on DMA1's last word follow the COMMAND's end or the DMA's? (2026-12-11, the MDEC
 * session; the owner is AngryEmpath; an AI's "Three Open Mechanisms" section 3, candidate C's test). mdec-edge2 (three consoles alike):
 * the last output word reaches RAM +54 (DMA1 bs 8) / ~+30 (bs 32) after the core's, the first word on time, every CPU-read edge on
 * time but reader-limited. Here the same decodes run with DMA1's BCR short by S words, so DMA1 ends mid-command (the rest is left
 * in the FIFO and reset away): a tail that stays at a short DMA1 is DMA1's own end; one that goes away is the command's last output.
 * Rows: colour 15 bpp 4 macroblocks and mono 8 bpp 8 blocks (no padding, DMA0 a whole block), at bs 32 and 8, S = 0 / one bs /
 * a macroblock (colour) or 4 blocks (mono); edges r (the DMA's last word in RAM) and c (CHCR clear) only. The text below is
 * mdec-edge2's.
 *
 * mdec/mdec-edge2 - the end of an MDEC decode through DMA0 and DMA1, one edge per run (2026-12-11, the MDEC session; the owner is
 * AngryEmpath; an AI's "Three Open Mechanisms" section 3, experiment 1's DMA variant).
 *
 * WHY. hwtests/mdec-edge (three consoles alike): every CPU-fed edge agrees with the core within ~8 cycles - the first word out, the
 * last read, busy's clear - so the ~45 cycles mdec-time2's DMA1 end shows is not a command tail. Its DMA rows put it after the data:
 * colour 1 MB ends +40 on the console, its last RAM word ~10-20 later than the core's and CHCR ~100-130 after that (the core ~85-90).
 * But that poll read four registers a pass (~80 cycles) and stalls behind DMA blocks. Here each run polls ONE edge in a short loop.
 *
 * WHAT IT DOES. A decode (DC-only blocks, padded to a whole number of DMA0 blocks, as games send): mono 8 bpp 4 blocks, colour 15 bpp
 * 1 and 4 macroblocks, colour 24 bpp 1 macroblock; DMA1 in blocks of 8 or 32 words; control 60000000h, the command, DMA0's CHCR,
 * DMA1's CHCR. Then one poll: c = DMA1 CHCR bit 24 clear, r = the last output word in RAM no longer A5A5A5A5h (uncached), b = MDEC1
 * bit 29 clear, i = DICR bit 25 (ch1's flag) set, m = DMA1 MADR moved (the first word, the start for reference). Four skews (0/5/10/15
 * cached nops after the last CHCR store); each run twice, the second (warm) printed as `hit/last-miss` cycles from the command.
 *
 * READ IT LIKE THIS. Per row, per edge, four skews of hit/miss: the edge lies between miss and hit. Console minus emulator per edge
 * says which one carries the tail: r late = the data is late; r on time and c late = DMA1's own end; b = the MDEC's.
 * No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-edge2 --raw`.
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
/* one decode, polling one edge e: 'c' CHCR clear, 'r' last word in RAM, 'b' MDEC busy clear, 'i' DICR ch1 flag, 'm' MADR moved */
static int g_short;
static void __attribute__((noinline)) run(int depth, int mb, int bs, char e, int k) {
    const int blocks = depth >= 2 ? mb * 6 : mb;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; while (w & 7) in[w++] = 0xFE00FE00u;
    const uint32_t outw = (depth == 2 ? 192u * mb : depth == 3 ? 128u * mb : 16u * mb) - (uint32_t)g_short;
    for (uint32_t i = 0; i < outw; i++) out[i] = 0xA5A5A5A5u;
    write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00800000u) | (1u << 17) | (1u << 25));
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
    if (hit == 0 || g_short) stopAll();
    mdec_ctrl(0);
    write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00820000u) | (1u << 25));
}

static void row(const char *name, int depth, int mb, int bs, int sh) {
    static const char E[] = "rc";
    g_short = sh;
    printf("%s bs%d s%d", name, bs, sh);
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
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-edge4\n");
    printf("DMA1 short by s words: per edge (r the DMA's last word in RAM, c CHCR clear) four skews of hit/last-miss cycles from\n");
    printf("the command. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    for (int pass = 0; pass < 2; pass++) {
        const int bs = pass ? 8 : 32;
        row("c15 4", 3, 4, bs, 0);
        row("c15 4", 3, 4, bs, bs);
        row("c15 4", 3, 4, bs, 128);
        row("m8 n8", 1, 8, bs, 0);
        row("m8 n8", 1, 8, bs, bs);
        row("m8 n8", 1, 8, bs, 64);
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-edge4: Done.\n");
    for (;;) VSync(0);
}
