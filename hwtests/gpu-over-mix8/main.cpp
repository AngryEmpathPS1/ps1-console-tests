/*
 * gpu/gpu-over-mix8 - WHICH EDGE OF A TRIANGLE IS READ AGAIN AT THE END OF ITS SET-UP (the GPU session, 2026-12-22).
 *
 * WHY. gpu-over-mix6 / -mix7 found two edges held from the intake and the third read again after the last channel. Their triangles had the leftmost
 * vertex stored first or third only, so "the third edge" could be the second-to-third vertex as stored, or the middle-to-bottom one by height: both
 * rules score the same on all of them, and differ on a triangle whose leftmost vertex is stored second.
 *
 * WHAT IT DOES. Three shapes, the leftmost vertex at the top (H 0), in the middle (H 1), at the bottom (H 2), each in all six storage orders (O),
 * flat (20h) and gouraud (30h), by the CPU. Sixteen words, k cycles, then the same words again with one vertex moved 6 in x (y 0) or in y.
 *
 * READ IT LIKE THIS. "20 H 0 O 2 v 1 y : 0-22 1a2b  24-78 77f0 ..." - the runs of k with one 16-bit sum of the 80 x 56 area at (200,100). The last is the polygon
 * as stored; each edge is one read of that field passing. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-over-mix8.exe --emu`.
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
#define AW 80
#define AH 56
static void waitIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
#define NMAX 640
#define SPR 0x1F800000u   /* the scratchpad: P at +0, R at +40h - loads that cost a cycle and touch no bus */
#define L(I) "lw $1, " #I "(%0)\nnop\nsw $1, 0x810(%1)\n"
/* R's twelve words in registers; F 0: the store that starts the block, F 1: P's sixteen words by the CPU; k nops; the twelve stores back to back */
#define FIRE(NAME, FEED) static void __attribute__((noinline)) NAME(uint32_t k) { __asm__ volatile( \
    ".set push\n.set noreorder\n.set noat\n" \
    "la $25, 1f\nsll $24, %3, 2\nsubu $25, $25, $24\n" \
    "lw $2, 0x40(%0)\nlw $3, 0x44(%0)\nlw $8, 0x48(%0)\nlw $9, 0x4c(%0)\nlw $10, 0x50(%0)\nlw $11, 0x54(%0)\n" \
    "lw $12, 0x58(%0)\nlw $13, 0x5c(%0)\nlw $14, 0x60(%0)\nlw $15, 0x64(%0)\nlw $24, 0x68(%0)\nlw $7, 0x6c(%0)\nnop\n" \
    FEED "lw $1, 0x80(%0)\nnop\n2: bnez $1, 2b\naddiu $1, $1, -1\n1:\n" \
    "sw $2, 0x810(%1)\nsw $3, 0x810(%1)\nsw $8, 0x810(%1)\nsw $9, 0x810(%1)\nsw $10, 0x810(%1)\nsw $11, 0x810(%1)\n" \
    "sw $12, 0x810(%1)\nsw $13, 0x810(%1)\nsw $14, 0x810(%1)\nsw $15, 0x810(%1)\nsw $24, 0x810(%1)\nsw $7, 0x810(%1)\n.set pop\n" \
    : : "r"(SPR), "r"(0x1F801000u), "r"(0x01000201u), "r"(k < NMAX ? k : NMAX) : "$1", "$2", "$3", "$7", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "memory"); }
FIRE(fireDma, "sw %2, 0xa8(%1)\nnop\nnop\nnop\nnop\n")
FIRE(fireCpu, L(0x00) L(0x04) L(0x08) L(0x0c) L(0x10) L(0x14) L(0x18) L(0x1c) L(0x20) L(0x24) L(0x28) L(0x2c) L(0x30) L(0x34) L(0x38) L(0x3c))
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }
static const uint32_t CLUTA = (20u << 6) | 0u;               /* (0,20): its word's top byte 05h, a NOP */
static const uint32_t PAGE = (8u) | (1u << 4) | (0u << 7);  /* 4-bit, X 512, Y 256: top byte 00h, a NOP */
static const int SX[3][3] = { { 4, 60, 36 }, { 4, 44, 60 }, { 4, 30, 60 } }, SY[3][3] = { { 4, 18, 46 }, { 24, 4, 46 }, { 46, 4, 22 } };   /* the leftmost first */
static const uint8_t ORD[6][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 }, { 2, 0, 1 }, { 1, 2, 0 }, { 2, 1, 0 } };   /* O 0, 1: stored first; 2, 3: second; 4, 5: third */
static int VX[4], VY[4];
static void shape(int h, int o) { for (int i = 0; i < 3; i++) { VX[i] = SX[h][ORD[o][i]]; VY[i] = SY[h][ORD[o][i]]; } }
static const int TU[4] = { 0, 60, 0, 60 }, TV[4] = { 0, 0, 60, 60 };
static const uint32_t COL[4] = { 0x2050A0u, 0xE08030u, 0x70D8F8u, 0x1820C0u };   /* every channel differs between any two vertices */

static const uint8_t CLS[2] = { 0x20, 0x30 };
static uint32_t P[16], R[16];
/* the polygon; kind[i]: 0 a colour, 1 a vertex, 2 a texture word */
static int build(uint32_t *w, uint8_t *kind, int c) {
    const int g = c & 0x10, t = c & 4, nv = (c & 8) ? 4 : 3; int k = 0;
    for (int i = 0; i < nv; i++) {
        if (i == 0) { kind[k] = 0; w[k++] = ((uint32_t)c << 24) | COL[0]; } else if (g) { kind[k] = 0; w[k++] = COL[i]; }
        kind[k] = 1; w[k++] = xy(X0 + VX[i], Y0 + VY[i]);
        if (t) { kind[k] = 2; w[k++] = (i == 0 ? (CLUTA << 16) : i == 1 ? (PAGE << 16) : 0u) | ((uint32_t)TV[i] << 8) | (uint32_t)TU[i]; }
    }
    return k;
}
static uint16_t one(int c, int fd, int s, int fld, uint32_t k) {
    uint8_t kind[16];
    for (int i = 0; i < 16; i++) { P[i] = 0; R[i] = 0; }
    build(P, kind, c); build(R, kind, c); R[0] &= 0xFFFFFFu;
    if (s >= 0) {
        if (kind[s] == 0) R[s] ^= 0xF8u << (8 * fld);
        else if (kind[s] == 1) R[s] += fld ? (6u << 16) : 6u;
        else R[s] += fld == 0 ? 8u : fld == 1 ? 0x800u : s == 2 ? (0x40u << 16) : (1u << 16);
    }
    for (int i = 0; i < 16; i++) { write32(SPR + 4 * i, P[i]); write32(SPR + 0x40 + 4 * i, R[i]); }
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(X0 & ~15, Y0)); write32(GP0, xy(AW + 16, AH));
    waitIdle();
    if (fd == 0) {
        write32(GP1, 0x04000002u);
        write32(MADR2, (uint32_t)P & 0xFFFFFCu); write32(BCR2, 0x00010010u);
        write32(SPR + 0x80, k / 2); fireDma(0);
    } else { write32(SPR + 0x80, k / 2); fireCpu(0); }
    for (int i = 0; i < 100000 && (read32(CHCR2) & 0x01000000u); i++) {}
    write32(GP1, 0x04000000u);
    waitIdle();
    write32(GP0, 0xC0000000u); write32(GP0, xy(X0, Y0)); write32(GP0, xy(AW, AH));
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint16_t sum = 0;
    for (int y = 0; y < AH; y++) for (int x = 0; x < AW; x += 2) {
        const uint32_t q = read32(GP0);
        for (int h = 0; h < 2; h++) { const uint16_t p = (uint16_t)(h ? q >> 16 : q); if (!p) continue; sum = (uint16_t)((sum << 1) | (sum >> 15)); sum = (uint16_t)(sum + p + (uint16_t)(y * 131 + x + h)); }
    }
    return sum;
}
#define NK 160
static uint16_t res[216][NK];

int main() {
    printf("\ngpu/gpu-over-mix8\n");
    printf("A triangle padded to 16 words, k cycles, then its words again with vertex v moved in x or y: k-k sum. No assertions.\n\n");
    EnterCriticalSection();
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP1, 0x03000001u);                                                          /* the display off */
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000200u | PAGE); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    waitIdle();
    /* a texture whose every texel tells its u and v: 4-bit indices (u + 3 v) & 15 at (512,256) and (576,256), CLUT rows 20 and 21 */
    for (int pg = 0; pg < 2; pg++) {
        write32(GP0, 0xA0000000u); write32(GP0, xy(512 + 64 * pg, 256)); write32(GP0, xy(20, 76));
        for (int y = 0; y < 76; y++) for (int x = 0; x < 80; x += 8) { uint32_t w = 0; for (int i = 0; i < 8; i++) w |= (uint32_t)((x + i + 3 * y + 5 * pg) & 15) << (4 * i); write32(GP0, w); }
        waitIdle();
    }
    for (int r = 0; r < 2; r++) {
        write32(GP0, 0xA0000000u); write32(GP0, xy(0, 20 + r)); write32(GP0, xy(16, 1));
        for (int i = 0; i < 16; i += 2) { const uint32_t a = (uint32_t)(0x0421 * (i + 8 + r) + 1), b = (uint32_t)(0x0421 * (i + 9 + r) + 1); write32(GP0, (a & 0x7FFFu) | ((b & 0x7FFFu) << 16)); }
        waitIdle();
    }
    int row = 0;
    for (int ci = 0; ci < 2; ci++) for (int h = 0; h < 3; h++) for (int o = 0; o < 6; o++) {
        shape(h, o);
        for (int v = 0; v < 3; v++) for (int f = 0; f < 2; f++, row++) {
            const int s = ci ? 2 * v + 1 : v + 1;
            one(CLS[ci], 1, s, f, 319); one(CLS[ci], 1, s, f, 319);                             /* the whole loop in the I-cache */
            for (int i = 0; i < NK; i++) res[row][i] = one(CLS[ci], 1, s, f, (uint32_t)(2 * i));
        }
    }
    waitIdle();
    write32(GP1, 0x03000000u);
    ExitCriticalSection();
    row = 0;
    for (int ci = 0; ci < 2; ci++) for (int h = 0; h < 3; h++) for (int o = 0; o < 6; o++) for (int v = 0; v < 3; v++) for (int f = 0; f < 2; f++, row++) {
        printf("%02x H %d O %d v %d %c :", CLS[ci], h, o, v, "xy"[f]);
        for (int i = 0; i < NK;) { int j = i; while (j + 1 < NK && res[row][j + 1] == res[row][i]) j++; printf(" %d-%d %x", 2 * i, 2 * j, (unsigned)res[row][i]); i = j + 1; }
        printf("\n");
    }
    printf("\ngpu/gpu-over-mix8: Done.\n");
    for (;;) VSync(0);
}
