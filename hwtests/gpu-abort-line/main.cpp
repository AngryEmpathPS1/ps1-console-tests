/*
 * gpu/gpu-abort-line - GP1(01h) while a LINE is still drawing: how much of it reaches VRAM (the GPU session, 2026-12-07; the SCPH-7001
 * scoreboard's GP1(01h) cluster).
 *
 * WHY. The console fuzzer's shrinks of r2's 900005-105 (a DMA-fed gouraud line, a branch, GP1(01h)) and 900008-102 (a DMA-fed polyline,
 * GP1(10h), GP1(01h)) on the SCPH-7001: the console has none of the line, this core all of it. gpu-abort measured where a reset stops a fill,
 * a rectangle and a triangle (GP1_CUT, land_gp1cut); lines were not in it, and this core never takes a line back.
 *
 * WHAT IT DOES. gpu-abort's frame, unchanged: GP1(01h) N cycles after a primitive's last word (Timer 2, system clock / 8), the 256x256 area at
 * (512,256) read back and its non-sentinel pixels counted. The primitives:
 *   LINE   GP0(40h) flat line (512,256) - (767,511), the diagonal: 256 px whole
 *   GLINE  GP0(50h) gouraud line, the same ends
 *   PLINE  GP0(48h) flat polyline (512,256) (767,256) (512,383) (767,511), then 55555555h: its last word the terminator
 *   HLINE  GP0(40h) flat line (512,300) - (767,300): 256 px whole, one row
 * N 0 .. 2,048 (finer than gpu-abort's: a line is short), 400,000 and none (the controls: whole). No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-abort-line.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <psxgpu.h>

#define GP0R    (*(volatile uint32_t*)0x1F801810)
#define GPUREADR (*(volatile uint32_t*)0x1F801810)
#define GPUSTAT (*(volatile uint32_t*)0x1F801814)
#define GP1R    (*(volatile uint32_t*)0x1F801814)
#define T2VAL   (*(volatile uint16_t*)0x1F801120)
#define T2MODE  (*(volatile uint16_t*)0x1F801124)

#define AX 512
#define AY 256
#define AW 256
#define AH 256
#define SENTINEL 0x7C1Fu        /* magenta, r31 g0 b31, mask bit clear */

static uint32_t bits(uint32_t s) { return ((s >> 26) & 1) * 100 + ((s >> 27) & 1) * 10 + ((s >> 28) & 1); }

static void waitIdle() {
    for (int guard = 0; guard < 2000000; guard++) if (GPUSTAT & (1u << 26)) return;
}

static void settle(int n) { for (volatile int i = 0; i < n; i++) { } }

/* The whole VRAM drawable, offset 0, no dither, no mask. */
static void setupEnv() {
    GP0R = 0xE1000000 | (1u << 10);                 /* draw mode: drawing to display area allowed, no dither */
    GP0R = 0xE3000000;                              /* area top-left 0,0 */
    GP0R = 0xE4000000 | (511u << 10) | 1023u;       /* area bottom-right 1023,511 */
    GP0R = 0xE5000000;                              /* offset 0,0 */
    GP0R = 0xE6000000;                              /* mask: neither set nor check */
    waitIdle();
}

static void clearArea() {
    GP1R = 0x01000000;
    settle(100);
    /* GP0(02h) colour is 24-bit BGR; sentinel magenta = r 255, g 0, b 255 */
    GP0R = 0x02FF00FF;
    GP0R = ((uint32_t)AY << 16) | AX;
    GP0R = ((uint32_t)AH << 16) | AW;
    waitIdle();
}

enum Prim { P_LINE, P_GLINE, P_PLINE, P_HLINE };
static const char* NAMES[] = { "LINE ", "GLINE", "PLINE", "HLINE" };

/* Everything but the primitive's LAST word; the caller writes that and starts the timer. */
static uint32_t sendPrimButLast(Prim p) {
    switch (p) {
        case P_LINE:  GP0R = 0x4000FF00; GP0R = ((uint32_t)AY << 16) | AX;                    return ((uint32_t)(AY + AH - 1) << 16) | (AX + AW - 1);
        case P_GLINE: GP0R = 0x500000FF; GP0R = ((uint32_t)AY << 16) | AX; GP0R = 0x00FF0000; return ((uint32_t)(AY + AH - 1) << 16) | (AX + AW - 1);
        case P_PLINE: GP0R = 0x4800FF00; GP0R = ((uint32_t)AY << 16) | AX; GP0R = ((uint32_t)AY << 16) | (AX + AW - 1);
                      GP0R = ((uint32_t)(AY + 127) << 16) | AX; GP0R = ((uint32_t)(AY + AH - 1) << 16) | (AX + AW - 1); return 0x55555555u;
        case P_HLINE: GP0R = 0x4000FF00; GP0R = ((uint32_t)(AY + 44) << 16) | AX;              return ((uint32_t)(AY + 44) << 16) | (AX + AW - 1);
    }
    return 0;
}

struct Readback { uint32_t pixels, fullRows, firstRow, lastRow, partialRow, partialPx, firstCol, lastCol; };

static Readback readArea() {
    Readback r = { 0, 0, 0xFFFF, 0, 0xFFFF, 0, 0xFFFF, 0 };
    GP1R = 0x04000003;                              /* DMA direction VRAM->CPU (for GPUSTAT.27 only; read by CPU) */
    for (uint32_t y = 0; y < AH; y++) {
        waitIdle();
        GP0R = 0xC0000000;
        GP0R = ((AY + y) << 16) | AX;
        GP0R = (1u << 16) | AW;
        for (int guard = 0; guard < 100000 && !(GPUSTAT & (1u << 27)); guard++) { }
        uint32_t n = 0;
        for (uint32_t x = 0; x < AW; x += 2) {
            uint32_t w = GPUREADR;
            uint32_t a = w & 0xFFFF, b = w >> 16;
            if ((a & 0x7FFF) != SENTINEL) { n++; if (x < r.firstCol) r.firstCol = x; if (x > r.lastCol || r.lastCol == 0) r.lastCol = x; }
            if ((b & 0x7FFF) != SENTINEL) { n++; if (x + 1 < r.firstCol) r.firstCol = x + 1; if (x + 1 > r.lastCol) r.lastCol = x + 1; }
        }
        r.pixels += n;
        if (n) { if (y < r.firstRow) r.firstRow = y; r.lastRow = y; }
        if (n == AW) r.fullRows++;
        else if (n && r.partialRow == 0xFFFF) { r.partialRow = y; r.partialPx = n; }
    }
    GP1R = 0x04000000;
    return r;
}

static void runCase(Prim p, int32_t n) {
    setupEnv();
    clearArea();
    uint32_t last = sendPrimButLast(p);
    T2MODE = 2u << 8;                               /* clock source: system clock / 8, free running */
    GP0R = last;                                    /* the primitive starts */
    T2VAL = 0;
    uint32_t s0 = 0, readyAt = 0;
    if (n >= 0) {
        const uint32_t target = (uint32_t)n / 8;
        while (T2VAL < target) { }
        GP1R = 0x01000000;                          /* GP1(01h) */
        uint32_t t0 = T2VAL;
        s0 = GPUSTAT;
        uint32_t t = t0;
        for (int guard = 0; guard < 400000; guard++) { if (GPUSTAT & (1u << 26)) { t = T2VAL; break; } }
        readyAt = (t - t0) * 8;
    }
    waitIdle();
    settle(20000);
    Readback r = readArea();
    if (n >= 0) printf("  %s N %6ld", NAMES[p], (long)n);
    else        printf("  %s N   none", NAMES[p]);
    printf(" | px %5lu  rows %3lu..%3lu (%3lu whole)", (unsigned long)r.pixels,
           (unsigned long)(r.firstRow == 0xFFFF ? 0 : r.firstRow), (unsigned long)r.lastRow, (unsigned long)r.fullRows);
    if (r.partialRow != 0xFFFF) printf("  first part-row %3lu: %3lu px", (unsigned long)r.partialRow, (unsigned long)r.partialPx);
    if (n >= 0) printf(" | after reset %03lu, ready +%lu", (unsigned long)bits(s0), (unsigned long)readyAt);
    printf("\n");
}

int main() {
    initVideo(320, 240);
    printf("\ngpu/gpu-abort-line\n");
    printf("GP1(01h) N cycles after a primitive's last word; the 256x256 area at (512,256) read back.\n");
    printf("px = pixels drawn; rows = first..last drawn row; bits 26/27/28 right after the reset; ready = cycles until GPUSTAT.26.\n");
    printf("LINE/GLINE: the diagonal (512,256)-(767,511); PLINE three segments; HLINE one row of 256. No assertions.\n\n");
    EnterCriticalSection();
    static const int32_t DELAYS[] = { 0, 16, 32, 48, 64, 96, 128, 160, 192, 256, 320, 384, 512, 768, 1024, 2048, 400000, -1 };
    for (int p = P_LINE; p <= P_HLINE; p++) {
        for (unsigned i = 0; i < sizeof(DELAYS) / sizeof(DELAYS[0]); i++) runCase((Prim)p, DELAYS[i]);
        printf("\n");
    }
    ExitCriticalSection();
    printf("Done.\n");
    for (;;) VSync(0);
}
