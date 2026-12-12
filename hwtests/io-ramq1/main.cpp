/*
 * cpu/io-ramq1 - a RAM load right behind queued stores: on-die DMA register stores, RAM stores, both (clock-map, 2026-12-12)
 *
 * WHY. hwtests/cd-dma3phase's row loop goes from its last Timer 2 read to the next row's first through six `sh` to RAM, the loop
 * branch, `sw DMA3 MADR; ori; sw DMA3 BCR`, then `lbu` of a RAM table whose value `sll` uses two on. The CD session's offline fit
 * (60 sectors, mean |err| 0.31 a row at 47 against 1.20 at 48) says that path is 47 cycles on the consoles; this core takes 48, and
 * its only multi-cycle step there is the lbu (8). Which part is the cycle: the RAM stores' drain, the on-die stores', or the load?
 *
 * WHAT IT DOES. Interrupts off, cached code (each case run twice, the second kept), Timer 2 at the system clock, eight passes. Each
 * case: lui t9, 1F80h; lhu a2, Timer 2; the body; lhu a3, Timer 2. A row prints a3 - a2, min..max over the passes. Bodies (the RAM
 * table and the store area are in kseg0 RAM, cached lines not involved: the D-cache is off):
 *   N0   nothing (the instrument)
 *   L    lbu t1, tab; addiu; sll t1 (the load, its use two on)
 *   M    sw DMA3 MADR (0); L                       B    sw DMA3 MADR; ori; sw DMA3 BCR (32); L     (cd-dma3phase's own)
 *   B2   sw DMA4 MADR; ori; sw DMA4 BCR; L         (another channel's registers)
 *   BT   sw Timer 1 target; ori; sw Timer 1 target; L    (on-die, not DMA)
 *   R6   six sh to RAM; L                          R6B  six sh to RAM; addiu; bnez (not taken); addiu; B   (cd-dma3phase's whole path)
 *   BW   B with lw for lbu                         BN   B with the load's use moved 4 on (nops between)
 *   B0   B without the load (its three nops)       R6B0 R6B without the load
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-ramq1`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static uint32_t g_out[2];
static volatile uint8_t g_tab[64] __attribute__((aligned(64)));
static volatile uint16_t g_st[32] __attribute__((aligned(64)));

#define CLOB "v0", "v1", "a2", "a3", "t0", "t1", "t2", "t3", "t9", "memory"
#define PRE ".set noreorder\n lui $t9, 0x1F80\n move $t2, %1\n move $t3, %2\n nop\n nop\n lhu $a2, 0x1120($t9)\n"
#define POST " lhu $a3, 0x1120($t9)\n nop\n sw $a2, 0(%0)\n sw $a3, 4(%0)\n .set reorder\n"
#define L " lbu $t1, 0($t2)\n addiu $v0, $zero, 1\n sll $t1, $t1, 2\n"
#define LW " lw $t1, 0($t2)\n addiu $v0, $zero, 1\n sll $t1, $t1, 2\n"
#define LN " lbu $t1, 0($t2)\n addiu $v0, $zero, 1\n nop\n nop\n nop\n sll $t1, $t1, 2\n"
#define L0 " nop\n addiu $v0, $zero, 1\n sll $t0, $t0, 2\n"
#define B3 " sw $zero, 0x10B0($t9)\n ori $t0, $zero, 32\n sw $t0, 0x10B4($t9)\n"
#define B2S " sw $zero, 0x10C0($t9)\n ori $t0, $zero, 32\n sw $t0, 0x10C4($t9)\n"
#define BTS " sw $zero, 0x1118($t9)\n ori $t0, $zero, 32\n sw $t0, 0x1118($t9)\n"
#define R6 " sh $a2, 0($t3)\n sh $a2, 2($t3)\n sh $a2, 4($t3)\n sh $a2, 6($t3)\n sh $a2, 8($t3)\n sh $a2, 10($t3)\n"
#define BR " addiu $v1, $zero, 1\n beqz $v1, 9f\n addiu $v1, $v1, 1\n"
#define CASE(name, body) static void __attribute__((noinline, aligned(64))) name(uint32_t* o, volatile uint8_t* t, volatile uint16_t* st) { \
    __asm__ volatile(PRE body POST "9:\n" :: "r"(o), "r"(t), "r"(st) : CLOB); }

CASE(cN0, "")
CASE(cL, L)
CASE(cM, " sw $zero, 0x10B0($t9)\n" L)
CASE(cB, B3 L)
CASE(cB2, B2S L)
CASE(cBT, BTS L)
CASE(cR6, R6 L)
CASE(cR6B, R6 BR B3 L)
CASE(cBW, B3 LW)
CASE(cBN, B3 LN)
CASE(cB0, B3 L0)
CASE(cR6B0, R6 BR B3 L0)

struct Case { const char* name; void (*f)(uint32_t*, volatile uint8_t*, volatile uint16_t*); };
static const Case cases[] = {
    { "N0", cN0 }, { "L", cL }, { "M", cM }, { "B", cB }, { "B2", cB2 }, { "BT", cBT },
    { "R6", cR6 }, { "R6B", cR6B }, { "BW", cBW }, { "BN", cBN }, { "B0", cB0 }, { "R6B0", cR6B0 },
};
#define NCASE (int)(sizeof(cases) / sizeof(cases[0]))
#define PASSES 8

int main() {
    printf("\ncpu/io-ramq1\n");
    printf("A RAM load behind queued on-die / RAM stores (Timer 2 at the system clock around the body), min..max over %d passes\n", PASSES);
    printf("of warm cached code. No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    const uint16_t prevT1 = initTimer(1, 0);
    EnterCriticalSection();
    static int lo[NCASE], hi[NCASE];
    for (int c = 0; c < NCASE; c++) { lo[c] = 1 << 30; hi[c] = -(1 << 30); }
    for (int p = 0; p < PASSES; p++)
        for (int c = 0; c < NCASE; c++) {
            cases[c].f(g_out, g_tab + 4 * (p & 3), g_st); cases[c].f(g_out, g_tab + 4 * (p & 3), g_st);   /* the second run warm; word-aligned for BW's lw */
            const int d = (uint16_t)(g_out[1] - g_out[0]);
            if (d < lo[c]) lo[c] = d; if (d > hi[c]) hi[c] = d;
        }
    /* DMA3 / DMA4 MADR and BCR were written with no CHCR start: nothing runs. */
    ExitCriticalSection();
    restoreTimer(1, prevT1);
    restoreTimer(2, prevT2);
    for (int c = 0; c < NCASE; c++) {
        printf("  %-5s", cases[c].name);
        if (lo[c] == hi[c]) printf(" %d\n", lo[c]); else printf(" %d..%d\n", lo[c], hi[c]);
    }
    printf("\ncpu/io-ramq1: Done.\n");
    for (;;) VSync(0);
}
