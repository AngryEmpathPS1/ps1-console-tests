/*
 * cpu/io-stpoll - an on-die read right behind an on-die store waits: does a poll loop entered there wait on its later passes too?
 * (2026-12-22, the clock-map session, AngryEmpath's project; main's ask.)
 *
 * WHY. This core delays the sample of an on-die read right behind an on-die store (CB_IOSD) and finds that store by its address: "the last
 * on-die store ran at pc - 4, under 64 cycles ago". A loop whose first instruction is the read, entered right behind the store, meets
 * that on its later passes as well, though the instruction before is then the loop's own branch slot. experiments/clockmap/dmard/mk_stalepc.js
 * counts 2,524 such waits in a boot. If the console waits on pass 1 only, that is wrong for every such loop in a game.
 *
 * WHAT IT DOES. Warm cached code, interrupts off, Timer 2 at the system clock: a2 = Timer 2; 4 no-ops; the store S; then a loop of L
 * instructions run N times: lhu Timer 2 into t0, L - 4 no-ops, addiu, bnez, a no-op in the slot; then a3 = Timer 2.
 *   S  none: a no-op in the store's place (the control);  mask: I_MASK, its own value;  targ: Timer 2's target (its own 64-byte block)
 *   L  4..8;  N  1..4
 *   S s L l  s <t0 - a2 for N 1 2 3 4>  e <a3 - a2 for N 1 2 3 4>      each min..max over 16 runs, the first run of each case not counted
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. Take the control's row from the store's row: s at N is pass N's sample. A wait on pass 1 only shows at N 1 and not
 * at N 2, 3, 4; a wait on every pass shows at all four.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-stpoll`.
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
#define CASE(name, store, pad) static void __attribute__((noinline, aligned(64))) name(uint16_t* o, int n) { __asm__ volatile( \
    ".set noreorder\n lui $t9, 0x1F80\n move $t7, %1\n lhu $t6, 0x1074($t9)\n nop\n nop\n nop\n nop\n nop\n nop\n" \
    " lhu $a2, 0x1120($t9)\n nop\n nop\n nop\n nop\n" store \
    "1: lhu $t0, 0x1120($t9)\n" pad " addiu $t7, $t7, -1\n bnez $t7, 1b\n nop\n" \
    " lhu $a3, 0x1120($t9)\n nop\n nop\n subu $t0, $t0, $a2\n subu $a3, $a3, $a2\n sh $t0, 0(%0)\n sh $a3, 2(%0)\n .set reorder\n" \
    :: "r"(o), "r"(n) : CLOB); }

CASE(n4, S_NONE, N0) CASE(n5, S_NONE, N1) CASE(n6, S_NONE, N2) CASE(n7, S_NONE, N3) CASE(n8, S_NONE, N4)
CASE(m4, S_MASK, N0) CASE(m5, S_MASK, N1) CASE(m6, S_MASK, N2) CASE(m7, S_MASK, N3) CASE(m8, S_MASK, N4)
CASE(g4, S_TARG, N0) CASE(g5, S_TARG, N1) CASE(g6, S_TARG, N2) CASE(g7, S_TARG, N3) CASE(g8, S_TARG, N4)

struct Case { const char* s; int l; void (*f)(uint16_t*, int); };
static const Case cases[] = {
    { "none", 4, n4 }, { "none", 5, n5 }, { "none", 6, n6 }, { "none", 7, n7 }, { "none", 8, n8 },
    { "mask", 4, m4 }, { "mask", 5, m5 }, { "mask", 6, m6 }, { "mask", 7, m7 }, { "mask", 8, m8 },
    { "targ", 4, g4 }, { "targ", 5, g5 }, { "targ", 6, g6 }, { "targ", 7, g7 }, { "targ", 8, g8 },
};
#define NCASE (int)(sizeof(cases) / sizeof(cases[0]))
#define RUNS 16

static int lo[NCASE][4][2], hi[NCASE][4][2];

int main() {
    printf("\ncpu/io-stpoll\n");
    printf("A poll loop of L instructions on Timer 2 entered right behind a store S, N passes: the last pass's sample (s) and the end (e),\n");
    printf("N 1 2 3 4, min..max over %d warm runs. No assertions - compare against your emulator.\n\n", RUNS);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int c = 0; c < NCASE; c++)
        for (int n = 0; n < 4; n++) {
            for (int k = 0; k < 2; k++) { lo[c][n][k] = 1 << 30; hi[c][n][k] = -(1 << 30); }
            cases[c].f(g_o, n + 1);
            for (int r = 0; r < RUNS; r++) {
                cases[c].f(g_o, n + 1);
                for (int k = 0; k < 2; k++) { const int d = g_o[k]; if (d < lo[c][n][k]) lo[c][n][k] = d; if (d > hi[c][n][k]) hi[c][n][k] = d; }
            }
        }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int c = 0; c < NCASE; c++) {
        printf("  S %-4s L %d", cases[c].s, cases[c].l);
        for (int k = 0; k < 2; k++) {
            printf("  %c", k ? 'e' : 's');
            for (int n = 0; n < 4; n++) { if (lo[c][n][k] == hi[c][n][k]) printf(" %d", lo[c][n][k]); else printf(" %d..%d", lo[c][n][k], hi[c][n][k]); }
        }
        printf("\n");
    }
    printf("\ncpu/io-stpoll: Done.\n");
    for (;;) VSync(0);
}
