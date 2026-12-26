/*
 * timer/t0-later2 - the old CPU's kept sync setting gives way later, with no write to MODE: does ANOTHER TIMER'S clock do it? (2026-12-26, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/t0-later: 40 lines of any one kind of access, 200 tries each: never, on three consoles. hwtests/t0-edges on the same three: in every case on the dot clock the new setting comes in after some
 * tens or hundreds of lines. In t0-edges Timer 1 counts hblanks and is read; in t0-later it stood on the system clock.
 *
 * WHAT. As t0-later (the old setting kept at the write, 40 lines of something, a look; 200 tries), with the OTHER timer's MODE as the second factor, and its COUNT read or not. "pairs" reads Timer 0's and the clock
 * timer's COUNT in turn, as t0-edges does; "t0-edges" is its whole loop: a pause of chance, a wait for Timer 1's tick, then pairs for a line.
 * EVERY WAIT HAS A LIMIT. No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP1 0x1F801814u
#define T(n) (0x1F801100u + 16u * (n))
#define N 200
#define SPAN (40u * 2153u)

static int lost; static uint32_t rnd = 1;
static uint32_t clkAt;   /* the timer that gives the time: 2 for Timers 0 and 1, 1 for Timer 2; on the system clock */
static void wait(uint16_t c) { const uint16_t t = read16(clkAt); for (int i = 0; i < 9000; i++) if ((uint16_t)(read16(clkAt) - t) >= c) return; lost++; }
static void waitLines(int n) { for (int i = 0; i < n; i++) wait(2153); }
static void chance() { rnd = rnd * 1103515245u + 12345u; wait(40 + ((rnd >> 20) & 63)); switch ((rnd >> 16) & 7) { case 7: __asm__ volatile("nop"); case 6: __asm__ volatile("nop"); case 5: __asm__ volatile("nop"); case 4: __asm__ volatile("nop"); case 3: __asm__ volatile("nop"); case 2: __asm__ volatile("nop"); case 1: __asm__ volatile("nop"); default: break; } }

/* does the new setting (sync mode 2 for Timers 0 and 1: the count stays small; mode 0 for Timer 2: it stands) hold? */
static bool holds(int t) {
    if (t == 2) { const uint16_t a = read16(T(2)); wait(200); return read16(T(2)) == a; }
    if (t == 0) { waitLines(3); return read16(T(0)) < 250; }      /* one hblank's dots at most, 107 or 211; free 1,260 or more after three lines */
    waitLines(30); return read16(T(1)) < 26;                      /* one v-blank's lines at most, 24; free 30 or more */
}

static uint32_t other;   /* the other timer */
static void act(int k, int t) {
    const uint32_t own = T(t); uint32_t left = SPAN; uint16_t last = read16(clkAt);
    for (int i = 0; i < 20000 && left; i++) {
#define R8(x) do { x; x; x; x; x; x; x; x; } while (0)
        switch (k) {
            case 0: R8(__asm__ volatile("nop; nop; nop; nop; nop; nop; nop; nop")); break;
            case 1: R8((void)read16(other)); break;
            case 2: R8((void)read16(own); (void)read16(clkAt)); break;
            default: { rnd = rnd * 1103515245u + 12345u; for (volatile uint32_t d = (rnd >> 16) & 31; d; d--) {} const uint16_t c0 = read16(other); for (int g = 0; g < 1000 && read16(other) == c0; g++) {}
                const uint16_t a = read16(clkAt); for (int g = 0; g < 200; g++) { (void)read16(own); if ((uint16_t)(read16(clkAt) - a) > 1900u) break; } break; }
        }
        const uint16_t c = read16(clkAt); const uint32_t d = (uint16_t)(c - last); last = c; left = d < left ? left - d : 0;
    }
    if (left) lost++;
}

static void rows(const char* name, int t, uint16_t from, uint16_t to, int o, uint16_t om, const char* oname) {
    static const char* const K[4] = { "nops", "other COUNT read", "pairs", "t0-edges" };
    clkAt = T(t == 2 ? 1 : 2); other = T(o); write16(clkAt + 4, 0); write16(clkAt + 4, 0); write16(other + 4, 0); write16(other + 4, om); printf("  %s, %04X over %04X, %s %04X:", name, to, from, oname, om);
    for (int k = 0; k < 4; k++) {
        int kept = 0, changed = 0, tries = 0;
        while (kept < N && tries < 6 * N) {
            tries++; write16(T(t) + 4, 0); wait(30); write16(T(t) + 4, 0); wait(30); write16(T(t) + 4, from); if (t == 1) waitLines(2); chance(); write16(T(t) + 4, to);
            if (holds(t)) continue;
            kept++; act(k, t); if (holds(t)) changed++;
        }
        if (!kept) { printf(" always taken at once (%d tries)", tries); break; }
        printf(" %s %d/%d%s", K[k], changed, kept, k < 3 ? "," : "");
    }
    printf("\n");
}

int main() {
    printf("\ntimer/t0-later2\nThe old sync setting kept at the write: how often has the new one come in 40 lines later, by the other timer's MODE and what the CPU read. No assertions.\n");
    write32(GP1, 0x10000007u); printf("  GP1(10h:07h) %08x\n", (unsigned)read32(0x1F801810u));
    EnterCriticalSection();
    const uint16_t m0 = read16(T(0) + 4), m1 = read16(T(1) + 4), m2 = read16(T(2) + 4); const uint32_t im = read32(0x1F801074u); write32(0x1F801074u, 0);
    write32(GP1, 0x08000001u);
    static const uint16_t O[4] = { 0x0000, 0x0100, 0x0003, 0x0103 };
    for (int i = 0; i < 4; i++) rows("Timer 0, 320 wide", 0, 0x0100, 0x0105, 1, O[i], "Timer 1");
    rows("Timer 2, clock / 8", 2, 0x0200, 0x0201, 0, 0x0000, "Timer 0"); rows("Timer 2, clock / 8", 2, 0x0200, 0x0201, 0, 0x0100, "Timer 0");
    rows("Timer 1, hblanks", 1, 0x0100, 0x0105, 0, 0x0000, "Timer 0"); rows("Timer 1, hblanks", 1, 0x0100, 0x0105, 0, 0x0100, "Timer 0");
    write16(T(0) + 4, m0); write16(T(1) + 4, m1); write16(T(2) + 4, m2); write32(0x1F801074u, im);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t0-later2: Done.\n");
    for (;;) VSync(0);
}
