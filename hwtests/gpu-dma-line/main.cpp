/*
 * gpu/gpu-dma-line - gpu-dma-arm's race with the store that starts the block at each word of its cache line: does the CPU's GP0 word
 * one or more instructions behind it, in the NEXT line, go ahead of the block when that line is cold? (the GPU session, 2026-12-07;
 * the SCPH-7001 scoreboard r3-408)
 *
 * WHY. The console fuzzer's 900012-89 on the SCPH-7001, shrunk (tools/modelscore.js shrink) to two ops: a 13-word SyncMode 1 GPU
 * block (GP1(04h) / MADR / BCR / CHCR stores, each two instructions apart), then `lui` and the store of a GP0(C0h) - the CHCR store
 * at word 2 of its line, the GP0 store at word 0 of the next. In the fuzz host's cold pass the console draws the block; this core lets
 * the C0h take the block's words as its parameters. Traced (v0.377.408 + land_cutorder + land_linecut + land_quadreset +
 * land_dmaagain): the next line's fill goes ahead of the held CHCR store (its bus 7 cycles after its issue), the CHCR lands at the
 * GP0 store's own cycle and the block is due 4 cycles later. gpu-dma-arm (the CHCR store wherever the compiler put it) reads, cold,
 * the block first at every K on the 5501, 7001 and 9001, and this core agrees; a write-buffer floor behind the held store (the
 * clock-map knob STFIFO) broke 45 of its numbers, all siding with this core. So what is left is the line: this test.
 *
 * WHAT IT DOES. Per row: a 128 x 8 strip at (0,256) cleared; GP1(04h) = 2; MADR / BCR for ONE block of four words - a dark red flat
 * triangle (0,0) (8,0) (0,8). Then, from a 16-byte boundary (a cache line):
 *   L w K   w nops, the store to CHCR2 (at word w), K nops, the store of a green quad's command word 2800F800h to GP0, and its four
 *           vertex stores two nops apart: (96,0) (104,0) (96,8) (104,8)                                       w 0-3, K 0-5
 *   F s     s nops, then the fuzz case's own instruction shapes: lui/ori/sw GP1(04h)=2, addu/sw MADR, lui/ori/sw BCR, lui/ori/sw
 *           CHCR, ONE ALU op (the case's lui; here an addu of the command word) and the quad's command word to GP0, its vertices
 *           as above (GP1 / MADR / BCR stored with the row's set-up values)                                       s 0-3
 * m 0: the same instructions ran once on RAM words first, so their cache lines are in. m 1: FlushCache() between (the fuzzer's cold
 * pass). The case's code is the same function each row; the switch picks the variant.
 *
 * READ IT LIKE THIS. R m t a b K A B W busy: t L or F; a w (or s), b K (0 for F); A the pixel at (2,2) - 0008 the triangle, 03e0 the
 * quad's colour; B at (98,2) - 03e0 the CPU's quad as stored; W at (34,2) - 03e0 only if a polygon took the triangle's command word as
 * a corner; busy = CHCR2 still busy after the bounded wait.
 *   A 0008  B 03e0  W 0000   each drew as stored (the block first)
 *   A 03e0  B 0000  W 03e0   the quad's command word went first and took the block's four words as its corners
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-dma-line.exe --emu`.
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

static uint32_t buf[4] __attribute__((aligned(16)));
static uint16_t back[SW * SH];
static volatile uint32_t dummy[0x220] __attribute__((aligned(16)));   /* the warm-up pass's stores reach offset 814h */
/* the BIOS's A(44h) FlushCache: every I-cache line invalid on return */
static void __attribute__((noinline)) biosFlushCache() { __asm__ volatile("li $9, 0x44\nli $8, 0xA0\njalr $8\nnop\n" : : : "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "$31", "memory"); }
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }

#define N0 ""
#define N1 "nop\n"
#define N2 N1 N1
#define N3 N2 N1
#define N4 N2 N2
#define N5 N4 N1
/* %0 the I/O base (1F801000h, or a RAM block on the warm-up pass), %1 CHCR value, %2 the quad's command word, %3-%6 its vertices */
#define TAIL N2 "sw %3, 0x810(%0)\n" N2 "sw %4, 0x810(%0)\n" N2 "sw %5, 0x810(%0)\n" N2 "sw %6, 0x810(%0)\n"
#define LINE(W, K) __asm__ volatile(".set push\n.set noreorder\n.balign 16\n" W "sw %1, 0xa8(%0)\n" K "sw %2, 0x810(%0)\n" TAIL ".set pop\n" \
    : : "r"(base), "r"(chcr), "r"(c0), "r"(v1), "r"(v2), "r"(v3), "r"(v4) : "memory")
/* the fuzz case's own sequence (r3-408's 900012-89 shrunk, ops 0 and 1): $at is its scratch register as in the fuzz host */
#define FUZZ(S) __asm__ volatile(".set push\n.set noreorder\n.set noat\n.balign 16\n" S \
    "lui $1, 0x400\nori $1, $1, 0x2\nsw $1, 0x814(%0)\naddu $1, %7, $0\nsw $1, 0xa0(%0)\nlui $1, 0x1\nori $1, $1, 0x4\nsw $1, 0xa4(%0)\n" \
    "lui $1, 0x100\nori $1, $1, 0x201\nsw $1, 0xa8(%0)\naddu $1, %2, $0\nsw $1, 0x810(%0)\n" TAIL ".set pop\n" \
    : : "r"(base), "r"(chcr), "r"(c0), "r"(v1), "r"(v2), "r"(v3), "r"(v4), "r"(madr) : "$1", "memory")
static void __attribute__((noinline)) fire(uint32_t base, int t, int a, int b) {
    const uint32_t chcr = 0x01000201u, c0 = 0x2800F800u, v1 = 0x00000060u, v2 = 0x00000068u, v3 = 0x00080060u, v4 = 0x00080068u;
    const uint32_t madr = (uint32_t)buf & 0xFFFFFCu;
    if (t) {
        switch (a) { case 0: FUZZ(N0); break; case 1: FUZZ(N1); break; case 2: FUZZ(N2); break; default: FUZZ(N3); break; }
        return;
    }
#define KS(W) switch (b) { case 0: LINE(W, N0); break; case 1: LINE(W, N1); break; case 2: LINE(W, N2); break; case 3: LINE(W, N3); break; case 4: LINE(W, N4); break; default: LINE(W, N5); break; }
    switch (a) { case 0: KS(N0); break; case 1: KS(N1); break; case 2: KS(N2); break; default: KS(N3); break; }
}

static void one(int m, int t, int a, int b) {
    const uint32_t at = (256u << 16) | 0u, size = ((uint32_t)SH << 16) | (uint32_t)SW;
    gpuIdle();
    write32(GP1, 0x01000000u);                                   /* a clean command buffer before each */
    write32(GP1, 0x04000000u);
    write32(GP0, 0x02000000u); write32(GP0, at); write32(GP0, size);
    gpuIdle();
    fire((uint32_t)&dummy[0], t, a, b);                          /* the same instructions on RAM words: their cache lines are in */
    if (m) biosFlushCache();                                     /* ... or out again: every line of the real pass is fetched */
    write32(GP1, 0x04000002u);
    write32(MADR2, (uint32_t)buf & 0xFFFFFCu);
    write32(BCR2, (1u << 16) | 4u);
    waitT2(2000);
    fire(0x1F801000u, t, a, b);
    for (int i = 0; i < 200000 && (read32(CHCR2) & 0x01000000u); i++) {}   /* bounded: a transfer that never ends is a row, not a hang */
    const int busy = (read32(CHCR2) & 0x01000000u) ? 1 : 0;
    if (busy) write32(CHCR2, 0);
    waitT2(3000);
    gpuIdle();
    write32(GP1, 0x01000000u);                                   /* whatever is left of a command half received */
    write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, at); write32(GP0, size);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    for (int j = 0; j < SW * SH / 2; j++) { const uint32_t v = read32(GP0); back[2 * j] = (uint16_t)v; back[2 * j + 1] = (uint16_t)(v >> 16); }
    printf("R %d %c %d %d %04x %04x %04x %d\n", m, t ? 'F' : 'L', a, b, (unsigned)back[2 * SW + 2], (unsigned)back[2 * SW + 98], (unsigned)back[2 * SW + 34], busy);
}

int main() {
    printf("\ngpu/gpu-dma-line\n");
    printf("R m t a b A B W busy: a one-block GPU DMA (a dark red triangle) started by its store to CHCR2 at word a of a cache line (t L),\n");
    printf("the CPU's green quad b nops behind; t F: the fuzz case 900012-89's own sequence, a nops into a line. m 1 with the code fetched\n");
    printf("again (FlushCache). A (2,2): 0008 the triangle; B (98,2): 03e0 the quad as stored; W (34,2): 03e0 only if the quad took the\n");
    printf("block's words as its corners. No assertions.\n\n");
    buf[0] = 0x20040040u; buf[1] = 0x00000000u; buf[2] = 0x00000008u; buf[3] = 0x00080000u;
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (263u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    for (int p = 0; p < 2; p++) for (int m = 0; m < 2; m++) {
        for (int a = 0; a < 4; a++) for (int b = 0; b < 6; b++) one(m, 0, a, b);
        for (int a = 0; a < 4; a++) one(m, 1, a, 0);
    }
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-dma-line: Done.\n");
    for (;;) VSync(0);
}
