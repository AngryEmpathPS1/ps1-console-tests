/*
 * timer/t0-later3 - the old CPU's kept sync setting gives way later, with no write to MODE: is it a RAM store beside a read of the timer's own COUNT? (2026-12-26, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/t0-later and -later2: no single access, no time and no other timer's clock does it to Timer 0 on dots (0 of 200 tries a kind, three consoles), yet every case of hwtests/t0-edges has it. Its loop reads
 * Timer 0's COUNT a few instructions behind two RAM stores. In the other two no store ever stood beside a read of the timer in question.
 *
 * WHAT. As t0-later: the old setting kept at the write, then one loop from the cache for 40 lines, then a look; 100 tries a cell. The loops, in assembler, with g nops between: S-R a RAM store, g, a read of the
 * timer's own COUNT; SS-R two stores first; R-S the read, g, the store; S-r the store, g, a read of the CLOCK timer's COUNT (a control); I-R a store to I_MASK, g, the own read. g 0 to 7. Timers 0 (dots, 320 wide) and 2 (/ 8).
 * EVERY WAIT HAS A LIMIT. No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP1 0x1F801814u
#define T(n) (0x1F801100u + 16u * (n))
#define N 100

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

/* a loop of n passes; a pass ends with 12 nops, so that the next one starts with an empty write queue */
#define TAIL "nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; addiu %0, %0, -1; bnez %0, 1b; nop; .set reorder"
#define LOOP(body) __asm__ volatile(".set noreorder; .balign 16; 1: " body TAIL : "+r"(n) : "r"(own), "r"(p), "r"(clkAt), "r"(0x1F801074u) : "v0", "memory")
#define G0 ""
#define G1 "nop; "
#define G2 G1 G1
#define G3 G2 G1
#define G4 G2 G2
#define G5 G4 G1
#define G6 G4 G2
#define G7 G4 G3
#define SWEEP(a, b) switch (g) { case 0: LOOP(a G0 b); break; case 1: LOOP(a G1 b); break; case 2: LOOP(a G2 b); break; case 3: LOOP(a G3 b); break; case 4: LOOP(a G4 b); break; case 5: LOOP(a G5 b); break; case 6: LOOP(a G6 b); break; default: LOOP(a G7 b); break; }
static void act(int k, int g, int t) {
    const uint32_t own = T(t); volatile uint32_t* const p = ram; const uint16_t t0 = read16(clkAt);
    for (int i = 0; i < 400; i++) { uint32_t n = 8; (void)t0;
        switch (k) {
            case 0: SWEEP("sw $0, 0(%2); ", "lhu $2, 0(%1); ") break;
            case 1: SWEEP("sw $0, 0(%2); sw $0, 4(%2); ", "lhu $2, 0(%1); ") break;
            case 2: SWEEP("lhu $2, 0(%1); ", "sw $0, 0(%2); ") break;
            case 3: SWEEP("sw $0, 0(%2); ", "lhu $2, 0(%3); ") break;
            default: SWEEP("sw $0, 0(%4); ", "lhu $2, 0(%1); ") break;
        } }
}

static void rows(const char* name, int t, uint16_t from, uint16_t to) {
    static const char* const K[5] = { "S-R ", "SS-R", "R-S ", "S-r ", "I-R " };
    clkAt = T(t == 2 ? 1 : 2); write16(clkAt + 4, 0); write16(clkAt + 4, 0); printf("  %s, %04X over %04X: changed later of %d, g 0 to 7\n", name, to, from, N);
    for (int k = 0; k < 5; k++) {
        printf("    %s", K[k]);
        for (int g = 0; g < 8; g++) {
            int kept = 0, changed = 0, tries = 0;
            while (kept < N && tries < 6 * N) {
                tries++; write16(T(t) + 4, 0); wait(30); write16(T(t) + 4, 0); wait(30); write16(T(t) + 4, from); chance(); write16(T(t) + 4, to);
                if (holds(t)) continue;
                kept++; act(k, g, t); if (holds(t)) changed++;
            }
            if (!kept) { printf(" always taken at once (%d tries)", tries); break; }
            printf(" %3d", changed);
        }
        printf("\n");
    }
}

int main() {
    printf("\ntimer/t0-later3\nThe old sync setting kept at the write: how often has the new one come in later, by a RAM store beside a read of the timer. No assertions.\n");
    write32(GP1, 0x10000007u); printf("  GP1(10h:07h) %08x\n", (unsigned)read32(0x1F801810u));
    EnterCriticalSection();
    const uint16_t m0 = read16(T(0) + 4), m1 = read16(T(1) + 4), m2 = read16(T(2) + 4); const uint32_t im = read32(0x1F801074u); write32(0x1F801074u, 0);
    write32(GP1, 0x08000001u); rows("Timer 0, dots at 320 wide", 0, 0x0100, 0x0105); rows("Timer 2, clock / 8", 2, 0x0200, 0x0201);
    write16(T(0) + 4, m0); write16(T(1) + 4, m1); write16(T(2) + 4, m2); write32(0x1F801074u, im);
    printf("  waits that ran out: %d\n", lost);
    ExitCriticalSection();
    printf("\ntimer/t0-later3: Done.\n");
    for (;;) VSync(0);
}
