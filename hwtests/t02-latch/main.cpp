/*
 * timer/t02-latch - do Timer 0 on the dot clock and Timer 2 on the system clock / 8 take the sync bits of a MODE write only at an edge of their own clock, as the old CPU's Timer 1 does on hblanks?
 * (2026-12-25, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/t1-latch: on the SCPH-1000 and both 1001s Timer 1 takes the bits when the edge of its selected clock falls into a window of 2 cycles in the write. If that is how the timers are built, the
 * other two do it too, and a write at a place of chance is taken as often as 2 cycles go into the clock's period: once in four on clock / 8, more often the faster the dots.
 *
 * WHAT. 3,000 writes a row at places of chance: the timer goes from the system clock to FROM, runs there a while, and TO is written. The count some time later tells which sync setting holds. Printed: how many of
 * the writes took the new bits. Timer 0 at five widths; Timer 1 on the system clock gives the time.
 * EVERY WAIT HAS A LIMIT. No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T0C 0x1F801100u
#define T0M 0x1F801104u
#define T1C 0x1F801110u
#define T1M 0x1F801114u
#define T2C 0x1F801120u
#define T2M 0x1F801124u
#define GP1 0x1F801814u
#define N 3000

static int lost; static uint32_t rnd = 1;
static void wait(uint16_t c) { const uint16_t t = read16(T1C); for (int i = 0; i < 8000; i++) if ((uint16_t)(read16(T1C) - t) >= c) return; lost++; }
/* a delay of chance, to the cycle: 0 to 15 single nops behind a loop of chance */
static void chance() {
    rnd = rnd * 1103515245u + 12345u; const uint32_t n = (rnd >> 16) & 15; wait(40 + ((rnd >> 20) & 63));
    switch (n) { case 15: __asm__ volatile("nop"); case 14: __asm__ volatile("nop"); case 13: __asm__ volatile("nop"); case 12: __asm__ volatile("nop"); case 11: __asm__ volatile("nop"); case 10: __asm__ volatile("nop");
        case 9: __asm__ volatile("nop"); case 8: __asm__ volatile("nop"); case 7: __asm__ volatile("nop"); case 6: __asm__ volatile("nop"); case 5: __asm__ volatile("nop"); case 4: __asm__ volatile("nop");
        case 3: __asm__ volatile("nop"); case 2: __asm__ volatile("nop"); case 1: __asm__ volatile("nop"); default: break; }
}
/* Timer 0, sync mode 2: it counts in the hblank only, from 0, so three lines on it is under a line's worth; free it is far over. Timer 2, sync mode 0: it stands. */
static int row(int t, uint16_t from, uint16_t to, uint16_t later, uint16_t under) {
    const uint32_t c = t ? T2C : T0C, m = t ? T2M : T0M; int taken = 0;
    for (int i = 0; i < N; i++) {
        write16(m, 0); wait(20); write16(m, 0); wait(20); write16(m, from); chance(); write16(m, to); wait(later);
        const bool small = read16(c) < under; if ((to & 1) ? small : !small) taken++;
    }
    return taken;
}

int main() {
    printf("\ntimer/t02-latch\nMODE writes at places of chance: how many of %d took their sync bits. No assertions.\n", N);
    write32(GP1, 0x10000007u); printf("  GP1(10h:07h) %08x  GPUSTAT %08x\n", (unsigned)read32(0x1F801810u), (unsigned)read32(GP1));
    EnterCriticalSection();
    const uint16_t m0 = read16(T0M), m1 = read16(T1M), m2 = read16(T2M); write16(T1M, 0); write16(T1M, 0);
    static const struct { uint8_t gp; uint16_t w; uint8_t div; } W[5] = { { 0, 256, 10 }, { 1, 320, 8 }, { 0x40, 368, 7 }, { 2, 512, 5 }, { 3, 640, 4 } };
    for (int k = 0; k < 5; k++) {
        write32(GP1, 0x08000000u | W[k].gp); wait(60000);
        const uint16_t dots = (uint16_t)(3400 / W[k].div + 200);   /* a line is 3,413 video clocks */
        const int a = row(0, 0x0100, 0x0105, 6700, dots), b = row(0, 0x0105, 0x0100, 6700, dots), c = row(0, 0x0100, 0x0005, 6700, 2300), d = row(0, 0x0105, 0x0000, 6700, 2300), e = row(0, 0x0000, 0x0105, 6700, dots);
        printf("  Timer 0, %d wide (a dot is %d video clocks): 0105 over 0100 %4d, 0100 over 0105 %4d, 0005 over 0100 %4d, 0000 over 0105 %4d, 0105 over 0000 %4d\n", W[k].w, W[k].div, a, b, c, d, e);
    }
    write32(GP1, 0x08000001u);
    { const int a = row(1, 0x0200, 0x0201, 200, 8), b = row(1, 0x0201, 0x0200, 200, 8), c = row(1, 0x0200, 0x0001, 200, 40), d = row(1, 0x0201, 0x0000, 200, 40), e = row(1, 0x0000, 0x0201, 200, 8);
      printf("  Timer 2, clock / 8: 0201 over 0200 %4d, 0200 over 0201 %4d, 0001 over 0200 %4d, 0000 over 0201 %4d, 0201 over 0000 %4d\n", a, b, c, d, e); }
    write16(T0M, m0); write16(T1M, m1); write16(T2M, m2);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t02-latch: Done.\n");
    for (;;) VSync(0);
}
