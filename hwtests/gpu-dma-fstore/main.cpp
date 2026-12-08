/*
 * gpu/gpu-dma-fstore - 900014-42's cold cut, taken apart: which of the case's own instructions before its CHCR2 store decides whether a
 * one-block GPU DMA reaches the GPU before the GP1(01h) store behind it? (the cold-io session, 2026-12-08)
 *
 * WHY. hwtests/gpu-dma-start on five consoles (byte for byte alike): its F 0 row cold (900014-42's own words: GP1(04h), MADR2, BCR2 and
 * CHCR2 stores, a cfc2, GP1(01h)) is cut - the block first - while L 2 K 1 cold, the SAME positions in the line (CHCR2 at word 2, one
 * instruction, the next line's fill, lui, the GP1 store at word 1) is drawn - GP1(01h) first. So the fill's place alone does not decide
 * it (gp1cold's reading); what F 0 adds is its three earlier I/O stores in the same cold stream and the cfc2 in place of a nop. This
 * core (v0.377.416 + experiments/land_coldst.js) draws F 0 - its one gpu-dma-start miss in the cold pass (STATUS "v0.377.417").
 *
 * WHAT IT DOES. Per row as gpu-dma-start: a 128 x 8 strip at (0,256) cleared; GP1(04h) = 2, MADR2 / BCR2 for ONE block of five words (an
 * opaque flat quad 64 x 8 at (0,0), 512 pixels) written from C first. Then from a cache line's start, s nops and 900014-42's sequence
 * with each of four instructions kept or made a nop by the mask v (every other word in its place):
 *   v bit 0: sw GP1(04h)=2     bit 1: sw MADR2     bit 2: sw BCR2     bit 3: the cfc2 (48423000h)
 * so v 15 is gpu-dma-start's F s, v 0 is lui/ori/addu/lui/ori/lui/ori + CHCR2, a nop, lui, GP1(01h). m 0: the same words ran once on RAM
 * first (their lines in); m 1: FlushCache() between (every line fetched). Then the strip read back.
 *
 * READ IT LIKE THIS. R m s v n busy: n the strip's pixels drawn - 512 GP1(01h) reached the GPU first, fewer the block went first and the
 * reset cut its quad; busy = CHCR2 still busy after the bounded wait. Two passes. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-dma-fstore.exe --emu`.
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
#define K0 "nop\n"
#define G4 "sw $1, 0x814(%0)\n"
#define MA "sw $1, 0xa0(%0)\n"
#define BC "sw $1, 0xa4(%0)\n"
#define CF ".word 0x48423000\n"
/* 900014-42's sequence (gpu-dma-start's FUZZ) with its GP1(04h), MADR2, BCR2 stores and cfc2 each A / B / C / D: kept or a nop */
#define FZ(S, A, B, C, D) __asm__ volatile(".set push\n.set noreorder\n.set noat\n.balign 16\n" S \
    "lui $1, 0x400\nori $1, $1, 0x2\n" A "addu $1, %2, $0\n" B "lui $1, 0x1\nori $1, $1, 0x5\n" C \
    "lui $1, 0x100\nori $1, $1, 0x201\nsw $1, 0xa8(%0)\n" D "lui $1, 0x100\nsw $1, 0x814(%0)\n" ".set pop\n" \
    : : "r"(base), "r"(chcr), "r"(madr) : "$1", "$2", "memory")
#define SS(A, B, C, D) switch (s) { case 0: FZ(N0, A, B, C, D); break; case 1: FZ(N1, A, B, C, D); break; case 2: FZ(N2, A, B, C, D); break; default: FZ(N3, A, B, C, D); break; }
static void __attribute__((noinline)) fire(uint32_t base, int s, int v) {
    const uint32_t chcr = 0x01000201u, madr = (uint32_t)buf & 0xFFFFFCu;
    switch (v) {
    case 0: SS(K0, K0, K0, K0); break;   case 1: SS(G4, K0, K0, K0); break;   case 2: SS(K0, MA, K0, K0); break;   case 3: SS(G4, MA, K0, K0); break;
    case 4: SS(K0, K0, BC, K0); break;   case 5: SS(G4, K0, BC, K0); break;   case 6: SS(K0, MA, BC, K0); break;   case 7: SS(G4, MA, BC, K0); break;
    case 8: SS(K0, K0, K0, CF); break;   case 9: SS(G4, K0, K0, CF); break;   case 10: SS(K0, MA, K0, CF); break;  case 11: SS(G4, MA, K0, CF); break;
    case 12: SS(K0, K0, BC, CF); break;  case 13: SS(G4, K0, BC, CF); break;  case 14: SS(K0, MA, BC, CF); break;  default: SS(G4, MA, BC, CF); break;
    }
}

static void one(int m, int s, int v) {
    const uint32_t at = (256u << 16) | 0u, size = ((uint32_t)SH << 16) | (uint32_t)SW;
    gpuIdle();
    write32(GP1, 0x01000000u);
    write32(GP1, 0x04000000u);
    write32(GP0, 0x02000000u | 0x080808u); write32(GP0, at); write32(GP0, size);   /* CLEAR: (8,8,8) is 0421h */
    gpuIdle();
    fire((uint32_t)&dummy[0], s, v);                             /* the same instructions on RAM words: their cache lines are in */
    if (m) biosFlushCache();                                     /* ... or out again: every line of the real pass is fetched */
    write32(GP1, 0x04000002u);
    write32(MADR2, (uint32_t)buf & 0xFFFFFCu);
    write32(BCR2, (1u << 16) | 5u);
    waitT2(2000);
    fire(0x1F801000u, s, v);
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
    for (int j = 0; j < SW * SH / 2; j++) { const uint32_t w = read32(GP0); if ((w & 0xFFFF) != CLEAR) n++; if ((w >> 16) != CLEAR) n++; }
    printf("R %d %d %d %u %d\n", m, s, v, n, busy);
}

int main() {
    printf("\ngpu/gpu-dma-fstore\n");
    printf("R m s v n busy: 900014-42's sequence s nops into a cache line, its GP1(04h) / MADR2 / BCR2 stores and cfc2 kept by v's bits 0-3\n");
    printf("(else a nop in its place); a one-block GPU DMA (64 x 8 flat quad, 512 pixels), GP1(01h) behind its CHCR2 store. m 1: the code\n");
    printf("fetched again (FlushCache). n pixels drawn: 512 GP1(01h) first, fewer the block first and cut. No assertions.\n\n");
    buf[0] = 0x2800F800u; buf[1] = 0x00000000u; buf[2] = 0x00000040u; buf[3] = 0x00080000u; buf[4] = 0x00080040u;
    EnterCriticalSection();
    __asm__ volatile("mfc0 $8, $12\nlui $9, 0x4000\nor $8, $8, $9\nmtc0 $8, $12\nnop\n" : : : "$8", "$9");   /* SR.CU2: the cfc2 */
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP1, 0x03000001u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (263u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    for (int p = 0; p < 2; p++) for (int m = 0; m < 2; m++) for (int s = 0; s < 4; s++) for (int v = 0; v < 16; v++) one(m, s, v);
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-dma-fstore: Done.\n");
    for (;;) VSync(0);
}
