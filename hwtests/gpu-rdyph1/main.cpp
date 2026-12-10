/*
 * gpu/gpu-rdyph1 - GPUSTAT's ready edges against where a command starts from the hblank: a second GPU phase? (2026-12-10, the GPU
 * session, for main; an external review, 2026-12-10, its section 4.2.)
 *
 * WHY. The fuzzer (Console fuzzer 3, 2026-12-10) reads the consoles' GPU rows varying between boots (2.19 values a field) where this
 * core is nearly flat (1.19; 14 of 16 fields one value): the core draws no GPU phase at all (gpuTickFrac / lineTick start at 0 every
 * boot). If the GPU's own clock phase against the CPU's is the boot draw, it shows in the display's timing (the dot clock against
 * the hblank) AND in the FIFO's readiness alike; if readiness moves where the display's phase does not, there is a second phase.
 * No test here swept a ready edge against an offset from the hblank before (gpu-cmd-ready, gpu-c0-ready, gpu-clut-ready: one place).
 *
 * WHAT IT DOES. Interrupts off, no disc, the display on at 320 x 240 NTSC 15-bit. Timer 0 the system clock reset by hblank (each
 * trial's d: cycles since the hblank when it starts, to the cycle), Timer 1 counting hblanks, Timer 2 the system clock. A trial is
 * one hblank edge inside vblank (8 a frame): d, then j cycles of cached nops (j = 0..31), the action, k more cycles, ONE GPUSTAT read.
 *   F  GP0(02h): a fill 16 x 2 at (0,256) - its bit 26 edge (ready for a command) after the third word.
 *   f  the same with the display off (GP1(03h) = 1): no scan-out at all, the control.
 *   R  F's fill, then GP0(C0h): VRAM (0,256) 2 x 1 to the CPU - its bit 27 edge (ready to send VRAM) after the C0h's size word; the
 *      word read after. The fill holds the C0h back: alone, bit 27 rises 17-20 cycles after the size word on three consoles (STATUS
 *      "GPUSTAT bit 27 after a GP0(C0h)"), inside this probe's own call overhead; behind the fill its edge is on the grid, and R - F
 *      is the C0h's rise after a GPU-clocked command ends.
 * k is found first on this console (a coarse scan at j = 0, 8 apart), then the fine grid is 48 k one apart around that edge.
 *   D  Timer 0 on the DOT clock reset by hblank, read j cycles after the edge (8 reads each j): the dots since the hblank.
 *
 * READ IT LIKE THIS.
 *   K <kind> <edge>                    the coarse edge; the fine grid runs from edge - 24
 *   <kind> j <j> r <rep> k0 <k0> : <48 d> | <48 hex digits>   d per trial, then GPUSTAT bits 26-28 per trial (bit 26 = 1, 27 = 2, 28 = 4)
 *   D j <j> : <8 values>
 * No assertions - compare against your emulator, and across boots (the point: the same console's runs, power cycled between).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT 0x1F801070u
#define T0_COUNT 0x1F801100u
#define T0_MODE  0x1F801104u
#define T1_COUNT 0x1F801110u
#define T1_MODE  0x1F801114u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

#define NK 48
#define NMAX 320

static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }

/* n cycles, one at a time: a jump into a run of 320 nops, n from its end (cached code, a cycle each) - gpu-a0vph's, longer */
static void sled(uint32_t n) {
    __asm__ volatile(
        ".set push\n.set noreorder\n"
        "la $t0, 1f\n"
        "sll $t1, %0, 2\n"
        "subu $t0, $t0, $t1\n"
        "jr $t0\n"
        "nop\n"
        ".rept 320\nnop\n.endr\n"
        "1:\n"
        ".set pop\n"
        :: "r"(n < NMAX ? n : NMAX - 1) : "t0", "t1");
}

static void vbl() {
    write32(I_STAT, ~1u);
    for (int i = 0; i < 2000000 && !(read32(I_STAT) & 1u); i++) {}
}

/* one trial on the next hblank edge: d (Timer 0), j nops, the action's three words, m x 256 + fine nops, GPUSTAT */
static __attribute__((noinline, noclone)) uint32_t trial(int kind, uint32_t j, uint32_t m, uint32_t fine, uint16_t *dOut) {
    const uint16_t e = read16(T1_COUNT);
    while (read16(T1_COUNT) == e) {}
    const uint16_t d = read16(T0_COUNT);
    sled(j);
    if (kind == 'R') { write32(GP0, 0x02000000u); write32(GP0, 0x01000000u); write32(GP0, (2u << 16) | 16u);
                       write32(GP0, 0xC0000000u); write32(GP0, 0x01000000u); write32(GP0, (1u << 16) | 2u); }
    else { write32(GP0, 0x02000000u); write32(GP0, 0x01000000u); write32(GP0, (2u << 16) | 16u); }
    for (uint32_t i = 0; i < m; i++) sled(256);
    sled(fine);
    const uint32_t s = read32(GP1);
    *dOut = d;
    return s;
}

static void after(int kind) {
    if (kind == 'R') { for (int i = 0; i < 100000 && !(read32(GP1) & (1u << 27)); i++) {} (void)read32(GP0); }
    gpuIdle();
}

static int done(int kind, uint32_t s) { return kind == 'R' ? (s >> 27) & 1 : (s >> 26) & 1; }

/* the coarse edge at j = 0: the first k (8 apart) whose GPUSTAT reads done twice running */
static uint32_t coarse(int kind) {
    uint16_t d;
    for (uint32_t k = 0; k < 4000; k += 8) {
        int ok = 1;
        for (int r = 0; r < 2; r++) { vbl(); trial(kind, 0, k >> 8, k & 255, &d); after(kind); const uint32_t s = trial(kind, 0, k >> 8, k & 255, &d); after(kind); if (!done(kind, s)) ok = 0; }
        if (ok) return k;
    }
    return 4000;
}

static uint16_t dd[NK];
static uint8_t bb[NK];

static void row(int label, int kind, uint32_t j, int rep, uint32_t k0) {
    uint16_t d;
    const uint32_t m = k0 >> 8, f0 = k0 & 255;
    for (int i = 0; i < NK; i++) {
        if ((i & 7) == 0) { vbl(); trial(kind, j, m, f0, &d); after(kind); }   /* a frame's first: warms the code after the print / the wait */
        const uint32_t s = trial(kind, j, m, f0 + (uint32_t)i, &d);
        after(kind);
        dd[i] = d; bb[i] = (uint8_t)((s >> 26) & 7);
    }
    printf("%c j %2u r %d k0 %4u :", label, (unsigned)j, rep, (unsigned)k0);
    for (int i = 0; i < NK; i++) printf(" %u", (unsigned)dd[i]);
    printf(" | ");
    for (int i = 0; i < NK; i++) printf("%x", bb[i]);
    printf("\n");
}

int main() {
    printf("\ngpu/gpu-rdyph1\n");
    printf("GPUSTAT's ready edges by where the command starts from the hblank (in vblank, 8 trials a frame): F a fill's bit 26, f the same\n");
    printf("with the display off, R a 2 x 1 VRAM read's bit 27; d = cycles since the hblank (Timer 0), j nops, the command, k nops, one\n");
    printf("GPUSTAT read (bits 26-28 as a hex digit). D: Timer 0 on the dot clock j cycles after the edge. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m0 = read16(T0_MODE), m1 = read16(T1_MODE), m2 = read16(T2_MODE);
    write16(T1_MODE, 0x0100);
    write16(T2_MODE, 0);
    write32(GP1, 0x04000000u);
    write32(GP1, 0x08000000u | 1u);                                             /* 320 wide, 240 lines, NTSC, 15-bit */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 320u * 8u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | (256u << 10) | 16u);
    write32(GP1, 0x03000000u);                                                  /* the display on */
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    gpuIdle();

    /* D: the dot clock against the hblank edge as this code sees it */
    write16(T0_MODE, 0x0103);
    { uint16_t v[8]; for (uint32_t j = 0; j < 32; j++) {
        for (int r = 0; r < 8; r++) {
            vbl();
            for (int w = 0; w < 2; w++) { const uint16_t e = read16(T1_COUNT); while (read16(T1_COUNT) == e) {} sled(j); v[r] = read16(T0_COUNT); }
        }
        printf("D j %2u :", (unsigned)j); for (int r = 0; r < 8; r++) printf(" %u", (unsigned)v[r]); printf("\n");
    } }
    write16(T0_MODE, 0x0003);                                                   /* Timer 0: the system clock, reset by hblank */

    const int kinds[3] = { 'F', 'R', 'f' };
    for (int q = 0; q < 3; q++) {
        const int kind = kinds[q];
        write32(GP1, kind == 'f' ? 0x03000001u : 0x03000000u);
        const uint32_t ce = coarse(kind == 'f' ? 'F' : kind);
        const uint32_t k0 = ce >= 24 ? ce - 24 : 0;
        printf("K %c %u\n", kind, (unsigned)ce);
        for (int rep = 0; rep < 2; rep++) for (uint32_t j = 0; j < 32; j++) row(kind, kind == 'f' ? 'F' : kind, j, rep, k0);
    }
    write32(GP1, 0x03000000u);
    gpuIdle();
    write16(T0_MODE, m0);
    write16(T1_MODE, m1);
    write16(T2_MODE, m2);
    write32(I_STAT, ~1u);
    ExitCriticalSection();
    printf("\ngpu/gpu-rdyph1: Done.\n");
    for (;;) VSync(0);
}
