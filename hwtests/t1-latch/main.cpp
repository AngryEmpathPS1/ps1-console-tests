/*
 * timer/t1-latch - at which cycles of a line does the old CPU's Timer 1 take the sync bits of a MODE write? (2026-12-25, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/t1-way on the SCPH-1000: a write from hblanks to the system clock leaves the sync as it was inside the hblank and takes the new bits outside it; one from hblanks to hblanks leaves it everywhere,
 * but for 2 of 336 places, both beside the tick. A latch clocked by the timer's own clock would do that: it takes the bits when an edge of the selected clock falls into the write.
 *
 * WHAT. Timer 0 on the system clock, reset by each hblank, gives the place P in the line: it is read right before the write. Timer 1 goes from the system clock to FROM, more than a line passes, then TO is
 * written at a place of chance on lines 30 to 220 behind the v-blank edge. Sync mode 2 stands at 0 in the display: that tells which setting holds. Each P's writes are counted: T all took the new bits, K all kept
 * the old, m some of each; the runs of alike places are printed. (tick) is the place of Timer 1's own tick: the last P with the old count and the first with the new one.
 * EVERY WAIT HAS A LIMIT. No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT 0x1F801070u
#define T0C 0x1F801100u
#define T0M 0x1F801104u
#define T1C 0x1F801110u
#define T1M 0x1F801114u
#define T2C 0x1F801120u
#define T2M 0x1F801124u
#define LINE 2153u
#define PMAX 2200

static uint32_t clk; static uint16_t lastT; static int lost;
static uint32_t now() { const uint16_t t = read16(T2C); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void vblank() { write32(I_STAT, ~1u); for (int i = 0; i < 200000; i++) { now(); if (read32(I_STAT) & 1) { write32(I_STAT, ~1u); return; } } lost++; }
static void until(uint32_t t0, uint32_t c) { for (int i = 0; i < 90000; i++) if (now() - t0 >= c) return; lost++; }

static const uint16_t FT[][2] = { { 0x0100, 0x0005 }, { 0x0105, 0x0000 }, { 0x0100, 0x0105 }, { 0x0105, 0x0100 } };
static uint16_t took[PMAX], kept[PMAX];
static uint32_t rnd = 1;

int main() {
    printf("\ntimer/t1-latch\nAt which places of a line (Timer 0, reset by the hblank) a MODE write to Timer 1 takes its sync bits: T taken, K the old kept, m mixed. No assertions.\n");
    EnterCriticalSection();
    const uint16_t m0 = read16(T0M), m1 = read16(T1M), m2 = read16(T2M); write16(T2M, 0); lastT = read16(T2C); clk = 0;
    write16(T0M, 0); write16(T0M, 0x0003);
    /* the tick's own place */
    write16(T1M, 0); write16(T1M, 0); write16(T1M, 0x0100);
    int oldHi = -1, newLo = PMAX;
    for (int f = 0; f < 20; f++) {
        vblank(); const uint32_t t0 = now(); until(t0, 30 * LINE); uint16_t c = read16(T1C), p0 = read16(T0C);
        for (int i = 0; i < 20000 && now() - t0 < 200 * LINE; i++) { const uint16_t p = read16(T0C), d = read16(T1C); if (d != c) { if (p0 < PMAX && p0 > 300 && p0 > oldHi) oldHi = p0; if (p < newLo) newLo = p; c = d; } p0 = p; }
    }
    printf("  (tick) last place with the old count %d, first with the new %d\n", oldHi, newLo);
    for (unsigned k = 0; k < sizeof FT / sizeof FT[0]; k++) {
        const uint16_t from = FT[k][0], to = FT[k][1]; for (int i = 0; i < PMAX; i++) took[i] = kept[i] = 0;
        uint32_t n = 0, out = 0;
        for (int f = 0; f < 420; f++) {
            vblank(); const uint32_t t0 = now(); until(t0, 30 * LINE);
            for (int g = 0; g < 60 && now() - t0 < 210 * LINE; g++) {
                write16(T1M, 0); write16(T1M, 0); write16(T1M, from); rnd = rnd * 1103515245u + 12345u;
                const uint32_t a = now(); until(a, LINE + 40 + ((rnd >> 12) % LINE)); for (volatile int j = (int)((rnd >> 26) & 7); j; j--) {}
                const uint16_t p = read16(T0C); write16(T1M, to); const uint32_t b = now(); until(b, to & 0x100 ? 2 * LINE + 200 : 200);
                const bool zero = read16(T1C) == 0, taken = (to & 1) ? zero : !zero;
                n++; if (p < PMAX) { if (taken) took[p]++; else kept[p]++; } else out++;
            }
        }
        printf("  %04X over %04X: %u writes, %u outside\n   ", to, from, (unsigned)n, (unsigned)out);
        char st = 0; int s0 = 0, last = 0, runs = 0; uint32_t w = 0, tk = 0;
        for (int p = 0; p <= PMAX; p++) {
            char c = 0; if (p < PMAX) { if (!took[p] && !kept[p]) continue; c = took[p] ? (kept[p] ? 'm' : 'T') : 'K'; }
            if (c != st) { if (st && runs < 60) { printf(" %c %d-%d (%u", st, s0, last, (unsigned)w); if (st == 'm') printf(", %u taken", (unsigned)tk); printf(")"); runs++; } st = c; s0 = p; w = tk = 0; }
            if (p < PMAX) { last = p; w += took[p] + kept[p]; tk += took[p]; }
        }
        printf("\n");
    }
    write16(T0M, m0); write16(T1M, m1); write16(T2M, m2);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t1-latch: Done.\n");
    for (;;) VSync(0);
}
