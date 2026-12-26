/*
 * timer/t0-later4 - t0-edges' reading loop itself, in assembler, one part changed at a time: which part makes the old CPU's Timer 0 take the new sync setting later, with no write to MODE?
 * (2026-12-26, the clock-map session, AngryEmpath's project.)
 *
 * WHY. t0-trace never changes, t0-trace3 does in every variant, and their compiled reading loops differ in one thing: one RAM store a pass against two in a row. t0-later3 had two stores (of zeros), but ONE read behind them.
 *
 * WHAT. As t0-later: the old setting kept at the write, then 10 times 400 passes of a loop from the cache (some 40 lines), then a look; 100 tries a cell. The loop, 15 instructions as the compiler made it: read Timer 0's
 * COUNT, read Timer 2's, 6 instructions, two stores, 5 instructions. "2S" as it is; "1S", "0S" with one store or none; "no T2" a nop for Timer 2's read; "no T0" Timer 2 read twice, Timer 0 never; "T2 T0" the reads the
 * other way round; "I_STAT" I_STAT for Timer 2; "spad" the stores into the scratchpad; "zeros" zeros stored; "+1" to "+5" as many nops more in front of the reads.
 * EVERY WAIT HAS A LIMIT. No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP1 0x1F801814u
#define T(n) (0x1F801100u + 16u * (n))
#define N 100

static int lost; static uint32_t rnd = 1; static uint16_t A[400], B[400];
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

#define LOOP(pre, r1, r2, s1, s2) __asm__ volatile(".set push; .set noreorder; or $7, $0, $0; .balign 16; 1: " pre r1 r2 "andi $3, $3, 0xffff; andi $2, $2, 0xffff; or $10, $7, $0; subu $2, $2, %6; andi $2, $2, 0xffff; sltiu $9, $2, 0x899; " \
    s1 s2 "nop; addiu $7, $10, 1; addiu %0, %0, 2; bne $7, %5, 1b; addiu %1, %1, 2; .set pop" : "+r"(a), "+r"(b) : "r"(own), "r"(clkAt), "r"(0x1F801070u), "r"(400), "r"(base) : "$2", "$3", "$7", "$9", "$10", "memory")
#define T0R "lhu $3, 0(%2); "
#define T2R "lhu $2, 0(%3); "
#define S1 "sh $3, 0(%0); "
#define S2 "sh $2, 0(%1); "
#define NOP "nop; "
#define KN 14
static const char* const K[KN] = { "2S", "1S", "0S", "no T2", "no T0", "T2 T0", "I_STAT", "spad", "zeros", "+1", "+2", "+3", "+4", "+5" };
static void act(int k, int t) {
    const uint32_t own = T(t);
    for (int i = 0; i < 10; i++) {
        uint16_t *a = A, *b = B; const uint32_t base = read16(clkAt);
        switch (k) {
            case 0: LOOP("", T0R, T2R, S1, S2); break;
            case 1: LOOP("", T0R, T2R, S1, NOP); break;
            case 2: LOOP("", T0R, T2R, NOP, NOP); break;
            case 3: LOOP("", T0R, NOP, S1, S2); break;
            case 4: LOOP("", "lhu $3, 0(%3); ", T2R, S1, S2); break;
            case 5: LOOP("", T2R, T0R, S1, S2); break;
            case 6: LOOP("", T0R, "lhu $2, 0(%4); ", S1, S2); break;
            case 7: a = (uint16_t*)0x1F800000; b = a + 100; LOOP("", T0R, T2R, "sh $3, 0x1F80 * 0(%0); ", S2); break;
            case 8: LOOP("", T0R, T2R, "sh $0, 0(%0); ", "sh $0, 0(%1); "); break;
            case 9: LOOP(NOP, T0R, T2R, S1, S2); break;
            case 10: LOOP(NOP NOP, T0R, T2R, S1, S2); break;
            case 11: LOOP(NOP NOP NOP, T0R, T2R, S1, S2); break;
            case 12: LOOP(NOP NOP NOP NOP, T0R, T2R, S1, S2); break;
            default: LOOP(NOP NOP NOP NOP NOP, T0R, T2R, S1, S2); break;
        }
    }
}

static void rows(const char* name, int t, uint16_t from, uint16_t to) {
    clkAt = T(2); write16(clkAt + 4, 0); write16(clkAt + 4, 0); printf("  %s, %04X over %04X: changed later, of %d\n   ", name, to, from, N);
    for (int k = 0; k < KN; k++) {
        int kept = 0, changed = 0, tries = 0;
        while (kept < N && tries < 6 * N) {
            tries++; write16(T(t) + 4, 0); wait(30); write16(T(t) + 4, 0); wait(30); write16(T(t) + 4, from); chance(); write16(T(t) + 4, to);
            if (holds(t)) continue;
            kept++; act(k, t); if (holds(t)) changed++;
        }
        if (!kept) { printf(" always taken at once (%d tries)", tries); break; }
        printf(" %s %d%s", K[k], changed, k < KN - 1 ? "," : "");
    }
    printf("\n");
}

int main() {
    printf("\ntimer/t0-later4\nThe old sync setting kept at the write: how often has the new one come in after 4,000 passes of t0-edges' reading loop, whole and changed. No assertions.\n");
    write32(GP1, 0x10000007u); printf("  GP1(10h:07h) %08x\n", (unsigned)read32(0x1F801810u));
    EnterCriticalSection();
    const uint16_t m0 = read16(T(0) + 4), m1 = read16(T(1) + 4), m2 = read16(T(2) + 4); const uint32_t im = read32(0x1F801074u); write32(0x1F801074u, 0);
    write32(GP1, 0x08000001u); rows("Timer 0, 320 wide", 0, 0x0100, 0x0105); rows("Timer 0, 320 wide", 0, 0x0101, 0x0105); write32(GP1, 0x08000002u); rows("Timer 0, 512 wide", 0, 0x0100, 0x0105);
    write32(GP1, 0x08000001u);
    write16(T(0) + 4, m0); write16(T(1) + 4, m1); write16(T(2) + 4, m2); write32(0x1F801074u, im);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t0-later4: Done.\n");
    for (;;) VSync(0);
}
