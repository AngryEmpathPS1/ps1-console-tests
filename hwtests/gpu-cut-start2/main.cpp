/*
 * gpu/gpu-cut-start2 - gpu-cut-start2 with primitives that READ the frame buffer (semi-transparent, mask-checked): what a reset keeps in their first ~200 cycles (the GPU
 * session, 2026-12-08; the SCPH-7001 scoreboard r3's GP1(01h) residue).
 *
* WHY (start2). gpu-cut-start2 on six consoles (2026-12-08): the new GPU draws a small opaque primitive at a steady rate from a fixed
 * start (flat polygons ~0.54 cycles a pixel), not spread over its busy span. r3 900010-1's semi-transparent flat triangle keeps fewer pixels
 * on the 7001 than that rate gives: a primitive reading the frame buffer may draw slower. The start1 text follows.
 * WHY (start1). r3's shrinks that end on GP1(01h) (900012-35, -107, 900014-78, -87 on v0.377.415) differ from the 7001 by a few pixels of the row the
 * reset finds: 900012-35's 4-bit textured rectangle 64 x 22 keeps none on the console where this core's reset, 19 cycles into it, keeps 9
 * pixels, and 15 where the core (29 cycles in) keeps 16; 900014-87's flat triangle (drawn bottom-up from its core vertex) keeps its two last
 * rows but not the third where this core keeps all three. GP1_CUT (land_gp1cut) lays a job's rows evenly over its span from S cycles after its
 * start, S 0 for every polygon and rectangle: hwtests/gpu-abort's 256-row primitives and Timer 2 at the system clock / 8 could not see the
 * first ~100 cycles.
 *
 * WHAT IT DOES. A 64 x 64 area at (512,256) filled with a sentinel; the texture cache cleared (GP0(01h)); a primitive's words but its last;
 * then, in one piece of code with the instruction cache warmed by a dry run: Timer 2 (system clock) read, the last word stored, N nops,
 * GP1(01h) stored, Timer 2 read. Printed per row: P the primitive, N, t (Timer 2 from before the last word to after the reset: the same
 * code on the emulator prints its own), n the pixels not the sentinel, h an FNV-1a hash of the area's 2048 words.
 *   R4  GP0(64h) 4-bit textured rectangle 64 x 22 at (512,260), CLUT (0,480) colour 1 green, texels all 1 (r3 900012-35's kind)
 *   FR  GP0(60h) flat rectangle 64 x 22 at (512,260)
 *   FB  GP0(20h) flat triangle (552,258) (575,276) (514,296): its core vertex (the leftmost) the bottom one - drawn bottom-up (900014-87's)
 *   FT  GP0(20h) flat triangle (514,258) (572,266) (542,296): core vertex the top one - drawn top-down
 *   GT  GP0(30h) gouraud triangle, FT's corners
 *   T4  GP0(24h) 4-bit textured triangle, FT's corners, the R4 texture
 *   LN  GP0(40h) flat line (562,258) - (517,316) (900014-78's kind: steep)
 * N 0, 4 .. 200 nops. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-cut-start2.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define SENT 0x7C1Fu

/* cutAt(last, skip): read Timer 2, store last to GP0, run (256 - skip) nops, store GP1(01h), read Timer 2; returns the difference. */
extern "C" uint32_t cutAt(uint32_t last, uint32_t skip);
__asm__(
    ".section .text\n .global cutAt\n .type cutAt, @function\n .set noreorder\n .set noat\n"
    "cutAt:\n"
    " la $t2, 1f\n"
    " sll $a1, $a1, 2\n"
    " addu $t2, $t2, $a1\n"
    " lui $t8, 0x1F80\n"
    " lui $t3, 0x0100\n"
    " lhu $t0, 0x1120($t8)\n"
    " sw $a0, 0x1810($t8)\n"
    " jr $t2\n"
    " nop\n"
    "1:\n .rept 256\n nop\n .endr\n"
    " sw $t3, 0x1814($t8)\n"
    " lhu $t1, 0x1120($t8)\n"
    " nop\n"
    " subu $v0, $t1, $t0\n"
    " jr $ra\n"
    " andi $v0, $v0, 0xFFFF\n"
    " .set at\n .set reorder\n");

static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void settle(int n) { for (volatile int i = 0; i < n; i++) {} }

static void prep() {
    write32(GP1, 0x01000000u); settle(100); gpuIdle();
    write32(GP0, 0xE1000000u | (1u << 10) | 12u);                 /* texpage (768,0) 4-bit, drawing to the display allowed, no dither */
    write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    write32(GP0, 0x02FF00FFu); write32(GP0, (256u << 16) | 512u); write32(GP0, (64u << 16) | 64u);   /* the area: sentinel magenta */
    gpuIdle();
    write32(GP0, 0x01000000u);                                     /* the texture cache cleared */
    gpuIdle();
}
static void frame() {   /* the texture (768,0) 64 x 64 halfwords all 1111h: 4-bit texels all 1; the CLUT (0,480) 16 entries green */
    write32(GP1, 0x01000000u); settle(100); gpuIdle();
    write32(GP0, 0xA0000000u); write32(GP0, 768u); write32(GP0, (64u << 16) | 64u);
    for (int i = 0; i < 64 * 64 / 2; i++) write32(GP0, 0x11111111u);
    gpuIdle();
    write32(GP0, 0x0200FF00u); write32(GP0, 480u << 16); write32(GP0, (1u << 16) | 16u);
    gpuIdle();
}
static void readArea(uint32_t *n, uint32_t *h) {
    settle(20000); gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, (256u << 16) | 512u); write32(GP0, (64u << 16) | 64u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t c = 0, f = 2166136261u;
    for (int j = 0; j < 64 * 64 / 2; j++) {
        const uint32_t v = read32(GP0);
        if ((v & 0x7FFF) != SENT) c++;
        if (((v >> 16) & 0x7FFF) != SENT) c++;
        f = (f ^ v) * 16777619u;
    }
    *n = c; *h = f;
}

enum { R4, FR, FB, FT, GT, T4, LN, NP };   /* start2: the same slots, semi or mask-checked */
static const char *NAMES[NP] = { "RS4", "RS", "BS", "FS", "GS", "FM", "LS" };
#define XY(x, y) (((uint32_t)(y) << 16) | (uint32_t)(x))
/* every word of the primitive but its last; returns the last */
static uint32_t sendButLast(int p) {
    switch (p) {
    case R4: write32(GP0, 0x66808080u); write32(GP0, XY(512, 260)); write32(GP0, (480u << 22) | 0u); return (22u << 16) | 64u;   /* CLUT (0,480): 480 << 6 */
    case FR: write32(GP0, 0x6200C0C0u); write32(GP0, XY(512, 260)); return (22u << 16) | 64u;
    case FB: write32(GP0, 0x2200C0C0u); write32(GP0, XY(552, 258)); write32(GP0, XY(575, 276)); return XY(514, 296);
    case FT: write32(GP0, 0x2200C0C0u); write32(GP0, XY(514, 258)); write32(GP0, XY(572, 266)); return XY(542, 296);
    case GT: write32(GP0, 0x320000FFu); write32(GP0, XY(514, 258)); write32(GP0, 0x0000FF00u); write32(GP0, XY(572, 266)); write32(GP0, 0x00FF0000u); return XY(542, 296);
    case T4: write32(GP0, 0xE6000002u); write32(GP0, 0x2000C0C0u); write32(GP0, XY(514, 258)); write32(GP0, XY(572, 266)); return XY(542, 296);   /* FM: FT with the mask checked (E6h bit 1; nothing in the area has bit 15) */
    case LN: write32(GP0, 0x4200C0C0u); write32(GP0, XY(562, 258)); return XY(517, 316);
    }
    return 0;
}

int main() {
    printf("\ngpu/gpu-cut-start2\n");
    printf("R P N t n h: GP1(01h) N nops after a small primitive's last word; t Timer 2 (system clock) across them; n pixels kept of the 64 x 64\n");
    printf("area at (512,256), h its FNV-1a. RS4 RS BS FS GS FM LS: start1's R4 FR FB FT GT LN semi (mode 0, E1 bits 5-6 = 0), FM start1's FT mask-checked. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);   /* system clock, free running */
    frame();
    for (int p = 0; p < NP; p++) {
        for (int N = 0; N <= 200; N += 4) {
            prep();
            cutAt(0, 256 - N);   /* the dry run: GP0(00h), the same nops, GP1(01h) - the instruction cache warmed */
            gpuIdle(); settle(200);
            const uint32_t last = sendButLast(p);
            const uint32_t t = cutAt(last, 256 - N);
            uint32_t n, h;
            readArea(&n, &h);
            printf("R %s %d %u %u %08x\n", NAMES[p], N, (unsigned)t, (unsigned)n, (unsigned)h);
        }
        uint32_t n, h;   /* the control: the primitive whole */
        prep(); { const uint32_t last = sendButLast(p); write32(GP0, last); } readArea(&n, &h);
        printf("R %s whole - %u %08x\n\n", NAMES[p], (unsigned)n, (unsigned)h);
    }
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("gpu/gpu-cut-start2: Done.\n");
    for (;;) VSync(0);
}
