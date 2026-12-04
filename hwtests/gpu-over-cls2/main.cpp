/*
 * gpu/gpu-over-cls2 - WHEN A CPU-FED QUAD'S SECOND TRIANGLE READS ITS VERTICES, BY THE QUAD'S SIZE (the GPU session, 2026-12-04; the 7001
 * scoreboard r1's GPU misses; gpu-over-cls1's sequel).
 *
 * WHY. gpu-over-cls1 on the 9001 and PSone, read through the core's clock: a CPU-fed quad's second triangle reads its three vertices well after
 * the first triangle's set-up ends (D) - D + 90 (38h), + 66 (2Ch), + 196 (3Ch) - about D + setup2 - 50, setup2 the core's own time for the second
 * triangle's set-up (GPU_QUAD_SETUP2: 156 / 115 / 242 there). One size each cannot part that from a fixed offset per class. setup2 moves with the
 * quad's edges; this test moves them.
 *
 * WHAT IT DOES. Quads 38h (gouraud), 2Ch (textured), 3Ch (gouraud-textured) at S 0 16x16, S 1 60x60, S 2 120x90 from (220,130), uv 0..60,
 * CLUT A at (0,20) (entries 1-15 7FFFh), every 4-bit texel index 1. Stored by the CPU, GP0 NOPs to fill the 16-word ring, k single cycles, then
 * the same quad with every vertex 400 to the right written onto its slots (each word a NOP when it runs, as gpu-over-cls1's). The pixel in the
 * second triangle at three quarters across, seven eighths down. k 0 .. 504 by 8. The display off. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-over-cls2.exe --emu`.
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
static const uint32_t CLUTA = (20u << 6) | 0u;               /* (0,20): its word's top byte 05h, a NOP */
static const uint32_t PAGE = (8u) | (1u << 4) | (0u << 7);  /* 4-bit, X 512, Y 256 */
static const uint8_t CLS[3] = { 0x38, 0x2C, 0x3C };
static const int SW[3] = { 16, 60, 120 }, SH[3] = { 16, 60, 90 };
static const int TU[4] = { 0, 60, 0, 60 }, TV[4] = { 0, 0, 60, 60 };

static int build(uint32_t *w, int c, int s, int moved) {
    const int g = c & 0x10, t = c & 4, x0 = 220, y0 = 130, dx = moved ? 400 : 0;
    const int VX[4] = { x0, x0 + SW[s], x0, x0 + SW[s] }, VY[4] = { y0, y0, y0 + SH[s], y0 + SH[s] };
    const uint32_t col = t ? 0x808080u : 0x0000FFu;
    int k = 0;
    for (int i = 0; i < 4; i++) {
        if (i == 0) w[k++] = (moved ? 0u : ((uint32_t)c << 24)) | col; else if (g) w[k++] = col;
        w[k++] = xy(VX[i] + dx, VY[i]);
        if (t) w[k++] = (i == 0 ? (CLUTA << 16) : i == 1 ? (PAGE << 16) : 0u) | ((uint32_t)TV[i] << 8) | (uint32_t)TU[i];
    }
    return k;
}
static uint16_t readPx(int x, int y) {
    waitIdle();
    write32(GP0, 0xC0000000u); write32(GP0, xy(x, y)); write32(GP0, xy(2, 1));
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    return (uint16_t)read32(GP0);
}
static uint32_t P[12], R[12];
static uint16_t one(int c, int s, uint32_t k) {
    const int n = build(P, c, s, 0); build(R, c, s, 1);
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(208, 128)); write32(GP0, xy(144, 96));   /* the background 0 */
    waitIdle();
    for (int i = 0; i < n; i++) write32(GP0, P[i]);
    for (int i = n; i < 16; i++) write32(GP0, 0);                                         /* NOPs: the ring full */
    sled(k);
    for (int i = 0; i < n; i++) write32(GP0, R[i]);                                       /* R onto P's slots */
    waitIdle();
    return readPx(220 + ((3 * SW[s] / 4) & ~1), 130 + 7 * SH[s] / 8);
}

int main() {
    printf("\ngpu/gpu-over-cls2\n");
    printf("A quad (38h, 2Ch, 3Ch; S 0 16x16, S 1 60x60, S 2 120x90) stored by the CPU, NOPs to fill the ring, k cycles, then the quad moved 400 right\n");
    printf("onto its slots: the pixel in its second triangle, k 0..504 by 8. No assertions.\n\n");
    EnterCriticalSection();
    write32(GP1, 0x03000001u);                                                          /* the display off */
    write32(GP0, 0xE1000000u | PAGE); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    waitIdle();
    write32(GP0, 0x02204088u); write32(GP0, xy(512, 256)); write32(GP0, xy(16, 64)); waitIdle();   /* 1111h: every texel index 1 */
    write32(GP0, 0xA0000000u); write32(GP0, xy(0, 20)); write32(GP0, xy(16, 1));
    write32(GP0, 0x7FFF0000u); for (int i = 0; i < 7; i++) write32(GP0, 0x7FFF7FFFu);
    waitIdle();
    for (int ci = 0; ci < 3; ci++) for (int s = 0; s < 3; s++) one(CLS[ci], s, 0);   /* the code warm */
    static uint16_t r[3][3][64];
    for (int ci = 0; ci < 3; ci++) for (int s = 0; s < 3; s++) for (uint32_t k = 0; k <= 504; k += 8) r[ci][s][k / 8] = one(CLS[ci], s, k);
    waitIdle();
    write32(GP1, 0x03000000u);
    ExitCriticalSection();
    for (int ci = 0; ci < 3; ci++) for (int s = 0; s < 3; s++) { printf("%02x S %d :", CLS[ci], s); for (int i = 0; i <= 63; i++) printf(" %x", (unsigned)r[ci][s][i]); printf("\n"); }
    printf("\ngpu/gpu-over-cls2: Done.\n");
    for (;;) VSync(0);
}
