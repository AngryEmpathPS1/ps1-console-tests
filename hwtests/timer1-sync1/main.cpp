/*
 * timer/timer1-sync1 - TIMER 1'S FOUR SYNC MODES AGAINST THE VBLANK (2026-12-20, the tooling session; main's ask after mutation batch 4:
 * the mutant timer-t1-sync2-pause-inverted - Timer 1 sync mode 2 paused INSIDE the VBlank and ran outside - was killed by the `state` gate
 * alone: no gate reads a synchronised Timer 1 at a known place in the frame).
 *
 * psx-spx, Timer 1 (bit 0 = sync enable, bits 1-2 = mode): 0 pause during VBlank, 1 reset at VBlank, 2 reset at VBlank and pause OUTSIDE it,
 * 3 pause until the first VBlank, then run free. The core: src/psx.js Timers, "case 2: counter = phase = 0; paused = !entering".
 *
 * WHAT IT DOES. Timer 1 at the system clock (source 0), mode m = 0..3 written with bit 0 set; Timer 2 at sysclk/8 is the stopwatch. For three
 * frames per mode, at each I_STAT VBlank edge (polled, interrupts off, the bit acknowledged) Timer 2 is cleared and Timer 1 is read at
 *   s0 right after the edge, s1 at 1,000 ticks (8,000 cycles: inside the VBlank), s2 at 2,500 (20,000: inside), s3 at 18,000 (144,000: in
 *   the picture), s4 at 19,000 (152,000: in the picture).
 *   "T1SYNC <m> f<k> in=<R|P> out=<R|P>"    in: did Timer 1 advance from s1 to s2 (R: by more than half the 12,000 cycles; P: by under 100);
 *                                           out: the same from s3 to s4 (8,000 cycles); '?' when neither
 *   "T1RAW <m> f<k> <s0> <s1> <s2> <s3> <s4>"   the values (not for a gate: they carry the edge's few cycles)
 * Modes 0 and 3 do not reset the counter at the edge; mode 1 and 2 do (s0 near 0).
 * THE RULE: `node tools/hwrunner.js timer1-sync1 --emu --lock` first. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define ISTAT    (*(volatile uint32_t*)0x1F801070)
#define T1_COUNT (*(volatile uint32_t*)0x1F801110)
#define T1_MODE  (*(volatile uint32_t*)0x1F801114)
#define T2_COUNT (*(volatile uint32_t*)0x1F801120)
#define T2_MODE  (*(volatile uint32_t*)0x1F801124)

static int waitVblank() {
    for (int i = 0; i < 6000000; i++) if (ISTAT & 1u) { ISTAT = ~1u; T2_COUNT = 0; return 1; }
    return 0;
}
static void waitTicks(uint32_t t) { while ((T2_COUNT & 0xFFFFu) < t) {} }
static char cls(uint32_t a, uint32_t b, uint32_t span) {
    const uint32_t d = (b - a) & 0xFFFFu;
    return d * 2 > span ? 'R' : (d < 100 ? 'P' : '?');
}

int main() {
    printf("\ntimer/timer1-sync1\n");
    printf("Timer 1 (sysclk) in sync modes 0-3, read inside the VBlank and in the picture, three frames each.\n\n");
    EnterCriticalSection();
    T2_MODE = 0x0200;
    for (uint32_t m = 0; m < 4; m++) {
        T1_MODE = 0x0001u | (m << 1);
        for (int s = 0; s < 2; s++) waitVblank();
        for (int f = 0; f < 3; f++) {
            if (!waitVblank()) { printf("TIMEOUT %u f%d\n", (unsigned)m, f); break; }
            const uint32_t s0 = T1_COUNT & 0xFFFFu;
            waitTicks(1000);  const uint32_t s1 = T1_COUNT & 0xFFFFu;
            waitTicks(2500);  const uint32_t s2 = T1_COUNT & 0xFFFFu;
            waitTicks(18000); const uint32_t s3 = T1_COUNT & 0xFFFFu;
            waitTicks(19000); const uint32_t s4 = T1_COUNT & 0xFFFFu;
            printf("T1SYNC %u f%d in=%c out=%c\n", (unsigned)m, f, cls(s1, s2, 12000), cls(s3, s4, 8000));
            printf("T1RAW %u f%d %u %u %u %u %u\n", (unsigned)m, f, (unsigned)s0, (unsigned)s1, (unsigned)s2, (unsigned)s3, (unsigned)s4);
        }
    }
    T1_MODE = 0;
    ExitCriticalSection();
    printf("timer/timer1-sync1: Done.\n");
    for (;;) VSync(0);
}
