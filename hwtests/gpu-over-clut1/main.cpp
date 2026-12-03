/*
 * gpu/gpu-over-clut1 - WHEN A TEXTURED POLYGON READS ITS CLUT FROM ITS FIFO SLOT: CPU-FED WORDS OVERWRITE THE SLOT k CYCLES ON (the GPU session,
 * 2026-12-03; the SCPH-7001 scoreboard r1, case 900003-62).
 *
 * WHY. The console fuzzer's shrink of 900003-62 on the 7001 (C:/psx-fuzz/score/r1/try-1796323048435): a gouraud-textured triangle, a gouraud
 * quad and a fill stored by the CPU back to back (20 words): the triangle does not show at all on the console; without the fill, or with a
 * wait before it, it does. The fill's second word lands on the triangle's third slot (its u0 v0 and CLUT) and points the CLUT at zeros. This
 * core models a FIFO overrun only for DMA-fed words, and reads the CLUT at GP0_OVR.late (22 cycles; its upper bound unmeasured).
 *
 * WHAT IT DOES. A 4-bit textured triangle (24h raw, 7 words, or the gouraud-textured 34h, 9 words), its CLUT at (0,480) (entries 1-15 7FFFh)
 * and its texels all index 1, stored by the CPU; then GP0 NOPs to fill the 16-word ring; then k single cycles; then GP0 NOP words that land on
 * slots 0, 1 and 2 - the one on slot 2 (04100000h) points the CLUT at (256,16), filled with 0000h (transparent). The pixel at the triangle's
 * middle: 7FFFh drawn with CLUT A (read before the overwrite), 0 (the background) with CLUT B (read after). k 0 .. 400 by 8. The display off.
 * No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-over-clut1.exe --emu`.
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

static uint16_t readPx(int x, int y) {
    waitIdle();
    write32(GP0, 0xC0000000u); write32(GP0, xy(x, y)); write32(GP0, xy(2, 1));
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    return (uint16_t)read32(GP0);
}
/* the triangle: (20,0) (80,0) (20,60) from the area's origin (200,200), drawn at full texel index 1 */
static uint16_t one(int G, uint32_t k) {
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(192, 192)); write32(GP0, xy(128, 96));   /* the background 0 */
    waitIdle();
    const uint32_t A0 = 0x04000000u, A1 = 0x04000000u, A2 = 0x04100000u;                    /* NOPs; A2's high half the CLUT at (256,16) */
    if (!G) {
        write32(GP0, 0x25808080u); write32(GP0, xy(220, 200)); write32(GP0, (CLUTA << 16) | 0u);
        write32(GP0, xy(280, 200)); write32(GP0, (PAGE << 16) | 60u); write32(GP0, xy(220, 260)); write32(GP0, (60u << 8));
        for (int i = 0; i < 9; i++) write32(GP0, 0);                                      /* slots 7..15 */
    } else {
        write32(GP0, 0x34808080u); write32(GP0, xy(220, 200)); write32(GP0, (CLUTA << 16) | 0u);
        write32(GP0, 0x808080u); write32(GP0, xy(280, 200)); write32(GP0, (PAGE << 16) | 60u);
        write32(GP0, 0x808080u); write32(GP0, xy(220, 260)); write32(GP0, (60u << 8));
        for (int i = 0; i < 7; i++) write32(GP0, 0);                                      /* slots 9..15 */
    }
    sled(k);
    write32(GP0, A0); write32(GP0, A1); write32(GP0, A2);                                 /* slots 0, 1, 2 */
    waitIdle();
    return readPx(236, 220);
}

int main() {
    printf("\ngpu/gpu-over-clut1\n");
    printf("A 4-bit textured triangle (G 0: 24h-class raw, 7 words; G 1: gouraud-textured 34h, 9 words) stored by the CPU, GP0 NOPs to\n");
    printf("fill the ring, k cycles, then words on slots 0-2 pointing its CLUT at zeros: the pixel in its middle (7fff: CLUT A read first).\n\n");
    EnterCriticalSection();
    write32(GP1, 0x03000001u);                                                          /* the display off */
    write32(GP0, 0xE1000000u | PAGE); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    waitIdle();
    /* the texture: 4-bit, every texel index 1 (1111h a halfword), 64 x 64 at (512,256) - 16 halfwords a row */
    write32(GP0, 0x02111111u); write32(GP0, xy(512, 256)); write32(GP0, xy(16, 64)); waitIdle();
    /* CLUT A at (0,480): entry 0 0, entries 1-15 7FFFh; CLUT B at (256,16): 16 entries 0 */
    write32(GP0, 0xA0000000u); write32(GP0, xy(0, 480)); write32(GP0, xy(16, 1));
    write32(GP0, 0x7FFF0000u); for (int i = 0; i < 7; i++) write32(GP0, 0x7FFF7FFFu);
    waitIdle();
    write32(GP0, 0x02000000u); write32(GP0, xy(256, 16)); write32(GP0, xy(16, 1)); waitIdle();
    one(0, 0); one(1, 0);   /* the code warm */
    static uint16_t r[2][51];
    for (int G = 0; G < 2; G++) for (uint32_t k = 0; k <= 400; k += 8) r[G][k / 8] = one(G, k);
    waitIdle();
    write32(GP1, 0x03000000u);
    ExitCriticalSection();
    for (int G = 0; G < 2; G++) { printf("G %d :", G); for (int i = 0; i <= 50; i++) printf(" %x", (unsigned)r[G][i]); printf("\n"); }
    printf("\ngpu/gpu-over-clut1: Done.\n");
    for (;;) VSync(0);
}
