/*
 * timer/t1-way - WHERE a MODE write lands decides whether the old CPU's Timer 1 takes its sync bits? (2026-12-25, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/t1-chip: on the SCPH-1000 and both 1001s (old CPU) a write from hblanks back to the system clock, just behind the v-blank edge, left the sync setting as it was: 20 rows of 20.
 * timers_timers does the same write at any time and the new bits were taken in 13 rows of 14. So the place of the write decides, or something else those two do differently.
 *
 * WHAT. Timer 1 is set from the system clock to FROM just behind a v-blank edge; the write of TO follows on line L behind that edge, P cycles into it. Sync mode 2 counts in the v-blank only, so far into the
 * display its count is 0: '0' = the count stood at 0, 'n' = it did not. TO with mode 2: 0 = the new bits were taken. TO with sync off over a mode 2: n = the new bits were taken.
 * EVERY WAIT HAS A LIMIT (the second SCPH-1001 has no cart): a loop that waits counts its own passes too.
 * No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT 0x1F801070u
#define T1C 0x1F801110u
#define T1M 0x1F801114u
#define T2C 0x1F801120u
#define T2M 0x1F801124u
#define LINE 2153u

static uint32_t clk; static uint16_t lastT; static int lost;
static uint32_t now() { const uint16_t t = read16(T2C); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void vblank() { write32(I_STAT, ~1u); for (int i = 0; i < 200000; i++) { now(); if (read32(I_STAT) & 1) { write32(I_STAT, ~1u); return; } } lost++; }
static void until(uint32_t t0, uint32_t c) { for (int i = 0; i < 90000; i++) if (now() - t0 >= c) return; lost++; }

static const uint16_t FT[][2] = { { 0x0100, 0x0005 }, { 0x0100, 0x0105 }, { 0x0105, 0x0000 }, { 0x0105, 0x0100 }, { 0x0000, 0x0005 }, { 0x0000, 0x0105 } };
static const uint8_t LN[] = { 0, 1, 6, 12, 18, 21, 22, 23, 24, 26, 40, 90, 160, 220, 236 };
#define NL ((int)sizeof LN)
#define NP 24

int main() {
    printf("\ntimer/t1-way\nA MODE write to Timer 1 on line L behind the v-blank edge, %d places %d cycles apart: is the count 0 far into the display ('0') or not ('n')? No assertions.\n", NP, 90);
    EnterCriticalSection();
    const uint16_t m1 = read16(T1M), m2 = read16(T2M); write16(T2M, 0); lastT = read16(T2C); clk = 0;
    for (unsigned k = 0; k < sizeof FT / sizeof FT[0]; k++) {
        printf("  %04X over %04X\n", FT[k][1], FT[k][0]);
        for (int l = 0; l < NL; l++) {
            char s[NP + 1]; uint32_t lo = 0xFFFFFFFFu, hi = 0;
            for (int p = 0; p < NP; p++) {
                write16(T1M, 0); vblank(); const uint32_t t0 = now(); write16(T1M, FT[k][0]);
                until(t0, LN[l] * LINE + 100 + p * 90u); write16(T1M, FT[k][1]); const uint32_t w = now() - t0 - LN[l] * LINE - 100 - p * 90u; if (w < lo) lo = w; if (w > hi) hi = w;
                const uint32_t v = (LN[l] < 26 ? 26 : LN[l]) + 12; until(t0, v * LINE); s[p] = read16(T1C) ? 'n' : '0';
            }
            s[NP] = 0; printf("    line %3d  %s  late by %u-%u\n", LN[l], s, (unsigned)lo, (unsigned)hi);
        }
    }
    write16(T1M, m1); write16(T2M, m2);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t1-way: Done.\n");
    for (;;) VSync(0);
}
