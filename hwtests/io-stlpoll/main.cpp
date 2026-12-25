/*
 * cpu/io-stlpoll - a load from RAM or the BIOS right behind a port store waits a cycle: does a loop entered there wait on its later passes too? (2026-12-24, the cold-io session, AngryEmpath's project.)
 *
 * WHY. This core finds the store in front of a load by its address ("the last port store ran at pc - 4"), and until now without asking when it ran (experiments/land_iostage.js). With an age limit of 64 cycles a
 * short loop whose first instruction is the load, entered right behind the store, still pays on its later passes. hwtests/io-stpoll found for on-die reads that the consoles pay on the first pass only; this is the same loop with a load from RAM and from the BIOS.
 *
 * WHAT IT DOES. Warm cached code, interrupts off, Timer 2 at the system clock: a2 = Timer 2; 4 no-ops; the store S; then a loop of L instructions run N times: the load X into t0, L - 4 no-ops, addiu, bnez, a no-op in the slot; then a3 = Timer 2.
 *   S  none: a no-op in the store's place (the control);  mask: I_MASK, its own value;  targ: Timer 2's target
 *   X  ram: lw from RAM;  rom: lbu from the BIOS (BFC00000h);  L  4..8;  N  1..6
 *   S s X x L l  <a3 - a2 for N 1..6>      the most common of 65 runs, the first run of each case not counted
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. Take the control's row from the store's row: a wait on the first pass only gives the same difference at every N; a wait on every pass gives N times it.
 * THE RULE: run it here first: `node hwtests/run.js io-stlpoll`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static uint16_t g_o[2];

#define CLOB "a2", "a3", "t0", "t6", "t7", "t9", "memory"
#define N0 ""
#define N1 " nop\n"
#define N2 N1 N1
#define N3 N2 N1
#define N4 N2 N2
#define S_NONE " nop\n"
#define S_MASK " sh $t6, 0x1074($t9)\n"
#define S_TARG " sh $zero, 0x1128($t9)\n"
#define X_RAM "1: lw $t0, 0($t5)\n"
#define X_ROM "1: lbu $t0, 0($t4)\n"
#define CASE(name, store, x, pad) static void __attribute__((noinline, aligned(64))) name(uint16_t* o, int n) { __asm__ volatile( \
    ".set noreorder\n lui $t9, 0x1F80\n lui $t4, 0xBFC0\n move $t5, %2\n move $t7, %1\n lhu $t6, 0x1074($t9)\n nop\n nop\n nop\n nop\n nop\n nop\n" \
    " lhu $a2, 0x1120($t9)\n nop\n nop\n nop\n nop\n" store x pad " addiu $t7, $t7, -1\n bnez $t7, 1b\n nop\n" \
    " lhu $a3, 0x1120($t9)\n nop\n nop\n subu $a3, $a3, $a2\n sh $a3, 0(%0)\n .set reorder\n" \
    :: "r"(o), "r"(n), "r"(g_ram) : CLOB); }
static uint32_t g_ram[4];
#define SET(p, st, x) CASE(p##4, st, x, N0) CASE(p##5, st, x, N1) CASE(p##6, st, x, N2) CASE(p##7, st, x, N3) CASE(p##8, st, x, N4)
SET(na, S_NONE, X_RAM) SET(ma, S_MASK, X_RAM) SET(ga, S_TARG, X_RAM) SET(no, S_NONE, X_ROM) SET(mo, S_MASK, X_ROM) SET(go, S_TARG, X_ROM)

struct Case { const char* s; const char* x; int l; void (*f)(uint16_t*, int); };
#define ROWS(p, s, x) { s, x, 4, p##4 }, { s, x, 5, p##5 }, { s, x, 6, p##6 }, { s, x, 7, p##7 }, { s, x, 8, p##8 }
static const Case cases[] = { ROWS(na, "none", "ram"), ROWS(ma, "mask", "ram"), ROWS(ga, "targ", "ram"), ROWS(no, "none", "rom"), ROWS(mo, "mask", "rom"), ROWS(go, "targ", "rom") };
#define NCASE (int)(sizeof(cases) / sizeof(cases[0]))
#define RUNS 65
#define PASSES 6
static uint16_t got[NCASE][PASSES];

int main() {
    printf("\ncpu/io-stlpoll\n");
    printf("A loop of L instructions that begins with a load X, entered right behind a store S, N passes: the end for N 1..6, the most common of %d warm runs. No assertions - compare against your emulator.\n\n", RUNS);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int c = 0; c < NCASE; c++)
        for (int n = 0; n < PASSES; n++) {
            uint16_t v[RUNS]; cases[c].f(g_o, n + 1);
            for (int r = 0; r < RUNS; r++) { for (volatile int z = 0; z < (r & 31); z++) {} cases[c].f(g_o, n + 1); cases[c].f(g_o, n + 1); v[r] = g_o[0]; }
            int top = 0; for (int r = 0; r < RUNS; r++) { int k = 0; for (int q = 0; q < RUNS; q++) k += v[q] == v[r]; if (k > top || (k == top && v[r] < got[c][n])) { top = k; got[c][n] = v[r]; } }
        }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int c = 0; c < NCASE; c++) { printf("S %s X %s L %d ", cases[c].s, cases[c].x, cases[c].l); for (int n = 0; n < PASSES; n++) printf(" %d", got[c][n]); printf("\n"); }
    printf("\ncpu/io-stlpoll: Done.\n");
    for (;;) VSync(0);
}
