/*
 * gpu/gpu-over-cls1 - WHEN EACH POLYGON CLASS READS ITS WORDS, CPU-FED: A WHOLE REPLACEMENT POLYGON WRITTEN ONTO ITS SLOTS k CYCLES AFTER
 * THE RING FILLS (the GPU session, 2026-12-04; the SCPH-7001 scoreboard r1's GPU misses; gpu-over-clut1 / -clut2's sequel).
 *
 * WHY. gpu-over-clut1 / -clut2 on three consoles: a CPU-fed gouraud-textured polygon's slots are overwritten by CPU words stored before
 * its set-up ends, its CLUT read 24 cycles before that end (experiments/land_cpuovr.js); a plain textured triangle reads its CLUT before
 * the ring fills. Of r1's 73 GPU misses, 27 hold a CPU-fed gouraud-textured polygon with the ring wrapped behind it, and many of the rest
 * the same with the other classes (plain textured quads and triangles above all), which land_cpuovr leaves as they were.
 *
 * WHAT IT DOES. For each class C - 20h flat triangle, 28h flat quad, 30h gouraud triangle, 38h gouraud quad, 24h textured triangle, 2Ch
 * textured quad, 34h gouraud-textured triangle, 3Ch gouraud-textured quad - the polygon P (vertices (220,150) (280,150) (220,210)
 * [(280,210)], uv 0..60, CLUT A at (0,20) entries 1-15 7FFFh, every 4-bit texel index 1) is stored by the CPU, GP0 NOPs fill the 16-word
 * ring, k single cycles pass, then a replacement R of the same length is stored, each word onto P's own slot:
 *   V 0 the colours only (untextured red 0000FFh -> green 00FF00h; textured 808080h -> 404040h, half bright),
 *   V 1 the vertices only (each moved 400 to the right, off the pixels read),
 *   V 2 the CLUT only (textured: CLUT B at (256,16), all 0000h).
 * Every word of R runs as a NOP after P (its top byte 00h / 04h / 05h). Then two pixels: a at (236,162) in the first triangle, b at
 * (268,202) in a quad's second (a triangle's b is background). k 0 .. 400 by 8.
 * The display off. No assertions. Each line: class, variant, pixel, then the 51 values (hex).
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-over-cls1.exe --emu`.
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
/* Every word of R must do nothing when it runs after P (it is a command of its own once P is done): its top byte a NOP (00h, 04h-1Eh).
 * So R's first word drops P's command byte, every vertex has y < 256, and CLUT A sits at (0,20): its word's top byte 05h (at (0,480) it
 * would be 78h, a rectangle). The page word's top byte is 00h, CLUT B's (256,16) 04h. */
static const uint32_t CLUTA = (20u << 6) | 0u, CLUTB = (16u << 6) | (256u >> 4);   /* (0,20), (256,16) */
static const uint32_t PAGE = (8u) | (1u << 4) | (0u << 7);  /* 4-bit, X 512, Y 256 */
static const uint8_t CLS[8] = { 0x20, 0x28, 0x30, 0x38, 0x24, 0x2C, 0x34, 0x3C };
static const int VX[4] = { 220, 280, 220, 280 }, VY[4] = { 150, 150, 210, 210 }, TU[4] = { 0, 60, 0, 60 }, TV[4] = { 0, 0, 60, 60 };

/* the polygon's words: variant v changes the colours (0), the vertices (1) or the CLUT (2); orig: none */
static int build(uint32_t *w, int c, int v, int orig) {
    const int g = c & 0x10, t = c & 4, n = (c & 8) ? 4 : 3;
    const uint32_t col = t ? ((!orig && v == 0) ? 0x404040u : 0x808080u) : ((!orig && v == 0) ? 0x00FF00u : 0x0000FFu);
    const int dx = (!orig && v == 1) ? 400 : 0;
    const uint32_t clut = (!orig && v == 2) ? CLUTB : CLUTA;
    int k = 0;
    for (int i = 0; i < n; i++) {
        if (i == 0) w[k++] = (orig ? ((uint32_t)c << 24) : 0u) | col; else if (g) w[k++] = col;   /* R's first word a NOP */
        w[k++] = xy(VX[i] + dx, VY[i]);
        if (t) w[k++] = (i == 0 ? (clut << 16) : i == 1 ? (PAGE << 16) : 0u) | ((uint32_t)TV[i] << 8) | (uint32_t)TU[i];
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
static uint16_t pa, pb;
static void one(int c, int v, uint32_t k) {
    const int n = build(P, c, v, 1); build(R, c, v, 0);
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(208, 144)); write32(GP0, xy(128, 96));   /* the background 0 */
    waitIdle();
    for (int i = 0; i < n; i++) write32(GP0, P[i]);
    for (int i = n; i < 16; i++) write32(GP0, 0);                                         /* NOPs: the ring full */
    sled(k);
    for (int i = 0; i < n; i++) write32(GP0, R[i]);                                       /* R onto P's slots */
    waitIdle();
    pa = readPx(236, 162); pb = readPx(268, 202);
}

int main() {
    printf("\ngpu/gpu-over-cls1\n");
    printf("Each polygon class stored by the CPU, GP0 NOPs to fill the ring, k cycles, then a replacement onto its slots - V 0 the colours,\n");
    printf("V 1 the vertices, V 2 the CLUT: pixel a (236,162), b (268,202, a quad's second half), k 0..400 by 8. No assertions.\n\n");
    EnterCriticalSection();
    write32(GP1, 0x03000001u);                                                          /* the display off */
    write32(GP0, 0xE1000000u | PAGE); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    waitIdle();
    /* the texture: 1111h a halfword, every 4-bit texel index 1 (colour 204088h fills R 17, G 8, B 4; gpu-over-clut2) */
    write32(GP0, 0x02204088u); write32(GP0, xy(512, 256)); write32(GP0, xy(16, 64)); waitIdle();
    write32(GP0, 0xA0000000u); write32(GP0, xy(0, 20)); write32(GP0, xy(16, 1));
    write32(GP0, 0x7FFF0000u); for (int i = 0; i < 7; i++) write32(GP0, 0x7FFF7FFFu);
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(256, 16)); write32(GP0, xy(16, 1)); waitIdle();
    for (int ci = 0; ci < 8; ci++) one(CLS[ci], 0, 0);   /* the code warm */
    static uint16_t r[8][3][2][51];
    for (int ci = 0; ci < 8; ci++) {
        const int c = CLS[ci], nv = (c & 4) ? 3 : 2;
        for (int v = 0; v < nv; v++) for (uint32_t k = 0; k <= 400; k += 8) { one(c, v, k); r[ci][v][0][k / 8] = pa; r[ci][v][1][k / 8] = pb; }
    }
    waitIdle();
    write32(GP1, 0x03000000u);
    ExitCriticalSection();
    for (int ci = 0; ci < 8; ci++) {
        const int c = CLS[ci], nv = (c & 4) ? 3 : 2;
        for (int v = 0; v < nv; v++) for (int p = 0; p < ((c & 8) ? 2 : 1); p++) {
            printf("%02x V %d %c :", c, v, p ? 'b' : 'a'); for (int i = 0; i <= 50; i++) printf(" %x", (unsigned)r[ci][v][p][i]); printf("\n");
        }
    }
    printf("\ngpu/gpu-over-cls1: Done.\n");
    for (;;) VSync(0);
}
