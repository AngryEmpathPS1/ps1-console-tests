/*
 * gpu/gpu-dma-start - when does a one-block GPU DMA's block reach the GPU, against a CPU GP1 store behind its CHCR2 store, warm and cold?
 * (the GPU session, 2026-12-08; the SCPH-7001 scoreboard r3 on v0.377.415)
 *
 * WHY. experiments/gpureach/gp1cold on the SCPH-7001, 9001 and PSone (r3's 900014-42: a one-block DMA2 quad, a cfc2, GP1(01h)): the quad
 * is drawn once over the fuzz host's cold and warm passes, and which pass cuts it follows where the case's line fill falls after the
 * CHCR2 store - and warm, the GP1 store 6-7 cycles behind CHCR2 still goes first, where this core's block has started by then. dmaorder2
 * (a CPU-fed sprite behind the block) splits the same way in four rows of fourteen. The fuzz host cannot tell its two passes apart; here
 * each row is warm or cold on its own.
 *
 * WHAT IT DOES. Per row: a 128 x 8 strip at (0,256) cleared; GP1(04h) = 2; MADR / BCR for ONE block of five words - an opaque flat quad
 * 64 x 8 at (0,0), 512 pixels. Then, from a 16-byte boundary (a cache line):
 *   L w K   w nops, the store to CHCR2 (at word w), K nops, then GP1(01h) (lui $1 / sw)                       w 0-3, K 0-10
 *   F s     s nops, then 900014-42's own instruction words: lui/ori/sw GP1(04h)=2, addu/sw MADR, lui/ori/sw BCR, lui/ori/sw CHCR,
 *           its cfc2 (48423000h), lui/sw GP1(01h)                                                               s 0-3
 * m 0: the same instructions ran once on RAM words first, so their cache lines are in. m 1: FlushCache() between (the fuzzer's cold
 * pass). Then the strip read back.
 *
 * READ IT LIKE THIS. R m t a b n busy: t L or F; a w (or s), b K (0 for F); n the strip's pixels not the clear colour - 512 the quad
 * drawn whole (GP1(01h) reached the GPU before the block), fewer: the block went first and the reset cut its quad (0: before a pixel);
 * busy = CHCR2 still busy after the bounded wait. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-dma-start.exe --emu`.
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
#define CLEAR 0x0421u

static uint32_t buf[5] __attribute__((aligned(16)));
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
#define N6 N4 N2
#define N7 N4 N3
#define N8 N4 N4
#define N9 N8 N1
#define N10 N8 N2
/* %0 the I/O base (1F801000h, or a RAM block on the warm-up pass), %1 the CHCR value */
#define LINE(W, K) __asm__ volatile(".set push\n.set noreorder\n.set noat\n.balign 16\n" W "sw %1, 0xa8(%0)\n" K "lui $1, 0x100\nsw $1, 0x814(%0)\n" ".set pop\n" \
    : : "r"(base), "r"(chcr) : "$1", "memory")
/* 900014-42's own sequence (r3 on v0.377.415, shrunk): $at its scratch register as in the fuzz host, MADR from a register (%2) */
#define FUZZ(S) __asm__ volatile(".set push\n.set noreorder\n.set noat\n.balign 16\n" S \
    "lui $1, 0x400\nori $1, $1, 0x2\nsw $1, 0x814(%0)\naddu $1, %2, $0\nsw $1, 0xa0(%0)\nlui $1, 0x1\nori $1, $1, 0x5\nsw $1, 0xa4(%0)\n" \
    "lui $1, 0x100\nori $1, $1, 0x201\nsw $1, 0xa8(%0)\n.word 0x48423000\nlui $1, 0x100\nsw $1, 0x814(%0)\n" ".set pop\n" \
    : : "r"(base), "r"(chcr), "r"(madr) : "$1", "$2", "memory")
#define KS(W) switch (b) { case 0: LINE(W, N0); break; case 1: LINE(W, N1); break; case 2: LINE(W, N2); break; case 3: LINE(W, N3); break; \
    case 4: LINE(W, N4); break; case 5: LINE(W, N5); break; case 6: LINE(W, N6); break; case 7: LINE(W, N7); break; case 8: LINE(W, N8); break; \
    case 9: LINE(W, N9); break; default: LINE(W, N10); break; }
static void __attribute__((noinline)) fire(uint32_t base, int t, int a, int b) {
    const uint32_t chcr = 0x01000201u, madr = (uint32_t)buf & 0xFFFFFCu;
    if (t) { switch (a) { case 0: FUZZ(N0); break; case 1: FUZZ(N1); break; case 2: FUZZ(N2); break; default: FUZZ(N3); break; } return; }
    switch (a) { case 0: KS(N0); break; case 1: KS(N1); break; case 2: KS(N2); break; default: KS(N3); break; }
}

static void one(int m, int t, int a, int b) {
    const uint32_t at = (256u << 16) | 0u, size = ((uint32_t)SH << 16) | (uint32_t)SW;
    gpuIdle();
    write32(GP1, 0x01000000u);
    write32(GP1, 0x04000000u);
    write32(GP0, 0x02000000u | 0x080808u); write32(GP0, at); write32(GP0, size);   /* CLEAR: (8,8,8) is 0421h */
    gpuIdle();
    fire((uint32_t)&dummy[0], t, a, b);                          /* the same instructions on RAM words: their cache lines are in */
    if (m) biosFlushCache();                                     /* ... or out again: every line of the real pass is fetched */
    write32(GP1, 0x04000002u);
    write32(MADR2, (uint32_t)buf & 0xFFFFFCu);
    write32(BCR2, (1u << 16) | 5u);
    waitT2(2000);
    fire(0x1F801000u, t, a, b);
    for (int i = 0; i < 200000 && (read32(CHCR2) & 0x01000000u); i++) {}   /* bounded: a transfer that never ends is a row, not a hang */
    const int busy = (read32(CHCR2) & 0x01000000u) ? 1 : 0;
    if (busy) write32(CHCR2, 0);
    waitT2(3000);
    gpuIdle();
    write32(GP1, 0x01000000u);
    write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, at); write32(GP0, size);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    unsigned n = 0;
    for (int j = 0; j < SW * SH / 2; j++) { const uint32_t v = read32(GP0); if ((v & 0xFFFF) != CLEAR) n++; if ((v >> 16) != CLEAR) n++; }
    printf("R %d %c %d %d %u %d\n", m, t ? 'F' : 'L', a, b, n, busy);
}

int main() {
    printf("\ngpu/gpu-dma-start\n");
    printf("R m t a b n busy: a one-block GPU DMA (a 64 x 8 flat quad, 512 pixels) started by its store to CHCR2 at word a of a cache line\n");
    printf("(t L), GP1(01h) b nops behind; t F: the fuzz case 900014-42's own sequence, a nops into a line. m 1 with the code fetched again\n");
    printf("(FlushCache). n the quad's pixels drawn: 512 GP1(01h) first, fewer the block first and cut. No assertions.\n\n");
    buf[0] = 0x2800F800u; buf[1] = 0x00000000u; buf[2] = 0x00000040u; buf[3] = 0x00080000u; buf[4] = 0x00080040u;
    EnterCriticalSection();
    __asm__ volatile("mfc0 $8, $12\nlui $9, 0x4000\nor $8, $8, $9\nmtc0 $8, $12\nnop\n" : : : "$8", "$9");   /* SR.CU2: the F rows' cfc2 */
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP1, 0x03000001u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (263u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    for (int p = 0; p < 2; p++) for (int m = 0; m < 2; m++) {
        for (int a = 0; a < 4; a++) for (int b = 0; b <= 10; b++) one(m, 0, a, b);
        for (int a = 0; a < 4; a++) one(m, 1, a, 0);
    }
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-dma-start: Done.\n");
    for (;;) VSync(0);
}
