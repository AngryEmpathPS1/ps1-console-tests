/*
 * timer/t0-later - the old CPU keeps a timer's old sync setting when MODE is written off its clock's edge. What makes it take the new one LATER, with no other write to MODE? (2026-12-26, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/t0-edges writes Timer 0's MODE once a case and then only reads, 360 lines long. On the SCPH-1001 (2026-11-14) mode 0 on the dot clock shows in 292 lines of 360, mode 1's reset in 259, with some
 * lines first by the mode before: the new bits came in later, by themselves. On hblanks they did not in 1,000 ticks (t1-chip). So a rare thing opens the latch: time (the clock's edges), or some access of the CPU's.
 *
 * WHAT. A timer goes from the system clock to FROM, then TO is written; if the new bits are taken at once the try is thrown away and made again. With the old ones kept, ONE KIND OF ACCESS runs for 40 lines from
 * the cache, then the count tells whether the new setting holds now. 200 tries a kind: how many had changed. Timer 0 on dots at 320 and 640 wide, Timer 2 on clock / 8, Timer 1 on hblanks.
 * EVERY WAIT HAS A LIMIT. No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP1 0x1F801814u
#define T(n) (0x1F801100u + 16u * (n))
#define N 200
#define SPAN (40u * 2153u)

static int lost; static uint32_t rnd = 1; static volatile uint32_t ram[4];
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

/* one kind of access, SPAN cycles or so: each pass is eight accesses and a look at the clock; kind 0 has none but that */
static void act(int k, int t) {
    const uint32_t own = T(t); uint32_t left = SPAN; uint16_t last = read16(clkAt);
    for (int i = 0; i < 20000 && left; i++) {
#define R8(x) do { x; x; x; x; x; x; x; x; } while (0)
        switch (k) {
            case 0: R8(__asm__ volatile("nop; nop; nop; nop; nop; nop; nop; nop")); break;
            case 1: R8((void)read16(own)); break;
            case 2: R8((void)read16(own + 8)); break;
            case 3: R8((void)read16(clkAt + 8)); break;
            case 4: R8((void)read32(0x1F801070u)); break;
            case 5: R8((void)read32(GP1)); break;
            case 6: R8((void)ram[0]); break;
            case 7: R8(ram[1] = i); break;
            case 8: R8(write32(0x1F801074u, 0)); break;
            default: R8(write16(own + 8, 0)); break;
        }
        const uint16_t c = read16(clkAt); const uint32_t d = (uint16_t)(c - last); last = c; left = d < left ? left - d : 0;
    }
    if (left) lost++;
}

static void rows(const char* name, int t, uint16_t from, uint16_t to) {
    static const char* const K[10] = { "nops", "own COUNT read", "own TARGET read", "other TARGET read", "I_STAT read", "GPUSTAT read", "RAM read", "RAM store", "I_MASK store", "own TARGET store" };
    clkAt = T(t == 2 ? 1 : 2); write16(clkAt + 4, 0); write16(clkAt + 4, 0); printf("  %s, %04X over %04X:\n   ", name, to, from);
    for (int k = 0; k < 10; k++) {
        int kept = 0, changed = 0, tries = 0;
        while (kept < N && tries < 6 * N) {
            tries++; write16(T(t) + 4, 0); wait(30); write16(T(t) + 4, 0); wait(30); write16(T(t) + 4, from); if (t == 1) waitLines(2); chance(); write16(T(t) + 4, to);
            if (holds(t)) continue;
            kept++; act(k, t); if (holds(t)) changed++;
            if (tries == 40 && !kept) break;
        }
        if (!kept) { printf(" always taken at once (%d tries)", tries); break; }
        printf(" %s %d/%d%s", K[k], changed, kept, k < 9 ? "," : "");
    }
    printf("\n");
}

int main() {
    printf("\ntimer/t0-later\nThe old sync setting kept at the write: how often has the new one come in 40 lines later, by what the CPU did meanwhile. No assertions.\n");
    write32(GP1, 0x10000007u); printf("  GP1(10h:07h) %08x\n", (unsigned)read32(0x1F801810u));
    EnterCriticalSection();
    const uint16_t m0 = read16(T(0) + 4), m1 = read16(T(1) + 4), m2 = read16(T(2) + 4); const uint32_t im = read32(0x1F801074u); write32(0x1F801074u, 0);
    write32(GP1, 0x08000001u); rows("Timer 0, dots at 320 wide", 0, 0x0100, 0x0105);
    write32(GP1, 0x08000003u); rows("Timer 0, dots at 640 wide", 0, 0x0100, 0x0105);
    write32(GP1, 0x08000001u); rows("Timer 2, clock / 8", 2, 0x0200, 0x0201); rows("Timer 1, hblanks", 1, 0x0100, 0x0105);
    write16(T(0) + 4, m0); write16(T(1) + 4, m1); write16(T(2) + 4, m2); write32(0x1F801074u, im);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t0-later: Done.\n");
    for (;;) VSync(0);
}
