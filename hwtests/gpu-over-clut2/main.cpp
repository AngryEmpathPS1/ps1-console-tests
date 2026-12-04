/*
 * gpu/gpu-over-clut2 - WHEN A GOURAUD-TEXTURED POLYGON READS ITS CLUT, BY ITS SIZE: CPU-FED WORDS OVERWRITE ITS SLOT k CYCLES AFTER THE
 * RING FILLS (the GPU session, 2026-12-03; the SCPH-7001 scoreboard r1, case 900003-62; gpu-over-clut1's sequel).
 *
 * WHY. gpu-over-clut1 on the 7001, 9001 and PSone: a CPU-fed gouraud-textured 60x60 triangle reads its CLUT between k 144 and 152 after the
 * ring fills (a plain textured one before it fills). Candidate O1 (experiments/gpureach/overclut/mko1.js) reads it at the core's own set-up
 * end and lands 16-24 cycles late. Two readings part here: the read a fixed lead before the set-up's end (it moves with the polygon's
 * size, as the set-up does) or a fixed time after the ring fills (it does not).
 *
 * WHAT IT DOES. gpu-over-clut1's G 1 case with four shapes, gouraud-textured, 4-bit, CLUT A at (0,480) (entries 1-15 7FFFh), every texel
 * index 1, uv spanning 60 in each: S 0 the 60x60 triangle (gpu-over-clut1's), S 1 a 16x16 triangle, S 2 a 200x120 triangle, S 3 a 60x60
 * quad (3Ch, 12 words). Stored by the CPU, GP0 NOPs to fill the 16-word ring, k single cycles, then GP0 NOP words on slots 0-2 - the one on
 * slot 2 (04100000h) points the CLUT at (256,16), all 0000h. The pixel at a quarter of the shape: 7FFFh drawn with CLUT A (read first), 0
 * with CLUT B. k 0 .. 504 by 8. The display off. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-over-clut2.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP0 0x1F801810u
#define GP1 0x1F801814u
static void waitIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
#define NMAX 512
static void sled(uint32_t n) {
    __asm__ volatile(
        ".set push\n.set noreorder\n"
        "la $t0, 1f\n"
        "sll $t1, %0, 2\n"
        "subu $t0, $t0, $t1\n"
        "jr $t0\n"
        "nop\n"
        ".rept 512\nnop\n.endr\n"
        "1:\n"
        ".set pop\n"
        :: "r"(n < NMAX ? n : NMAX - 1) : "t0", "t1");
}
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }
static const uint32_t CLUTA = (480u << 6) | 0u;            /* (0,480) */
static const uint32_t PAGE = (8u) | (1u << 4) | (0u << 7);  /* 4-bit, X 512, Y 256 */
static const int SW[3] = { 60, 16, 200 }, SH[3] = { 60, 16, 120 };

static uint16_t readPx(int x, int y) {
    waitIdle();
    write32(GP0, 0xC0000000u); write32(GP0, xy(x, y)); write32(GP0, xy(2, 1));
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    return (uint16_t)read32(GP0);
}
static uint16_t one(int S, uint32_t k) {
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(208, 192)); write32(GP0, xy(256, 160));   /* the background 0 */
    waitIdle();
    const uint32_t A0 = 0x04000000u, A1 = 0x04000000u, A2 = 0x04100000u;                    /* NOPs; A2's high half the CLUT at (256,16) */
    const int x0 = 220, y0 = 200;
    if (S < 3) {
        const int w = SW[S], h = SH[S];
        write32(GP0, 0x34808080u); write32(GP0, xy(x0, y0)); write32(GP0, (CLUTA << 16) | 0u);
        write32(GP0, 0x808080u); write32(GP0, xy(x0 + w, y0)); write32(GP0, (PAGE << 16) | 60u);
        write32(GP0, 0x808080u); write32(GP0, xy(x0, y0 + h)); write32(GP0, (60u << 8));
        for (int i = 0; i < 7; i++) write32(GP0, 0);                                      /* slots 9..15 */
    } else {
        write32(GP0, 0x3C808080u); write32(GP0, xy(x0, y0)); write32(GP0, (CLUTA << 16) | 0u);
        write32(GP0, 0x808080u); write32(GP0, xy(x0 + 60, y0)); write32(GP0, (PAGE << 16) | 60u);
        write32(GP0, 0x808080u); write32(GP0, xy(x0, y0 + 60)); write32(GP0, (60u << 8));
        write32(GP0, 0x808080u); write32(GP0, xy(x0 + 60, y0 + 60)); write32(GP0, (60u << 8) | 60u);
        for (int i = 0; i < 4; i++) write32(GP0, 0);                                      /* slots 12..15 */
    }
    sled(k);
    write32(GP0, A0); write32(GP0, A1); write32(GP0, A2);                                 /* slots 0, 1, 2 */
    waitIdle();
    const int w = S < 3 ? SW[S] : 60, h = S < 3 ? SH[S] : 60;
    return readPx(x0 + ((w / 4) & ~1), y0 + h / 4);   /* an even X, as gpu-over-clut1's */
}

int main() {
    printf("\ngpu/gpu-over-clut2\n");
    printf("A gouraud-textured 4-bit polygon (S 0: 60x60 triangle; S 1: 16x16; S 2: 200x120; S 3: a 60x60 quad) stored by the CPU, GP0 NOPs\n");
    printf("to fill the ring, k cycles, then words on slots 0-2 pointing its CLUT at zeros: the pixel at a quarter (7fff: CLUT A read first).\n\n");
    EnterCriticalSection();
    write32(GP1, 0x03000001u);                                                          /* the display off */
    write32(GP0, 0xE1000000u | PAGE); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    waitIdle();
    /* the texture: 1111h a halfword (every 4-bit texel index 1) - colour 204088h fills as R 17, G 8, B 4. gpu-over-clut1's 111111h
     * fills 0842h, texels 2 4 8 0: every fourth one transparent, which its read point happened to miss. */
    write32(GP0, 0x02204088u); write32(GP0, xy(512, 256)); write32(GP0, xy(16, 64)); waitIdle();
    write32(GP0, 0xA0000000u); write32(GP0, xy(0, 480)); write32(GP0, xy(16, 1));
    write32(GP0, 0x7FFF0000u); for (int i = 0; i < 7; i++) write32(GP0, 0x7FFF7FFFu);
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(256, 16)); write32(GP0, xy(16, 1)); waitIdle();
    for (int S = 0; S < 4; S++) one(S, 0);   /* the code warm */
    static uint16_t r[4][64];
    for (int S = 0; S < 4; S++) for (uint32_t k = 0; k <= 504; k += 8) r[S][k / 8] = one(S, k);
    waitIdle();
    write32(GP1, 0x03000000u);
    ExitCriticalSection();
    for (int S = 0; S < 4; S++) { printf("S %d :", S); for (int i = 0; i <= 63; i++) printf(" %x", (unsigned)r[S][i]); printf("\n"); }
    printf("\ngpu/gpu-over-clut2: Done.\n");
    for (;;) VSync(0);
}
