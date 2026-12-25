/*
 * cpu/rom-clock - the clock inside the BIOS's own printf, instruction by instruction (clock-map, 2026-12-23)
 *
 * WHY. hwtests/print-cost: one printf(".") takes 2,460 cycles on the SCPH-7001 and 1001, 2,466 in the emulator with everything under it (the character's own path) right. The rest
 * is ROM code, which nothing can be put into. The CPU's own breakpoint can stop at any instruction without touching it (cop0 BPC / DCIC, the vector at 80000040h).
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock, read in cached code; BPC armed on one address; printf called through A0h(3Fh). At the address the CPU goes to 80000040h
 * (its line kept in the cache: each trial breaks once on the way in), which reads Timer 2, disarms and goes back. The addresses are the ones the call runs, in the order they
 * are first run (list.h). 16 trials each: the commonest value, and the fastest behind a / where it is lower.
 *
 * READ IT LIKE THIS. D n address : clock at printf("."), E the same at printf("%s", "."). T n : the whole call for a string of n dots, format and %s. The step from row to row is
 * what the instruction took. ROM words are compared first: "rom 0" says this BIOS has the code the list was made from; anything else and the rows mean nothing.
 * There are no assertions - compare against your emulator.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include "list.h"

extern "C" { uint32_t rc_run(uint32_t bpc, const char* fmt, const char* arg); void rc_vec(); void rc_flush(); }
/* a0 the address (0: none), a1 the format, a2 its argument. Back: the clock at the break in the low half, the whole call's in the high half */
__asm__(".text\n.set push\n.set noreorder\n.set noat\n.balign 4096\n.space 1024\n.global rc_run\nrc_run:\n"
        "  addiu $sp, $sp, -48\n  sw $ra, 44($sp)\n  sw $s0, 40($sp)\n  sw $s1, 36($sp)\n  sw $s2, 32($sp)\n  move $s1, $a0\n  lui $s2, 0x1F80\n"
        "  li $t0, -1\n  mtc0 $t0, $11\n  la $t1, 1f\n  mtc0 $t1, $3\n  lui $t2, 0xE180\n  nop\n  mtc0 $t2, $7\n  nop\n  nop\n  nop\n  nop\n1:  nop\n  nop\n  nop\n"
        "  move $k1, $zero\n  mtc0 $s1, $3\n  move $a0, $a1\n  move $a1, $a2\n  li $t3, 0xA0\n  li $t1, 0x3F\n  beqz $s1, 2f\n  nop\n  mtc0 $t2, $7\n2:  nop\n  nop\n  nop\n  nop\n  nop\n  nop\n  nop\n  nop\n"
        "  lhu $s0, 0x1120($s2)\n  nop\n  jalr $t3\n  nop\n  lhu $v0, 0x1120($s2)\n  mtc0 $zero, $7\n  subu $v0, $v0, $s0\n  sll $v0, $v0, 16\n  subu $v1, $k1, $s0\n  andi $v1, $v1, 0xFFFF\n  or $v0, $v0, $v1\n"
        "  lw $ra, 44($sp)\n  lw $s0, 40($sp)\n  lw $s1, 36($sp)\n  lw $s2, 32($sp)\n  jr $ra\n  addiu $sp, $sp, 48\n"
        ".global rc_flush\nrc_flush:\n  li $t2, 0xA0\n  jr $t2\n  li $t1, 0x44\n"
        ".balign 16\n.global rc_vec\nrc_vec:\n  lui $k0, 0x1F80\n  lhu $k1, 0x1120($k0)\n  mtc0 $zero, $7\n  mfc0 $k0, $14\n  nop\n  jr $k0\n  rfe\n  nop\n.set pop\n");

static uint16_t lo[16], hi[16];
static void show(const uint16_t* v) { int best = 0, bn = 0; uint32_t mn = 0xFFFF; for (int i = 0; i < 16; i++) { int n = 0; for (int j = 0; j < 16; j++) n += v[j] == v[i]; if (n > bn) { bn = n; best = v[i]; } if (v[i] < mn) mn = v[i]; } printf(" %d", best); if (mn < (uint32_t)best) printf("/%d", mn); }
static void go(uint32_t bpc, const char* f, const char* a) { printf("\n"); for (int i = 0; i < 16; i++) { const uint32_t r = rc_run(bpc, f, a); lo[i] = r; hi[i] = r >> 16; } printf("\n"); }

int main() {
    printf("\ncpu/rom-clock\n");
    printf("The BIOS's printf by the CPU's own breakpoint: the clock at each instruction it runs, 16 trials.\n");
    printf("No assertions - compare against your emulator.\n\n");
    initTimer(2, 0);
    EnterCriticalSection();
    volatile uint32_t* const vec = (volatile uint32_t*)0xA0000040; uint32_t old[8]; const uint32_t* const h = (const uint32_t*)(((uint32_t)rc_vec) | 0xA0000000);
    for (int i = 0; i < 8; i++) { old[i] = vec[i]; vec[i] = h[i]; }
    rc_flush();
    const uint32_t* const r = (const uint32_t*)0xBFC00DA0; uint32_t sum = 0; for (int i = 0; i < 0x2D0; i++) sum = sum * 31 + r[i];
    printf("rom %d\n", (int)(sum - ROMSUM));
    static const char dots[] = "................";
    for (int n = 1; n <= 8; n++) { go(0, dots + 16 - n, 0); printf("T %d :", n); show(hi); go(0, "%s", dots + 16 - n); printf("U %d :", n); show(hi); }
    for (uint32_t i = 0; i < sizeof listD / 4; i++) { go(listD[i], ".", 0); printf("D %d %x :", i, listD[i]); show(lo); printf(" of"); show(hi); }
    for (uint32_t i = 0; i < sizeof listE / 4; i++) { go(listE[i], "%s", "."); printf("E %d %x :", i, listE[i]); show(lo); printf(" of"); show(hi); }
    for (int i = 0; i < 8; i++) vec[i] = old[i];
    rc_flush();
    ExitCriticalSection();
    printf("\ncpu/rom-clock: Done.\n");
    for (;;) VSync(0);
}
