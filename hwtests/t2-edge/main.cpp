/*
 * timer/t2-edge - Timer 2 on the system clock / 8: at which of the 8 phases of its divider does the count step, and at which does a MODE write take its sync bits? (2026-12-25, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/t02-latch: on the old CPU one write in 4.2 is taken while Timer 2 stays on clock / 8, and 1.75 of 3 on the way back to the system clock. A window of 1.87 cycles at the divider's rising edge and
 * a divider high for 5 of its 8 cycles would give both; this shows the phases themselves, and where the edge lies against the count's step.
 *
 * WHAT. Timer 1 on the system clock is set once and never again: its count modulo 8 is the phase, as the divider runs free (STATUS v0.377.23). (step) p from Timer 1, then the count d of Timer 2: the lowest
 * p - 8d is the phase of the step, for 6 fresh starts. (writes) p is read right before the write, 4,000 writes a row; for each phase the writes taken of those made.
 * EVERY WAIT HAS A LIMIT. No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T1C 0x1F801110u
#define T1M 0x1F801114u
#define T2C 0x1F801120u
#define T2M 0x1F801124u
#define N 4000

static int lost; static uint32_t rnd = 1;
static void wait(uint16_t c) { const uint16_t t = read16(T1C); for (int i = 0; i < 8000; i++) if ((uint16_t)(read16(T1C) - t) >= c) return; lost++; }
static void chance() {
    rnd = rnd * 1103515245u + 12345u; const uint32_t n = (rnd >> 16) & 15; wait(40 + ((rnd >> 20) & 63));
    switch (n) { case 15: __asm__ volatile("nop"); case 14: __asm__ volatile("nop"); case 13: __asm__ volatile("nop"); case 12: __asm__ volatile("nop"); case 11: __asm__ volatile("nop"); case 10: __asm__ volatile("nop");
        case 9: __asm__ volatile("nop"); case 8: __asm__ volatile("nop"); case 7: __asm__ volatile("nop"); case 6: __asm__ volatile("nop"); case 5: __asm__ volatile("nop"); case 4: __asm__ volatile("nop");
        case 3: __asm__ volatile("nop"); case 2: __asm__ volatile("nop"); case 1: __asm__ volatile("nop"); default: break; }
}

int main() {
    printf("\ntimer/t2-edge\nTimer 2 on clock / 8, by the phase of its divider (Timer 1's count modulo 8). No assertions.\n");
    EnterCriticalSection();
    const uint16_t m1 = read16(T1M), m2 = read16(T2M); write16(T1M, 0); write16(T1M, 0);
    printf("  (step) phase of the count's step, 6 starts:");
    for (int s = 0; s < 6; s++) {
        write16(T2M, 0); wait(20); write16(T2M, 0); chance(); write16(T2M, 0x0200); wait(16);
        uint16_t lo = 0xFFFF; const uint16_t p0 = read16(T1C), d0 = read16(T2C); const uint16_t base = (uint16_t)(p0 - 8 * d0 - 64);
        for (int i = 0; i < 400; i++) { chance(); const uint16_t p = read16(T1C), d = read16(T2C); const uint16_t r = (uint16_t)(p - 8 * d - base); if (r < lo) lo = r; }
        printf(" %d", (int)((uint16_t)(lo + base) & 7));
    }
    printf("\n");
    static const uint16_t FT[5][2] = { { 0x0200, 0x0201 }, { 0x0201, 0x0200 }, { 0x0200, 0x0001 }, { 0x0201, 0x0000 }, { 0x0000, 0x0201 } };
    for (int k = 0; k < 5; k++) {
        uint16_t took[8], all[8]; for (int i = 0; i < 8; i++) took[i] = all[i] = 0;
        const uint16_t to = FT[k][1], under = to & 0x0200 ? 8 : 40;
        for (int i = 0; i < N; i++) {
            write16(T2M, 0); wait(20); write16(T2M, 0); wait(20); write16(T2M, FT[k][0]); chance();
            const uint16_t p = read16(T1C); write16(T2M, to); wait(200);
            const bool small = read16(T2C) < under; all[p & 7]++; if ((to & 1) ? small : !small) took[p & 7]++;
        }
        printf("  %04X over %04X, phases 0 to 7:", to, FT[k][0]); for (int i = 0; i < 8; i++) printf("  %d/%d", took[i], all[i]); printf("\n");
    }
    write16(T1M, m1); write16(T2M, m2);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t2-edge: Done.\n");
    for (;;) VSync(0);
}
