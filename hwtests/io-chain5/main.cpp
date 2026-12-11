/*
 * cpu/io-chain5 - when does an on-die read right behind another cost a cycle more? Back-to-back Timer 2 reads, each one's
 * own sample kept, by destination-register pattern, length, register read and load width (clock-map, 2026-12-11)
 *
 * WHY. hwtests/cd-dma3phase's N rows (a Timer 2 read, the CHCR3 store, five Timer 2 reads into v1 t3 t4 t5 t6) sample 4
 * cycles apart on every console (SCPH-7001 x3, SCPH-9001 x2: 6 10 14 18 22). This core reads 6 10 15 20 25: it charges an
 * on-die halfword read right behind another IO_PAIR_TAIL (1), from io-pairs, where 8 x `lhu t0, A; lhu t1, B` read 7.62
 * a pair on the consoles - about 5 a read. Both cannot be one flat rule. Something parts them: the registers (io-pairs
 * writes t0 again two loads later, cd-dma3phase never), the base register (io-pairs alternates two), or the count.
 *
 * WHAT IT DOES. Interrupts off, cached code (each case run twice, the second kept), Timer 2 at the system clock, eight
 * passes. Every case is one asm block: lui t9, 1F80h, then a chain of on-die loads with no other instruction between,
 * then the captured values stored. A row prints the Timer 2 differences between captured reads, min..max over the passes:
 *   D5    lhu x5 into v1 t3 t4 t5 t6 (all captured)                       - cd-dma3phase's chain, no store before
 *   D5S   lhu a2; sw zero, CHCR3; lhu x5 into v1 t3 t4 t5 t6               - cd-dma3phase's N row as it runs there
 *   Dn    lhu a2, n-2 middle reads into distinct t-registers, lhu a3      - first-to-last, n = 2..8
 *   A6    lhu a2; lhu t0 t1 t0 t1; lhu a3                                 - io-pairs' register pattern, one base
 *   A6B   as A6 with the middle reads alternating bases t8 / t9            - io-pairs' own shape (two bases)
 *   S6    lhu a2; lhu t0 x4; lhu a3                                       - one register
 *   R6    lhu a2; lhu t3 t4 t5 t3; lhu a3                                 - a register written three loads before
 *   I6    lhu a2; 4 x lhu I_STAT into t3..t6; lhu a3                      - other on-die reads in the middle
 *   W6    lw x6 into a2 t3 t4 t5 t6 a3 (Timer 2 as words)                 - word loads
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. A chain that costs 4 a read reads 4 (n-1) first to last; 5 a read from the second, 4 + 5 (n-2).
 *
 * THE RULE: run it here first: `node hwtests/run.js io-chain5`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static uint16_t g_o[8];

#define CLOB "v1", "a2", "a3", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory"
#define PRE ".set noreorder\n lui $t9, 0x1F80\n addiu $t8, $t9, 0\n nop\n nop\n"
#define T2(r) " lhu $" #r ", 0x1120($t9)\n"
#define T2B(r) " lhu $" #r ", 0x1120($t8)\n"
#define IS(r) " lhu $" #r ", 0x1070($t9)\n"
#define W2(r) " lw $" #r ", 0x1120($t9)\n"
#define POST2 " nop\n nop\n sh $a2, 0(%0)\n sh $a3, 2(%0)\n .set reorder\n"
#define CASE(name, body, post) static void __attribute__((noinline, aligned(64))) name(uint16_t* o) { __asm__ volatile(PRE body post :: "r"(o) : CLOB); }

CASE(cD5, T2(v1) T2(t3) T2(t4) T2(t5) T2(t6),
     " nop\n nop\n sh $v1, 0(%0)\n sh $t3, 2(%0)\n sh $t4, 4(%0)\n sh $t5, 6(%0)\n sh $t6, 8(%0)\n .set reorder\n")
CASE(cD5S, T2(a2) " sw $zero, 0x10B8($t9)\n" T2(v1) T2(t3) T2(t4) T2(t5) T2(t6),
     " nop\n nop\n sh $a2, 0(%0)\n sh $v1, 2(%0)\n sh $t3, 4(%0)\n sh $t4, 6(%0)\n sh $t5, 8(%0)\n sh $t6, 10(%0)\n .set reorder\n")
CASE(cD2, T2(a2) T2(a3), POST2)
CASE(cD3, T2(a2) T2(t0) T2(a3), POST2)
CASE(cD4, T2(a2) T2(t0) T2(t1) T2(a3), POST2)
CASE(cD5b, T2(a2) T2(t0) T2(t1) T2(t2) T2(a3), POST2)
CASE(cD6, T2(a2) T2(t0) T2(t1) T2(t2) T2(t3) T2(a3), POST2)
CASE(cD7, T2(a2) T2(t0) T2(t1) T2(t2) T2(t3) T2(t4) T2(a3), POST2)
CASE(cD8, T2(a2) T2(t0) T2(t1) T2(t2) T2(t3) T2(t4) T2(t5) T2(a3), POST2)
CASE(cA6, T2(a2) T2(t0) T2(t1) T2(t0) T2(t1) T2(a3), POST2)
CASE(cA6B, T2(a2) T2B(t0) T2(t1) T2B(t0) T2(t1) T2(a3), POST2)
CASE(cS6, T2(a2) T2(t0) T2(t0) T2(t0) T2(t0) T2(a3), POST2)
CASE(cR6, T2(a2) T2(t3) T2(t4) T2(t5) T2(t3) T2(a3), POST2)
CASE(cI6, T2(a2) IS(t3) IS(t4) IS(t5) IS(t6) T2(a3), POST2)
CASE(cW6, W2(a2) W2(t3) W2(t4) W2(t5) W2(t6) W2(a3), POST2)

struct Case { const char* name; void (*f)(uint16_t*); int n; };   /* n: values captured (2 = first and last) */
static const Case cases[] = {
    { "D5", cD5, 5 }, { "D5S", cD5S, 6 },
    { "D2", cD2, 2 }, { "D3", cD3, 2 }, { "D4", cD4, 2 }, { "D5n", cD5b, 2 }, { "D6", cD6, 2 }, { "D7", cD7, 2 }, { "D8", cD8, 2 },
    { "A6", cA6, 2 }, { "A6B", cA6B, 2 }, { "S6", cS6, 2 }, { "R6", cR6, 2 }, { "I6", cI6, 2 }, { "W6", cW6, 2 },
};
#define NCASE (int)(sizeof(cases) / sizeof(cases[0]))
#define PASSES 8

int main() {
    printf("\ncpu/io-chain5\n");
    printf("On-die reads back to back (Timer 2 at the system clock), each case's captured reads' differences, min..max over\n");
    printf("%d passes of warm cached code. No assertions - compare against your emulator.\n\n", PASSES);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    static int lo[NCASE][8], hi[NCASE][8];
    for (int c = 0; c < NCASE; c++) for (int k = 0; k < 8; k++) { lo[c][k] = 1 << 30; hi[c][k] = -(1 << 30); }
    for (int p = 0; p < PASSES; p++)
        for (int c = 0; c < NCASE; c++) {
            cases[c].f(g_o); cases[c].f(g_o);   /* the second run warm */
            for (int k = 1; k < cases[c].n; k++) {
                const int d = (uint16_t)(g_o[k] - g_o[k - 1]);
                if (d < lo[c][k]) lo[c][k] = d; if (d > hi[c][k]) hi[c][k] = d;
            }
        }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int c = 0; c < NCASE; c++) {
        printf("  %-4s", cases[c].name);
        for (int k = 1; k < cases[c].n; k++) { if (lo[c][k] == hi[c][k]) printf(" %d", lo[c][k]); else printf(" %d..%d", lo[c][k], hi[c][k]); }
        printf("\n");
    }
    printf("\ncpu/io-chain5: Done.\n");
    for (;;) VSync(0);
}
