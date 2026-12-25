/*
 * timers/timer-tgt2 - two writes a running timer takes that no console log has (2026-12-24, zero-reach; experiments/readthrough/L.md 3 and 4)
 *
 * WHY. Read in src/psx.js, not seen on a console:
 *   (3) A counter put ABOVE its target runs to FFFFh first (M206). The core keeps that as a flag set at the COUNTER write. If TARGET is then raised above the count, the flag stays: the first
 *       IRQ comes right, the next one only after a whole lap to FFFFh, with MODE bit 12 set. timer-edge writes MODE, TARGET, COUNT, so it never asks.
 *   (4) The reset at the target is carried out a few cycles after the tick. A COUNTER write that comes in between, or before the timer is next looked at, does not cancel it in the core: the value
 *       written is lost and the counter reads 0. The tests we have write 0 there, which hides it.
 *
 * WHAT IT DOES. Interrupts off in the CPU, I_STAT polled, the other timer free on the system clock as the ruler; every wait is bounded.
 *   ORDER  Timer 2, MODE = 58h (reset and IRQ at target, repeat) with target 100h, then COUNT 1000h and TARGET 2000h in one order or the other; five IRQs, the cycles from the last write to the first and
 *          between them, then MODE. On the system clock and at /8, with I_MASK's timer bit 0 and 1 (the CPU's interrupt enable off throughout: nothing is taken): this core looks at the timer at its
 *          target only when the bit is set, and only then shows the fault.
 *   KEEP   Timer 1 on hblanks, MODE = 158h, target 4; wait for its IRQ, then d cycles, write COUNT = 1234h, read it at once and once more 3 hblanks on. d = 0, 40, 400, 1500 (an hblank is ~2,150).
 *          Then the same with Timer 2 at /8, target 100h, d = 0 to 7 no-ops behind the poll.
 *   KEPT = the counter reads 1234h or a few more; LOST = it reads less than 100h. The `=>` lines are what a gate compares; the raw numbers move by the loop. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT   0x1F801070u
#define I_MASK   0x1F801074u
#define TB(n)    (0x1F801100u + 16u * (n))
#define COUNT(n) (TB(n) + 0u)
#define MODE(n)  (TB(n) + 4u)
#define TGT(n)   (TB(n) + 8u)
#define IRQ(n)   (0x10u << (n))

static int ruler; static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(COUNT(ruler)); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void useRuler(int n) { ruler = n; write16(MODE(n), 0); lastT = read16(COUNT(n)); clk = 0; }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }
/* the cycles until timer n's IRQ, or 0 when it did not come within `lim` */
static uint32_t waitIrq(int n, uint32_t t0, uint32_t lim) {
    for (;;) { const uint32_t t = now(); if (read32(I_STAT) & IRQ(n)) { write32(I_STAT, ~IRQ(n)); return t; } if (t - t0 > lim) return 0; }
}

static void order(const char* clock, uint16_t clockBits, uint32_t perTick, int countFirst, int masked) {
    uint32_t at[6]; int k;
    write32(I_MASK, masked ? IRQ(2) : 0);           /* the CPU's own interrupt enable stays off: nothing is taken either way */
    write16(MODE(2), clockBits | 0x0058u); write16(TGT(2), 0x0100);
    if (countFirst) { write16(COUNT(2), 0x1000); write16(TGT(2), 0x2000); } else { write16(TGT(2), 0x2000); write16(COUNT(2), 0x1000); }
    write32(I_STAT, ~IRQ(2));
    at[0] = now();
    for (k = 1; k < 6; k++) { at[k] = waitIrq(2, at[k - 1], 0x18000u * perTick); if (!at[k]) break; }
    const uint16_t m = read16(MODE(2));
    write32(I_MASK, 0);
    printf("=> ORDER %s mask %d %s:", clock, masked, countFirst ? "COUNT, TARGET" : "TARGET, COUNT");
    for (int i = 1; i < 6; i++) { if (i < k) printf(" %x", (unsigned)((at[i] - at[i - 1]) / perTick)); else printf(" none"); }
    printf("  mode %04x\n", m);
}

static void keepLine(const char* what, uint32_t d, uint32_t t, uint16_t a, uint16_t b) {
    printf("=> KEEP %s d %u: %s  read %04x then %04x\n", what, (unsigned)d, !t ? "NO IRQ" : a >= 0x1234 ? "KEPT" : "LOST", a, b);
}
static void keepHblank(uint32_t d) {
    write16(MODE(1), 0x0158); write16(TGT(1), 4); write32(I_STAT, ~IRQ(1));
    const uint32_t t = waitIrq(1, now(), 40000);
    if (d) idle(d);
    write16(COUNT(1), 0x1234);
    const uint16_t a = read16(COUNT(1)); idle(6600); const uint16_t b = read16(COUNT(1));
    keepLine("t1 hblank", d, t, a, b);
}
#define NOP4 __asm__ volatile("nop; nop; nop; nop")
static void keepDiv8(uint32_t d) {
    write16(MODE(2), 0x0258); write16(TGT(2), 0x0100); write32(I_STAT, ~IRQ(2));
    const uint32_t t0 = now(); uint32_t t = 1;
    while (!(read32(I_STAT) & IRQ(2))) { if (now() - t0 > 40000) { t = 0; break; } }
    switch (d) { case 3: NOP4; /* fall through */ case 2: NOP4; /* fall through */ case 1: NOP4; /* fall through */ default: break; }
    write16(COUNT(2), 0x1234);
    const uint16_t a = read16(COUNT(2)); idle(400); const uint16_t b = read16(COUNT(2));
    keepLine("t2 /8", d * 4, t, a, b);
}

int main() {
    printf("\ntimers/timer-tgt2\n");
    printf("a TARGET raised over a count that was above it, and a COUNTER write beside the reset at the target. No assertions.\n");
    EnterCriticalSection();
    const uint16_t m1 = read16(MODE(1)), m2 = read16(MODE(2));
    const uint32_t mask = read32(I_MASK);
    write32(I_MASK, 0);

    useRuler(1);
    printf("\nORDER (old target 100h; count 1000h, target 2000h; counts to each of five IRQs)\n");
    for (int m = 0; m < 2; m++) { for (int r = 0; r < 2; r++) { order("sys", 0x0000u, 1, 0, m); order("sys", 0x0000u, 1, 1, m); } order("/8 ", 0x0200u, 8, 0, m); order("/8 ", 0x0200u, 8, 1, m); }

    printf("\nKEEP (COUNT = 1234h written after the target's IRQ)\n");
    for (int r = 0; r < 4; r++) for (uint32_t d = 0; d < 4; d++) keepDiv8(d);
    useRuler(2);
    static const uint16_t D[] = { 0, 40, 400, 1500 };
    for (int r = 0; r < 2; r++) for (int i = 0; i < 4; i++) keepHblank(D[i]);

    write16(MODE(2), m2); write16(MODE(1), m1);
    write32(I_STAT, ~(IRQ(1) | IRQ(2)));
    write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ntimers/timer-tgt2: Done.\n");
    for (;;) VSync(0);
}
