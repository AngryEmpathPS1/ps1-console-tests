/*
 * gpu/gpu-cut-fill2 - GP1(01h) over a 256 x 128 fill's first ~3,300 cycles in the displayed lines, at each display width and with the
 * display off: what the scan-out's fetches take from a fill (the GPU session, 2026-12-08; gpu-abort's FILL residue after land_fillfifo).
 *
 * WHY. land_fillfifo (gpu-cut-fill1: a 32-entry FIFO between the fill and VRAM, the VRAM side stopped by the scan-out's fetches) takes
 * gpu-abort's FILL 5,168 -> 1,200 px off the new-GPU consoles, N 0 and 64 exact - but at N 256 / 512 (2,048 / 4,096 cycles, a line and
 * two) it keeps 18-25 blocks too many: the consoles' VRAM side lost more to the scan-out than this core's windows take. gpu-abort shows a
 * 320-wide display (two refills a line here, GPU_SCAN_POS); gpu-cut-fill1 the runner's own, and its fills end inside ~260 cycles, before
 * any line's fetches add up. Which one is short - the line-start fetch, the refills, or their count by width - cannot part in one mode.
 *
 * WHAT IT DOES. A 256 x 128 area at (512,256) filled with a sentinel; the display mode set (GP1(08h): 256, 320, 512 or 640 wide, 15-bit,
 * 240 lines, the console's own video standard) or the display turned off (GP1(03h) 1: no scan-out); vertical blanking waited for, then a
 * fixed wait into the displayed lines; then, in one piece of code with the instruction cache warmed by a dry run: Timer 2 (system clock)
 * read, a 256 x 128 fill's last word stored, a delay loop of K turns, GP1(01h) stored, Timer 2 read. Printed per row: P the mode, K, t
 * (Timer 2 across them), n the pixels not the sentinel, h an FNV-1a hash of the area's 16,384 words. K 0 .. 1,600 in 20s (t ~2 a turn).
 *   OFF   the display off (the fill's own rate, no fetch)
 *   W256 W320 W512 W640   the display on at that width
 * The mode and the display's enable are put back at the end. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-cut-fill2.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define SENT 0x7C1Fu

/* cutAt(last, k): read Timer 2, store last to GP0, K turns of a two-instruction loop, store GP1(01h), read Timer 2; the difference. */
extern "C" uint32_t cutAt(uint32_t last, uint32_t k);
__asm__(
    ".section .text\n .global cutAt\n .type cutAt, @function\n .set noreorder\n .set noat\n"
    "cutAt:\n"
    " lui $t8, 0x1F80\n"
    " lui $t3, 0x0100\n"
    " lhu $t0, 0x1120($t8)\n"
    " sw $a0, 0x1810($t8)\n"
    " beqz $a1, 2f\n"
    " nop\n"
    "1:\n"
    " addiu $a1, $a1, -1\n"
    " bnez $a1, 1b\n"
    " nop\n"
    "2:\n"
    " sw $t3, 0x1814($t8)\n"
    " lhu $t1, 0x1120($t8)\n"
    " nop\n"
    " subu $v0, $t1, $t0\n"
    " jr $ra\n"
    " andi $v0, $v0, 0xFFFF\n"
    " .set at\n .set reorder\n");

static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void settle(int n) { for (volatile int i = 0; i < n; i++) {} }

/* I_STAT.0 (vertical blanking) cleared, then seen set again: blanking has just begun. Bounded (rule 1: every wait has a timeout). */
static int lastWait;
static void waitVbl() {
    write16(I_STAT, (uint16_t)~1u);
    int i = 0;
    for (; i < 2000000 && !(read16(I_STAT) & 1u); i++) {}
    lastWait = i;
}

/* GPUSTAT's display bits back as a GP1(08h) word: hres1 17-18, vres 19, vmode 20, depth 21, interlace 22, hres2 16, reverse 14. */
static uint32_t modeWord(uint32_t st) {
    return ((st >> 17) & 3u) | (((st >> 19) & 1u) << 2) | (((st >> 20) & 1u) << 3) | (((st >> 21) & 1u) << 4) |
           (((st >> 22) & 1u) << 5) | (((st >> 16) & 1u) << 6) | (((st >> 14) & 1u) << 7);
}

static void prep() {
    write32(GP1, 0x01000000u); settle(100); gpuIdle();
    write32(GP0, 0xE1000000u | (1u << 10));                       /* drawing to the display allowed, no dither */
    write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    write32(GP0, 0x02FF00FFu); write32(GP0, (256u << 16) | 512u); write32(GP0, (128u << 16) | 256u);   /* the area: sentinel magenta */
    gpuIdle();
}
static void readArea(uint32_t *n, uint32_t *h) {
    settle(20000); gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, (256u << 16) | 512u); write32(GP0, (128u << 16) | 256u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t c = 0, f = 2166136261u;
    for (int j = 0; j < 256 * 128 / 2; j++) {
        const uint32_t v = read32(GP0);
        if ((v & 0x7FFF) != SENT) c++;
        if (((v >> 16) & 0x7FFF) != SENT) c++;
        f = (f ^ v) * 16777619u;
    }
    *n = c; *h = f;
}

enum { OFF, W256, W320, W512, W640, NP };
static const char *NAMES[NP] = { "OFF", "W256", "W320", "W512", "W640" };
static const uint32_t HRES[NP] = { 1u, 0u, 1u, 2u, 3u };   /* GP1(08h) bits 0-1 (OFF keeps 320) */
static uint32_t base;   /* the console's own mode word, the width, depth, lines and interlace cleared */
static void setMode(int p) {
    write32(GP1, 0x08000000u | base | HRES[p]);
    write32(GP1, 0x03000000u | (p == OFF ? 1u : 0u));
}
/* the fill's words but its last (green); returns the last */
static uint32_t sendButLast() { write32(GP0, 0x0200FF00u); write32(GP0, (256u << 16) | 512u); return (128u << 16) | 256u; }
static void place() { waitVbl(); settle(6000); }   /* into the displayed lines */

int main() {
    printf("\ngpu/gpu-cut-fill2\n");
    printf("R P K t n h: GP1(01h) K loop turns after a 256 x 128 fill's last word; t Timer 2 (system clock) across them; n pixels kept of\n");
    printf("the 256 x 128 area at (512,256), h its FNV-1a. OFF the display off; W256 .. W640 on at that width. No assertions.\n\n");
    EnterCriticalSection();
    const uint32_t st0 = read32(GP1), mode0 = modeWord(st0);
    base = mode0 & ~(0x43u | 0x04u | 0x10u | 0x20u);   /* width (bits 0-1, 6), 240 lines, 15-bit, no interlace; the standard kept */
    printf("M %08x %02x\n\n", (unsigned)st0, (unsigned)mode0);
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);   /* system clock, free running */
    for (int p = 0; p < NP; p++) {
        setMode(p);
        for (int k = 0; k <= 1600; k += 20) {
            place();
            prep();
            cutAt(0, k);   /* the dry run: GP0(00h), the same loop, GP1(01h) - the instruction cache warmed */
            gpuIdle(); settle(200);
            const uint32_t last = sendButLast();
            const uint32_t t = cutAt(last, k);
            uint32_t n, h;
            readArea(&n, &h);
            printf("R %s %d %u %u %08x\n", NAMES[p], k, (unsigned)t, (unsigned)n, (unsigned)h);
        }
        uint32_t n, h;   /* the control: the fill whole */
        place(); prep(); { const uint32_t last = sendButLast(); write32(GP0, last); } readArea(&n, &h);
        printf("R %s whole - %u %08x\nW %s %d\n\n", NAMES[p], (unsigned)n, (unsigned)h, NAMES[p], lastWait);
    }
    gpuIdle();
    write32(GP1, 0x08000000u | mode0);
    write32(GP1, 0x03000000u | ((st0 >> 23) & 1u));
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("gpu/gpu-cut-fill2: Done.\n");
    for (;;) VSync(0);
}
