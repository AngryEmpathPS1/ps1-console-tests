/*
 * gpu/gpu-over-mix1 - A POLYGON OR LINE THE DMA FED, OVERWRITTEN BY THE CPU'S WORDS BEHIND THE BLOCK (the GPU session, 2026-12-22; the SCPH-7001
 * fuzz scoreboard r3 / r4-522).
 *
 * WHY. The GP0 ring holds 16 words; a word past them lands on the oldest slot, and a primitive still in set-up reads it there. That is measured
 * for words of the SAME DMA block (gpu-over2 .. over5) and for CPU words behind a CPU-fed polygon (gpu-over-cls1 / -cls2). Nothing covers a block
 * that ends and the CPU's words that follow it: fuzz 900010-109, shrunk, is a 15-word block (a flat quad in it) and five CPU words, and the
 * 7001's picture is exact (0 of 4,096 words) with the quad's second triangle reading vertex 1 from the CPU's word. Nor do they cover a CPU-fed
 * line (900011-0) or what a gouraud-textured triangle's gradients read of vertex 0 (900011-90, 900017-84).
 *
 * WHAT IT DOES. P = the primitive (20h 24h 28h 2Ch 30h 34h 38h 3Ch 40h 50h) padded with GP0 NOPs to 16 words, so the ring is full. F 0: P goes as
 * one 16-word SyncMode 1 block; F 1: the CPU stores it. Then k single cycles, then the CPU stores R, the same primitive changed, onto P's slots,
 * twelve stores back to back from registers (each R word is a NOP when it runs; short primitives end in zeros, as P's pad): V 0 every vertex 40 right and 24 down, V 1 every colour, V 2 vertex 0's word alone, 24 down.
 * A 128 x 64 area at (200,100) is cleared before and read back after; k 0 .. 78 by 2 for the flat classes and lines, 0 .. 312 by 8 for the others.
 *
 * READ IT LIKE THIS. A row: "20 F 0 V 0 : 0-6 1a2b/120/0  8-78 77f0/120/0" - for that run of k, a 16-bit sum over the area / pixels drawn in
 * the original's box / pixels drawn outside it. The last run of a row is the primitive as stored; where the first ends is when it stopped reading.
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-over-mix1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define DPCR 0x1F8010F0u
#define MADR2 0x1F8010A0u
#define BCR2 0x1F8010A4u
#define CHCR2 0x1F8010A8u
#define X0 200
#define Y0 100
#define AW 128
#define AH 64
static void waitIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
#define NMAX 320
#define SPR 0x1F800000u   /* the scratchpad: P at +0, R at +40h - loads that cost a cycle and touch no bus */
#define L(I) "lw $1, " #I "(%0)\nnop\nsw $1, 0x810(%1)\n"
/* R's twelve words in registers; F 0: the store that starts the block, F 1: P's sixteen words by the CPU; k nops; the twelve stores back to back */
#define FIRE(NAME, FEED) static void __attribute__((noinline)) NAME(uint32_t k) { __asm__ volatile( \
    ".set push\n.set noreorder\n.set noat\n" \
    "la $25, 1f\nsll $24, %3, 2\nsubu $25, $25, $24\n" \
    "lw $2, 0x40(%0)\nlw $3, 0x44(%0)\nlw $8, 0x48(%0)\nlw $9, 0x4c(%0)\nlw $10, 0x50(%0)\nlw $11, 0x54(%0)\n" \
    "lw $12, 0x58(%0)\nlw $13, 0x5c(%0)\nlw $14, 0x60(%0)\nlw $15, 0x64(%0)\nlw $24, 0x68(%0)\nlw $7, 0x6c(%0)\nnop\n" \
    FEED "jr $25\nnop\n.rept 320\nnop\n.endr\n1:\n" \
    "sw $2, 0x810(%1)\nsw $3, 0x810(%1)\nsw $8, 0x810(%1)\nsw $9, 0x810(%1)\nsw $10, 0x810(%1)\nsw $11, 0x810(%1)\n" \
    "sw $12, 0x810(%1)\nsw $13, 0x810(%1)\nsw $14, 0x810(%1)\nsw $15, 0x810(%1)\nsw $24, 0x810(%1)\nsw $7, 0x810(%1)\n.set pop\n" \
    : : "r"(SPR), "r"(0x1F801000u), "r"(0x01000201u), "r"(k < NMAX ? k : NMAX) : "$1", "$2", "$3", "$7", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "memory"); }
FIRE(fireDma, "sw %2, 0xa8(%1)\nnop\nnop\nnop\nnop\n")
FIRE(fireCpu, L(0x00) L(0x04) L(0x08) L(0x0c) L(0x10) L(0x14) L(0x18) L(0x1c) L(0x20) L(0x24) L(0x28) L(0x2c) L(0x30) L(0x34) L(0x38) L(0x3c))
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }
static const uint32_t CLUTA = (20u << 6) | 0u;               /* (0,20): its word's top byte 05h, a NOP */
static const uint32_t PAGE = (8u) | (1u << 4) | (0u << 7);  /* 4-bit, X 512, Y 256: top byte 00h, a NOP */
static const uint8_t CLS[10] = { 0x20, 0x24, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C, 0x40, 0x50 };
static const int VX[4] = { 4, 60, 12, 52 }, VY[4] = { 4, 8, 36, 32 };
static const int TU[4] = { 0, 60, 0, 60 }, TV[4] = { 0, 0, 60, 60 };
static const uint32_t COL[4] = { 0x0000F8u, 0x00F800u, 0xF80000u, 0x808080u };
static const uint32_t COL2[4] = { 0x00F8F8u, 0x4000F8u, 0x00F840u, 0x2020F8u };

/* v -1: as stored; 0 every vertex moved, 1 every colour, 2 vertex 0's word alone (the other words as they were) */
static int build(uint32_t *w, int c, int v) {
    const int line = c >= 0x40, g = c & 0x10, t = !line && (c & 4), n = line ? 2 : (c & 8) ? 4 : 3;
    int k = 0;
    for (int i = 0; i < n; i++) {
        const uint32_t col = v == 1 ? COL2[i] : COL[i];
        if (i == 0) w[k++] = (v < 0 ? ((uint32_t)c << 24) : 0u) | col; else if (g) w[k++] = col;
        w[k++] = xy(X0 + VX[i] + (v == 0 ? 40 : 0), Y0 + VY[i] + (v == 0 || (v == 2 && i == 0) ? 24 : 0));
        if (t) w[k++] = (i == 0 ? (CLUTA << 16) : i == 1 ? (PAGE << 16) : 0u) | ((uint32_t)TV[i] << 8) | (uint32_t)TU[i];
    }
    return k;
}
static uint32_t P[16] __attribute__((aligned(16)));
static uint32_t R[16];
struct Res { uint16_t sum, in, out; };
static Res one(int c, int f, int v, uint32_t k) {
    for (int i = 0; i < 16; i++) P[i] = 0;
    for (int i = 0; i < 16; i++) R[i] = 0;
    build(P, c, -1); build(R, c, v);
    for (int i = 0; i < 16; i++) { write32(SPR + 4 * i, P[i]); write32(SPR + 0x40 + 4 * i, R[i]); }
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(X0 & ~15, Y0)); write32(GP0, xy(AW + 16, AH));
    waitIdle();
    if (f == 0) {
        write32(GP1, 0x04000002u);
        write32(MADR2, (uint32_t)P & 0xFFFFFCu); write32(BCR2, 0x00010010u);
        fireDma(k);
    } else fireCpu(k);
    for (int i = 0; i < 100000 && (read32(CHCR2) & 0x01000000u); i++) {}
    write32(GP1, 0x04000000u);
    waitIdle();
    write32(GP0, 0xC0000000u); write32(GP0, xy(X0, Y0)); write32(GP0, xy(AW, AH));
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    Res r = { 0, 0, 0 };
    for (int y = 0; y < AH; y++) for (int x = 0; x < AW; x += 2) {
        const uint32_t q = read32(GP0);
        for (int h = 0; h < 2; h++) {
            const uint16_t p = (uint16_t)(h ? q >> 16 : q);
            if (!p) continue;
            r.sum = (uint16_t)((r.sum << 1) | (r.sum >> 15)); r.sum = (uint16_t)(r.sum + p + (uint16_t)(y * 131 + x + h));
            if (x + h >= 4 && x + h <= 60 && y >= 4 && y <= 36) r.in++; else r.out++;
        }
    }
    return r;
}
static Res res[10][2][3][40];

int main() {
    printf("\ngpu/gpu-over-mix1\n");
    printf("A primitive padded to 16 words, by one DMA block (F 0) or the CPU (F 1), then k cycles, then CPU words onto its slots:\n");
    printf("V 0 its vertices moved, V 1 its colours, V 2 vertex 0's y alone. k-k sum/drawn in its box/drawn outside. No assertions.\n\n");
    EnterCriticalSection();
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP1, 0x03000001u);                                                          /* the display off */
    write32(GP0, 0xE1000200u | PAGE); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    waitIdle();
    write32(GP0, 0x02204088u); write32(GP0, xy(512, 256)); write32(GP0, xy(16, 64)); waitIdle();   /* 1111h: every texel index 1 */
    write32(GP0, 0xA0000000u); write32(GP0, xy(0, 20)); write32(GP0, xy(16, 1));
    write32(GP0, 0x7FFF0000u); for (int i = 0; i < 7; i++) write32(GP0, 0x7FFF7FFFu);
    waitIdle();
    for (int ci = 0; ci < 10; ci++) for (int f = 0; f < 2; f++) for (int v = 0; v < 3; v++) one(CLS[ci], f, v, 0);   /* the code warm */
    for (int ci = 0; ci < 10; ci++) { const int st = (ci < 3 || ci >= 8) ? 2 : 8;
        for (int f = 0; f < 2; f++) for (int v = 0; v < 3; v++) for (int i = 0; i < 40; i++) { one(CLS[ci], f, v, (uint32_t)(i * st)); res[ci][f][v][i] = one(CLS[ci], f, v, (uint32_t)(i * st)); } }   /* the second run: its code is cached */
    waitIdle();
    write32(GP1, 0x03000000u);
    ExitCriticalSection();
    for (int ci = 0; ci < 10; ci++) { const int st = (ci < 3 || ci >= 8) ? 2 : 8;
        for (int f = 0; f < 2; f++) for (int v = 0; v < 3; v++) {
            printf("%02x F %d V %d :", CLS[ci], f, v);
            for (int i = 0; i < 40;) {
                const Res a = res[ci][f][v][i]; int j = i;
                while (j + 1 < 40 && res[ci][f][v][j + 1].sum == a.sum && res[ci][f][v][j + 1].in == a.in && res[ci][f][v][j + 1].out == a.out) j++;
                printf(" %d-%d %x/%d/%d", i * st, j * st, (unsigned)a.sum, (int)a.in, (int)a.out);
                i = j + 1;
            }
            printf("\n");
        } }
    printf("\ngpu/gpu-over-mix1: Done.\n");
    for (;;) VSync(0);
}
