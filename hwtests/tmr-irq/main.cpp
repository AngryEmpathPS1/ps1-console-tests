/*
 * timers/tmr-irq - one-shot and repeat, pulse and toggle, and how long MODE bit 10 is low (2026-12-25, zero-reach; experiments/findings2/time/WORK.md 1 and 2)
 *
 * WHY. psx-spx's rules for MODE bits 6, 7 and 10 have no measurement behind them and the emulators part on them: in one-shot TOGGLE mode psx-spx leaves bit 10 at 0 after the one interrupt (src and the
 * MiSTer core too), DuckStation keeps toggling ("TODO: How does the non-repeat mode work here?"), PCSX-Redux raises an interrupt on every match in toggle mode and flips bit 10 even without one. In
 * pulse mode bit 10 is "permanently set, except for a few clock cycles": nobody says how many. If the pulse is a real level, a lap shorter than it can never give a second edge.
 *
 * WHAT IT DOES. Interrupts off, I_STAT polled, another timer free on the system clock as the ruler, every wait bounded.
 *   SHOT   timers 0, 1 and 2 on the system clock, target 4000h, no reset, both causes on (bits 4 and 5), bits 6 and 7 in all four settings: ten events (five laps: target, FFFFh, target ...). Per event
 *          three digits: MODE bit 10 about 200 cycles before it, bit 10 about 200 behind it, I_STAT's bit there (acknowledged each time).
 *   REARM  one-shot, after its one interrupt: what makes it fire again? Nothing, the acknowledge, a COUNT write, a TARGET write, a MODE read, a MODE write; then one lap: the interrupts seen.
 *   BIT10  toggle and repeat, after the first event (bit 10 = 0): the same six: bit 10 right after.
 *   PULSE  one MODE read d = 0..63 no-ops behind the start, target 40 (cached) or 120 (cold): bit 10 and bit 11 of that read, a digit per d (bit 10 + 2 x bit 11), pulse and toggle mode (toggle shows
 *          where the edge is), without and with reset at the target; then the counts.
 *   WIDTH  the same on every clock, by counting: a loop that only reads MODE across one event, 64 events: reads with bit 10 = 0, and all reads.
 *   LAPS   reset at target with a target of 0, 1, 2, 3, 4, 8: reads of 256 with bit 10 = 0, and 16 times acknowledge, ~100 cycles (or 2 hblanks), is the interrupt there again?
 * No assertions. THE RULE (hwtests/README.md): run here first.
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
#define ND 64
typedef unsigned long long u64;
extern "C" {
u64 zeros(uint32_t reads, uint32_t mode, uint32_t base);
u64 fire(void* f, void* at, uint32_t mode, uint32_t base, uint32_t warm);
void rd_mode();
void bios_flush();
extern uint32_t rd_mode_end[];
}

static int ruler; static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(COUNT(ruler)); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void useRuler(int n) { ruler = n; write16(MODE(n), 0); lastT = read16(COUNT(n)); clk = 0; }
static void until(uint32_t t) { while ((int32_t)(now() - t) < 0) {} }
static void idle(uint32_t c) { until(now() + c); }
static int bit10(int n) { return (read16(MODE(n)) >> 10) & 1; }
static int irq(int n) { return (read32(I_STAT) & IRQ(n)) != 0; }
static void ack(int n) { write32(I_STAT, ~IRQ(n)); }
static const char* const KIND[4] = { "one-shot pulse ", "repeat   pulse ", "one-shot toggle", "repeat   toggle" };

static void shot(int n, int kind) {
    useRuler(n == 2 ? 1 : 2);
    write16(MODE(n), 0); write16(TGT(n), 0x4000);
    write16(MODE(n), 0x0030u | (kind << 6)); const uint32_t t0 = now(); ack(n);
    printf("=> SHOT  t%d %s  start %d ", n, KIND[kind], bit10(n));
    int total = 0; char s[10][4];
    for (int e = 0; e < 10; e++) {
        const uint32_t at = t0 + (uint32_t)(e >> 1) * 0x10000u + ((e & 1) ? 0xFFFFu : 0x4000u);
        until(at - 200); s[e][0] = '0' + bit10(n);
        until(at + 200); s[e][1] = '0' + bit10(n); s[e][2] = '0' + irq(n); s[e][3] = 0; total += irq(n); ack(n);
    }
    for (int e = 0; e < 10; e++) printf(" %s", s[e]);
    printf("  interrupts %d\n", total);
}
static const char* const DO[6] = { "nothing", "ack    ", "COUNT=0", "TARGET ", "MODE rd", "MODE wr" };
static void doIt(int n, int what, uint32_t mode) {
    switch (what) { case 1: ack(n); break; case 2: write16(COUNT(n), 0); break; case 3: write16(TGT(n), 0x4000); break; case 4: (void)read16(MODE(n)); (void)read16(MODE(n)); break; case 5: write16(MODE(n), mode); break; }
}
/* the first event at the target 4000h, then `what`; b = bit 10 right after it, r = interrupts at the next target passes (two laps) */
static void after(const char* name, int n, uint32_t mode, int what) {
    useRuler(n == 2 ? 1 : 2);
    write16(MODE(n), 0); write16(TGT(n), 0x4000); write16(MODE(n), mode); ack(n);
    uint32_t t = now(); while (!irq(n) && now() - t < 0x6000) {}
    const int first = irq(n), was = bit10(n);
    doIt(n, what, mode); const int b = bit10(n);
    ack(n); int r = 0; t = now();
    while (now() - t < 0x1F000) if (irq(n)) { r++; ack(n); }
    printf("=> %s t%d mode %03x %s: first %d, bit 10 %d -> %d, interrupts in the next two laps %d\n", name, n, (unsigned)mode, DO[what], first, was, b, r);
}

static uint8_t v[ND]; static uint16_t c[ND];
static void pulse(int n, uint32_t mode, int cold, const char* what) {
    for (int d = 0; d < ND; d++) {
        write16(TGT(n), cold ? 120 : 40); write16(MODE(n), 0);
        if (cold) bios_flush();
        const u64 r = fire((void*)rd_mode, rd_mode_end - d, mode, TB(n), !cold);
        v[d] = (uint8_t)(((uint32_t)r >> 10) & 3); c[d] = (uint16_t)(r >> 32);
    }
    printf("=> PULSE t%d %s %s ", n, what, cold ? "cold  " : "cached");
    int z = 0; for (int d = 0; d < ND; d++) { printf("%d", v[d]); z += !(v[d] & 1); }
    printf("  zeros %d\n     count", z);
    for (int d = 0; d < ND; d++) printf(" %u", c[d]);
    printf("\n");
}
static void width(int n, uint32_t clock, uint32_t tgt, uint32_t reads, const char* what) {
    uint32_t z = 0, seen = 0, last = 0;
    for (int i = 0; i < 65; i++) {
        write16(MODE(n), 0); write16(TGT(n), tgt); ack(n);
        const u64 r = zeros(reads, clock | 0x0050u, TB(n));
        if (i) { z += (uint32_t)r; seen += irq(n); last = (uint32_t)(r >> 32); }      /* the first brings the code in */
    }
    printf("=> WIDTH t%d %s target %u: %u of %u reads with bit 10 = 0, %u of 64 events came (the count at the end %u)\n", n, what, (unsigned)tgt, (unsigned)z, (unsigned)(64 * reads), (unsigned)seen, (unsigned)last);
}
static void laps(int n, uint32_t clock, uint32_t tgt, uint32_t wait, const char* what) {
    useRuler(n == 2 ? 1 : 2);
    write16(MODE(n), 0); write16(TGT(n), tgt); ack(n);
    const uint32_t z = (uint32_t)zeros(256, clock | 0x0058u, TB(n));
    idle(wait); const int first = irq(n); int again = 0;
    for (int i = 0; i < 16; i++) { ack(n); idle(wait); again += irq(n); }
    printf("=> LAPS  t%d %s target %u: bit 10 = 0 in %u of 256, interrupt at all %d, again after an acknowledge %d of 16\n", n, what, (unsigned)tgt, (unsigned)z, first, again);
}

int main() {
    printf("\ntimers/tmr-irq\n");
    printf("one-shot and repeat, pulse and toggle, and MODE bit 10. One event a cell. No assertions.\n");
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK); uint16_t m[3]; for (int i = 0; i < 3; i++) m[i] = read16(MODE(i));
    write32(I_MASK, 0);
    printf("\nSHOT (each event: bit 10 before, bit 10 behind, I_STAT)\n");
    for (int n = 0; n < 3; n++) for (int k = 0; k < 4; k++) shot(n, k);
    printf("\n");
    for (int what = 0; what < 6; what++) after("REARM one-shot pulse ", 2, 0x0010, what);
    for (int what = 0; what < 6; what++) after("REARM one-shot toggle", 2, 0x0090, what);
    for (int what = 0; what < 6; what++) after("BIT10 repeat toggle  ", 2, 0x00D0, what);
    for (int pass = 0; pass < 2; pass++) for (int cold = 0; cold < 2; cold++) {
        printf("\npass %d\n", pass);
        pulse(2, 0x0050, cold, "pulse         "); pulse(2, 0x00D0, cold, "toggle        ");
        pulse(2, 0x0058, cold, "pulse, reset  "); pulse(0, 0x0050, cold, "pulse         ");
    }
    printf("\n");
    width(0, 0x0000, 200, 64, "system clock"); width(1, 0x0000, 200, 64, "system clock"); width(2, 0x0000, 200, 64, "system clock");
    width(2, 0x0200, 25, 64, "/8          "); width(0, 0x0100, 60, 100, "dotclock    "); width(1, 0x0100, 1, 700, "hblank      "); width(1, 0x0100, 2, 1100, "hblank      ");
    printf("\n");
    static const uint8_t T[] = { 0, 1, 2, 3, 4, 8 };
    for (int i = 0; i < 6; i++) laps(2, 0x0000, T[i], 100, "system clock");
    for (int i = 0; i < 6; i++) laps(2, 0x0200, T[i], 200, "/8          ");
    for (int i = 0; i < 6; i++) laps(0, 0x0000, T[i], 100, "system clock");
    for (int i = 0; i < 3; i++) laps(1, 0x0100, T[i], 9000, "hblank      ");
    for (int i = 0; i < 3; i++) { write16(MODE(i), m[i]); ack(i); }
    write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ntimers/tmr-irq: Done.\n");
    for (;;) VSync(0);
}
