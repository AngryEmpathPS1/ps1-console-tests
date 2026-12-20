/*
 * gpu/gpu-stat-field1 - GPUSTAT bit 13 (the interlace field) and bit 31 (even / odd line) read across frames, in 240p and in 480i
 * (2026-12-20, the tooling session; main's ask after the mutation batch 4 survivor).
 *
 * WHY. The mutant experiments/mutants/gpu-stat-odd-line-bit13.txt makes GPUSTAT bit 13 follow the field instead of its inverse
 * (`this.field ^ 1` -> `this.field`, src/psx.js, "interlace ? field ^ 1 : 1") and every gate stayed green: no program reads bit 13
 * while the display is interlaced. psx-spx: bit 13 "Interlace Field (or, always 1 when GP1(08h).5=0)"; bit 31 "Drawing even/odd
 * lines in interlace mode (0=Even or Vblank, 1=Odd)". The core says: the old GPU (SCPH-1000 / 1001 early) reads bit 13 as 0 always,
 * a new GPU reads the field's inverse in an interlaced mode and 1 otherwise. Asked of a console.
 *
 * WHAT IT DOES. For each display mode GP1(08h) = m (display enabled, GP1(03h) = 0): 3 frames to settle, then 6 frames, each started
 * at the I_STAT VBlank bit (polled, interrupts off; the bit is acknowledged), Timer 2 (sysclk/8) cleared there. Per frame GPUSTAT is read
 * three times: v1 at 2,500 ticks (20,000 cycles: inside the VBlank), m at 18,000 ticks (mid-frame) and e at 48,000 ticks (late
 * in the frame; a frame is 70-85,000 ticks). Also v0, the first read after the edge (a few cycles; it may fall either side of the
 * field flip, so it is printed on its own line type that a gate does not keep).
 *   "FIELD <mode> f<k> v1=<b13> m=<b13> e=<b13>"     bit 13 at the three points
 *   "VBL <mode> f<k> v1=<b31>"                       bit 31 inside the VBlank (a flipping bit mid-frame is not printed)
 *   "EDGE <mode> f<k> v0=<b13><b31>"                 the first read after the edge (not for a gate)
 *   "FLIP <mode> f<k> from=<b13> after=<ticks>"      a second pass (I480, I480W): Timer 2 ticks (8 cycles) from the edge to bit 13 changing
 * Modes: P240 08h=01h (320 x 240, no interlace), I480 25h (320 x 480 interlaced), I240 21h (interlaced, 240 lines), P480 05h
 * (480 lines, no interlace), I480W 27h (640 x 480 interlaced).
 * No assertions - compare against your emulator. THE RULE: `node tools/hwrunner.js gpu-stat-field1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP1R    (*(volatile uint32_t*)0x1F801814)
#define GPUSTAT (*(volatile uint32_t*)0x1F801814)
#define ISTAT   (*(volatile uint32_t*)0x1F801070)
#define T2_COUNT (*(volatile uint32_t*)0x1F801120)
#define T2_MODE  (*(volatile uint32_t*)0x1F801124)

static int waitVblank() {
    for (int i = 0; i < 6000000; i++) if (ISTAT & 1u) { ISTAT = ~1u; T2_COUNT = 0; return 1; }
    return 0;
}
static void waitTicks(uint32_t t) { while ((T2_COUNT & 0xFFFFu) < t) {} }
static uint32_t b13(uint32_t s) { return (s >> 13) & 1u; }

int main() {
    printf("\ngpu/gpu-stat-field1\n");
    printf("GPUSTAT bit 13 (field) and bit 31 under GP1(08h) = 01h / 25h / 21h / 05h / 27h, per frame at VBlank + 2.5k, 18k, 48k Timer 2 ticks of 8 cycles\n\n");
    EnterCriticalSection();
    T2_MODE = 0x0200;                                      /* free running, sysclk / 8 */
    GP1R = 0x03000000u;                                    /* display on */
    static const uint32_t modes[5] = { 0x01, 0x25, 0x21, 0x05, 0x27 };
    static const char* names[5] = { "P240", "I480", "I240", "P480", "I480W" };
    for (int k = 0; k < 5; k++) {
        GP1R = 0x08000000u | modes[k];
        for (int s = 0; s < 3; s++) waitVblank();
        for (int f = 0; f < 6; f++) {
            if (!waitVblank()) { printf("TIMEOUT %s f%d\n", names[k], f); break; }
            const uint32_t v0 = GPUSTAT;
            waitTicks(2500);  const uint32_t v1 = GPUSTAT;
            waitTicks(18000); const uint32_t m = GPUSTAT;
            waitTicks(48000); const uint32_t e = GPUSTAT;
            printf("EDGE %s f%d v0=%u%u\n", names[k], f, (unsigned)b13(v0), (unsigned)(v0 >> 31));
            printf("FIELD %s f%d v1=%u m=%u e=%u\n", names[k], f, (unsigned)b13(v1), (unsigned)b13(m), (unsigned)b13(e));
            printf("VBL %s f%d v1=%u\n", names[k], f, (unsigned)(v1 >> 31));
        }
    }
    for (int k = 1; k < 5; k += 3) {                       /* WHERE the field flips: bit 13 polled from the VBlank edge until it changes */
        GP1R = 0x08000000u | modes[k];
        for (int s = 0; s < 3; s++) waitVblank();
        for (int f = 0; f < 6; f++) {
            if (!waitVblank()) { printf("TIMEOUT %s f%d\n", names[k], f); break; }
            const uint32_t b0 = b13(GPUSTAT); uint32_t t = 0; int hit = 0;
            while ((t = T2_COUNT & 0xFFFFu) < 60000) if (b13(GPUSTAT) != b0) { hit = 1; break; }
            if (hit) printf("FLIP %s f%d from=%u after=%u ticks\n", names[k], f, (unsigned)b0, (unsigned)t);
            else printf("FLIP %s f%d from=%u none\n", names[k], f, (unsigned)b0);
        }
    }
    GP1R = 0x08000001u;
    printf("gpu/gpu-stat-field1: Done.\n");
    for (;;) {}
}
