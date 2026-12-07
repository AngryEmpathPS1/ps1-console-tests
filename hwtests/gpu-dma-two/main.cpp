/*
 * gpu/gpu-dma-two - two one-block GPU DMAs started back to back: does the second start's MADR / BCR / CHCR, stored a few instructions behind
 * the first start's CHCR, retarget the first, wait for it, or get refused? (the GPU session, 2026-12-07; the SCPH-7001 scoreboard r3-408)
 *
 * WHY. The console fuzzer's 900013-16 on the SCPH-7001, shrunk (tools/modelscore.js shrink) to two DMA2 ops: a 4-word VRAM copy, then -
 * its GP1(04h), MADR, BCR and CHCR stores two instructions apart, the first 3 instructions behind the copy's CHCR store - a 3-word block
 * (a semi-transparent dot, E6h). The case runs twice (its code first not in the I-cache) and VRAM keeps both: the console has the dot
 * blended twice, this core once. Traced here (v0.377.408 + land_cutorder + land_linecut): in the cold pass the second MADR store lands
 * on the first start's own cycle, before its first block (DMA_SM1_GPU_LATENCY 4) - the first transfer reads the second's words; in the
 * warm pass the first block has gone, the transfer is held busy past it (DMA_SM1_GPU_END), and the second CHCR store is refused.
 *
 * WHAT IT DOES. Per row: a 128 x 8 strip at (0,256) cleared; GP1(04h) = 2; MADR / BCR for ONE block of four words at A - a red flat
 * triangle (0,0) (8,0) (0,8); then, with nothing between that the compiler can add:
 *   K 0-24   the store to CHCR2 (A), K nops, then GP1(04h) = 2, MADR2 = B, BCR2 = one block of 4, CHCR2 (the second start) back to back
 *   K 99     the fuzz case's own spacing: the same five stores with two nops between each of the last four (its lui / ori pairs)
 * B is a green triangle at x 32, and the four words behind it (B + 16) a blue one at x 64: drawn only if a transfer reads on past B.
 * m 0: the same instructions ran once on RAM words first, so their cache lines are in. m 1: FlushCache() between (the fuzzer's cold pass).
 *
 * READ IT LIKE THIS. R m K a b c busy: a / b / c the pixel at (2,2) / (34,2) / (66,2) - 001f red (A drawn), 03e0 green (B), 7c00 blue
 * (the words behind B); busy = CHCR2 still busy after the bounded wait.
 *   001f 03e0 0000   both ran as stored
 *   0000 03e0 7c00   the second MADR took over the first transfer before its block; the second start read on from where it ended
 *   001f 0000 0000   the second start was refused (the channel still busy with the first)
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-dma-two.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define DPCR 0x1F8010F0u
#define MADR2 0x1F8010A0u
#define BCR2  0x1F8010A4u
#define CHCR2 0x1F8010A8u
#define SW 128
#define SH 8

static uint32_t bufA[4] __attribute__((aligned(16)));
static uint32_t bufB[8] __attribute__((aligned(16)));
static uint16_t back[SW * SH];
static volatile uint32_t dummy[0x220] __attribute__((aligned(16)));   /* the warm-up pass's stores reach offset 814h */
/* the BIOS's A(44h) FlushCache: every I-cache line invalid on return */
static void __attribute__((noinline)) biosFlushCache() { __asm__ volatile("li $9, 0x44\nli $8, 0xA0\njalr $8\nnop\n" : : : "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "$31", "memory"); }
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }

#define N1 "nop\n"
#define N2 N1 N1
#define N4 N2 N2
#define N8 N4 N4
#define N16 N8 N8
/* %0 the I/O base (1F801000h, or a RAM block on the warm-up pass), %1 CHCR value, %2 GP1(04h) value, %3 MADR B, %4 BCR B */
#define SECOND "sw %2, 0x814(%0)\nsw %3, 0xa0(%0)\nsw %4, 0xa4(%0)\nsw %1, 0xa8(%0)\n"
#define FIRE(NOPS) __asm__ volatile(".set push\n.set noreorder\nsw %1, 0xa8(%0)\n" NOPS SECOND ".set pop\n" : : "r"(base), "r"(chcr), "r"(g1), "r"(mb), "r"(bb) : "memory")
#define FUZZ() __asm__ volatile(".set push\n.set noreorder\nsw %1, 0xa8(%0)\n" N2 "sw %2, 0x814(%0)\n" N1 "sw %3, 0xa0(%0)\n" N2 "sw %4, 0xa4(%0)\n" N2 "sw %1, 0xa8(%0)\n" ".set pop\n" : : "r"(base), "r"(chcr), "r"(g1), "r"(mb), "r"(bb) : "memory")
static void __attribute__((noinline)) fire(uint32_t base, int k) {
    const uint32_t chcr = 0x01000201u, g1 = 0x04000002u, mb = (uint32_t)bufB & 0xFFFFFCu, bb = (1u << 16) | 4u;
    switch (k) {
        case 0: FIRE(""); break;
        case 1: FIRE(N1); break;
        case 2: FIRE(N2); break;
        case 3: FIRE(N2 N1); break;
        case 4: FIRE(N4); break;
        case 5: FIRE(N4 N1); break;
        case 6: FIRE(N4 N2); break;
        case 7: FIRE(N4 N2 N1); break;
        case 8: FIRE(N8); break;
        case 10: FIRE(N8 N2); break;
        case 12: FIRE(N8 N4); break;
        case 14: FIRE(N8 N4 N2); break;
        case 16: FIRE(N16); break;
        case 20: FIRE(N16 N4); break;
        case 24: FIRE(N16 N8); break;
        default: FUZZ(); break;
    }
}

static void one(int m, int k) {
    const uint32_t at = (256u << 16) | 0u, size = ((uint32_t)SH << 16) | (uint32_t)SW;
    gpuIdle();
    write32(GP1, 0x01000000u);                                   /* a clean command buffer before each */
    write32(GP1, 0x04000000u);
    write32(GP0, 0x02000000u); write32(GP0, at); write32(GP0, size);
    gpuIdle();
    fire((uint32_t)&dummy[0], k);                                /* the same instructions on RAM words: their cache lines are in */
    if (m) biosFlushCache();                                     /* ... or out again: every line of the real pass is fetched */
    write32(GP1, 0x04000002u);
    write32(MADR2, (uint32_t)bufA & 0xFFFFFCu);
    write32(BCR2, (1u << 16) | 4u);
    waitT2(2000);
    fire(0x1F801000u, k);
    for (int i = 0; i < 200000 && (read32(CHCR2) & 0x01000000u); i++) {}   /* bounded: a transfer that never ends is a row, not a hang */
    const int busy = (read32(CHCR2) & 0x01000000u) ? 1 : 0;
    if (busy) write32(CHCR2, 0);
    waitT2(3000);
    gpuIdle();
    write32(GP1, 0x01000000u);
    write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0x01000000u);
    write32(GP0, 0xC0000000u); write32(GP0, at); write32(GP0, size);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    for (int j = 0; j < SW * SH / 2; j++) { const uint32_t v = read32(GP0); back[2 * j] = (uint16_t)v; back[2 * j + 1] = (uint16_t)(v >> 16); }
    printf("R %d %d %04x %04x %04x %d\n", m, k, (unsigned)back[2 * SW + 2], (unsigned)back[2 * SW + 34], (unsigned)back[2 * SW + 66], busy);
}

int main() {
    printf("\ngpu/gpu-dma-two\n");
    printf("R m K a b c busy: two one-block GPU DMAs, the second's GP1(04h) / MADR2 / BCR2 / CHCR2 stored K nops behind the first's CHCR2\n");
    printf("(K 99: the fuzz case's spacing); m 1 with the code fetched again (FlushCache). a / b / c the pixels at (2,2) / (34,2) / (66,2):\n");
    printf("001f the first block (red), 03e0 the second (green), 7c00 the four words behind the second (blue). No assertions.\n\n");
    bufA[0] = 0x200000F8u; bufA[1] = 0x00000000u; bufA[2] = 0x00000008u; bufA[3] = 0x00080000u;
    bufB[0] = 0x2000F800u; bufB[1] = 0x00000020u; bufB[2] = 0x00000028u; bufB[3] = 0x00080020u;
    bufB[4] = 0x20F80000u; bufB[5] = 0x00000040u; bufB[6] = 0x00000048u; bufB[7] = 0x00080040u;
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (263u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    static const int KS[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 20, 24, 99 };
    for (int p = 0; p < 2; p++) for (int m = 0; m < 2; m++) for (unsigned i = 0; i < sizeof(KS) / sizeof(KS[0]); i++) one(m, KS[i]);
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-dma-two: Done.\n");
    for (;;) VSync(0);
}
