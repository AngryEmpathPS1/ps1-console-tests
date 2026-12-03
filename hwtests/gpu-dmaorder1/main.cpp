/*
 * gpu/gpu-dmaorder1 - A SYNCMODE 1 GPU DMA BLOCK AND THE CPU'S OWN GP0 STORES RIGHT BEHIND IT: WHICH REACHES THE GPU FIRST (the GPU session,
 * 2026-12-03; the SCPH-7001 scoreboard round r1).
 *
 * WHY. Of the round's 46 gpu-mode cases whose VRAM hash parts the 7001 from this emulator (experiments/fuzz-all/scoreboard/r1/misses-GPU.md),
 * 43 start a DMA2 block of primitives (SyncMode 1, 2-16 words) and store more GP0 words from the CPU right after: what gets drawn depends on
 * the order the two reach the GPU's FIFO.
 *
 * WHAT IT DOES. DMA2 in SyncMode 1 (GP1(04h) = 2, one block) carries A; the CPU stores B, n single cycles after CHCR2's store (a jump into a
 * run of nops). A ends with a RED flat rectangle at (0,300) 24 x 4, B is a GREEN one at (8,300) 24 x 4; their overlap (x 8-23) shows which
 * was drawn last; x 4 (A alone) and x 28 (B alone) show whether either was lost or garbled. K 0: A is the red rectangle alone (3 words); K 1:
 * A is four BLUE rectangles at y 310 and then the red one (15 words); K 2: A is the red one, and B is stored with no nops but a GPUSTAT read
 * between its words. n 0 .. 40. Then the row is read back through GP0(C0h). Each line: K n : the pixels at x 4, 16, 28 (15-bit, hex). No
 * assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-dmaorder1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define DPCR     0x1F8010F0u
#define MADR2    0x1F8010A0u
#define BCR2     0x1F8010A4u
#define CHCR2    0x1F8010A8u
#define GP0      0x1F801810u
#define GP1      0x1F801814u

static void waitIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void waitDma() { for (int i = 0; i < 400000 && (read32(CHCR2) & 0x01000000u); i++) {} }
#define NMAX 192
static void sled(uint32_t n) {
    __asm__ volatile(
        ".set push\n.set noreorder\n"
        "la $t0, 1f\n"
        "sll $t1, %0, 2\n"
        "subu $t0, $t0, $t1\n"
        "jr $t0\n"
        "nop\n"
        ".rept 192\nnop\n.endr\n"
        "1:\n"
        ".set pop\n"
        :: "r"(n < NMAX ? n : NMAX - 1) : "t0", "t1");
}
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }
static uint32_t A[16] __attribute__((aligned(16)));
static uint16_t px[32];

static void clearRows() {
    waitIdle();
    write32(GP1, 0x04000000u);
    write32(GP0, 0x02000000u); write32(GP0, xy(0, 300)); write32(GP0, xy(64, 16));
    waitIdle();
}
static void readRow() {
    waitIdle();
    write32(GP1, 0x04000000u);
    write32(GP0, 0xC0000000u); write32(GP0, xy(0, 301)); write32(GP0, xy(32, 1));
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    for (int i = 0; i < 16; i++) { const uint32_t v = read32(GP0); px[2 * i] = (uint16_t)v; px[2 * i + 1] = (uint16_t)(v >> 16); }
}
static int one(int K, uint32_t n) {
    int w = 0;
    if (K == 1) for (int r = 0; r < 4; r++) { A[w++] = 0x60FF0000u; A[w++] = xy(40, 310 + 2 * r); A[w++] = xy(8, 1); }   /* blue rectangles */
    A[w++] = 0x600000FFu; A[w++] = xy(0, 300); A[w++] = xy(24, 4);                                                    /* the red one */
    clearRows();
    write32(GP1, 0x04000002u);
    write32(MADR2, (uint32_t)A & 0xFFFFFCu);
    write32(BCR2, (1u << 16) | (uint32_t)w);
    const uint32_t b0 = 0x6000FF00u, b1 = xy(8, 300), b2 = xy(24, 4);                                                 /* the green one */
    if (K == 2) {
        write32(CHCR2, 0x01000201u);
        write32(GP0, b0); (void)read32(GP1); write32(GP0, b1); (void)read32(GP1); write32(GP0, b2);
    } else {
        write32(CHCR2, 0x01000201u);
        sled(n);
        write32(GP0, b0); write32(GP0, b1); write32(GP0, b2);
    }
    waitDma();
    readRow();
    return w;
}

int main() {
    printf("\ngpu/gpu-dmaorder1\n");
    printf("A SyncMode 1 DMA2 block A (ending in a red rectangle) and the CPU's own GP0 stores of B (a green one) n cycles after CHCR2's\n");
    printf("store: the pixels at x 4 (A only), 16 (both), 28 (B only) of row 301. K 0: A 3 words; K 1: A 15 words; K 2: B's stores\n");
    printf("with a GPUSTAT read between them, no nops. No assertions.\n\n");
    EnterCriticalSection();
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    one(0, 0); one(0, 0);   /* the code warm */
    static uint16_t r[3][41][3];
    for (int K = 0; K < 3; K++) for (uint32_t n = 0; n <= 40; n++) {
        if (K == 2 && n > 0) break;
        one(K, n);
        r[K][n][0] = px[4]; r[K][n][1] = px[16]; r[K][n][2] = px[28];
    }
    waitIdle();
    write32(GP1, 0x04000000u);
    ExitCriticalSection();
    for (int K = 0; K < 3; K++) for (uint32_t n = 0; n <= 40; n++) {
        if (K == 2 && n > 0) break;
        printf("%d %2u : %04x %04x %04x\n", K, (unsigned)n, (unsigned)r[K][n][0], (unsigned)r[K][n][1], (unsigned)r[K][n][2]);
    }
    printf("\ngpu/gpu-dmaorder1: Done.\n");
    for (;;) VSync(0);
}
