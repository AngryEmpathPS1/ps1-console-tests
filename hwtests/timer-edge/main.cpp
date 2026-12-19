/*
 * timers/timer-edge - two edges of the 16-bit timer that no console log pinned (2026-12-19, the tooling session, for clock-map's owed
 * "two timer hwtests", from the mutation run's survivors timer-ffff-irq-bit and timer-wrap-phase, experiments/mutants/).
 *
 * WHY. src/psx.js's timer has a branch for a counter ABOVE its target ("a counter above its target runs to FFFFh first", M206, measured
 * by nocash's DIAG at ORIGIN 8000h): it counts up, wraps, sets MODE bit 12 and takes the overflow IRQ, and only then starts a lap to the
 * target. Two things in it were never read off a console:
 *   (1) WHICH MODE BIT RAISES THE WRAP'S IRQ. The core uses bit 5 (IRQ at FFFFh). A core that used bit 4 (IRQ at target) instead
 *       passes every gate: no value test ran a wrap with ONLY bit 5 set.
 *   (2) WHERE "ABOVE THE TARGET" BEGINS. The core's test is phase >= T+2 on the system clock (a lap there is T+2 counts) and phase >= T+1
 *       on a slower clock. A counter written to exactly the first value above (T+2 / T+1) either runs on to FFFFh or is taken for the
 *       lap's last value and reset at once; the core does the first, the mutant `phase > ...` the second, and no gate notices.
 *
 * WHAT IT DOES. Timer 2, interrupts off (I_MASK 0), Timer 1 free-running on the system clock as the ruler for the waits.
 *   ABOVE   MODE = reset at target (08h) on the system clock or at /8 (0208h), target T = 1000h, then the COUNTER written (a MODE write
 *           zeroes it): at T-1, T, T+1, T+2, T+3, T+8. Wait about 2T counts, read the counter and MODE. The row says RUNS-ON when the
 *           counter is above where it was written (it went on towards FFFFh), RESET when it is below (it reached a target and restarted).
 *           MODE is printed raw (bit 11 target reached, bit 12 FFFFh reached).
 *   WRAP    counter written FFF0h with the target at 0100h, MODE = 0020h (IRQ at FFFFh only), 0010h (IRQ at target only: the wrap must NOT
 *           raise the IRQ yet), 0030h (both), 0000h (neither), and the same four with reset at target (+08h), where the counter is above
 *           its target and takes the M206 branch; a few cycles after the wrap, I_STAT bit 6 and MODE bit 12 are read; and at /8.
 *           I_STAT is cleared before each row.
 *
 * READ IT LIKE THIS. The lines tagged `=>` are the classifications (RUNS-ON / RESET, IRQ yes / no) that a gate compares across consoles;
 * the raw counter values around them move by a few counts with the code's own timing. No assertions.
 *
 * THE RULE (hwtests/README.md): run here first (node tools/hwrunner.js timer-edge --emu --lock, ~25 s): on this core at v0.377.504 sys RUNS-ON from T+2
 * and /8 from T+1; the free-run wraps and the reset-at-target wraps both raise the IRQ with bit 5 only and not with bit 4 only. The two mutants
 * (experiments/mutants/timer-wrap-phase.txt, timer-ffff-irq-bit.txt) each change a row.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT   0x1F801070u
#define I_MASK   0x1F801074u
#define T1_COUNT 0x1F801110u
#define T1_MODE  0x1F801114u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define T2_TGT   0x1F801128u
#define I_TMR2   0x0040u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T1_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

/* a counter written at `start` above or at the target T */
static void above(const char* clock, uint16_t clockBits, uint32_t perTick, uint16_t T, uint16_t start) {
    write16(T2_MODE, clockBits | 0x0008u);          /* reset at target; the MODE write zeroes the counter */
    write16(T2_TGT, T);
    write16(T2_COUNT, start);
    idle(2u * T * perTick);
    const uint16_t c = read16(T2_COUNT), m = read16(T2_MODE);
    printf("=> %s T=%04x written %04x: count %04x mode %04x  %s\n", clock, T, start, c, m, c > start ? "RUNS-ON" : "RESET");
}

/* a counter written just under FFFFh, the target far below, one MODE value */
static void wrap(const char* clock, uint16_t clockBits, uint32_t perTick, uint16_t mode) {
    write32(I_STAT, ~I_TMR2);
    write16(T2_MODE, clockBits | mode);
    write16(T2_TGT, 0x0100);
    write16(T2_COUNT, 0xFFF0);
    idle(0x30u * perTick);                          /* the wrap is 16 counts away; the target 0x100 counts after it */
    const uint32_t s = read32(I_STAT) & I_TMR2;
    const uint16_t c = read16(T2_COUNT), m = read16(T2_MODE);
    printf("=> %s mode %04x wrap: count %04x mode-read %04x  IRQ %s\n", clock, mode, c, m, s ? "yes" : "no");
}

int main() {
    printf("\ntimers/timer-edge\n");
    printf("a counter written above its target, and which MODE bit raises the wrap's IRQ. No assertions.\n");
    EnterCriticalSection();
    const uint16_t m1 = read16(T1_MODE), m2 = read16(T2_MODE);
    const uint32_t mask = read32(I_MASK);
    write32(I_MASK, 0);
    write16(T1_MODE, 0);
    lastT = read16(T1_COUNT); clk = 0;

    printf("\nABOVE (T = 1000h, reset at target)\n");
    static const int16_t D[] = { -1, 0, 1, 2, 3, 8 };
    for (int i = 0; i < 6; i++) above("sys", 0x0000u, 1, 0x1000, (uint16_t)(0x1000 + D[i]));
    for (int i = 0; i < 6; i++) above("/8 ", 0x0200u, 8, 0x1000, (uint16_t)(0x1000 + D[i]));

    printf("\nWRAP (written FFF0h, target 0100h)\n");
    static const uint16_t M[] = { 0x0020, 0x0010, 0x0030, 0x0000, 0x0028, 0x0018, 0x0038, 0x0008 };   /* the last four with reset at target: the counter is above it */
    for (int i = 0; i < 8; i++) wrap("sys", 0x0000u, 1, M[i]);
    for (int i = 0; i < 8; i++) wrap("/8 ", 0x0200u, 8, M[i]);

    write16(T2_MODE, m2); write16(T1_MODE, m1);
    write32(I_STAT, ~I_TMR2);
    write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ntimers/timer-edge: Done.\n");
    for (;;) VSync(0);
}
