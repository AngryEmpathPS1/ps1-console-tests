/*
 * cpu/print-cost - what one printed character costs, layer by layer (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/refresh-walk: the consoles and the emulator have the refresh alike once a run of timed blocks has begun, but a line of 65 characters takes the
 * emulator 111 cycles of 47,365 too long, so the next block starts at another phase of the refresh. Which layer of the print path is long?
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock, the lengths kept in RAM and printed afterwards; 48 calls of each with the character '.':
 *   R  the function in the kernel's A(3Ch) entry itself (a test runner's own, or the kernel's);  A  through A(3Ch) (li t1; j A0h);  B  through B(3Dh)
 *   S  the ROM's putchar stub at BFC0D880h, if it is there (addiu t2, zero, B0h; jr t2; addiu t1, zero, 3Dh), else nothing
 *   D  printf(".");  E  printf("%s", ".");  N  an empty function: what the measuring itself costs
 * No assertions - compare against your emulator (the runner's function is part of what it measures: use the same runner).
 *
 * THE RULE: run it here first: `node hwtests/run.js print-cost`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

typedef int (*Fn)(int);
extern "C" { int pc_a(int); int pc_b(int); int pc_n(int); }
__asm__(".text\n.set push\n.set noreorder\n.balign 16\n.global pc_a\npc_a:\n  li $t2, 0xA0\n  jr $t2\n  li $t1, 0x3C\n  nop\n"
        ".global pc_b\npc_b:\n  li $t2, 0xB0\n  jr $t2\n  li $t1, 0x3D\n  nop\n.global pc_n\npc_n:\n  jr $ra\n  nop\n  nop\n  nop\n.set pop\n");

static uint16_t len[7][48] __attribute__((aligned(64)));
static void __attribute__((noinline)) go(Fn f, uint16_t* o) { volatile uint16_t* const t2 = (volatile uint16_t*)0x1F801120; for (int i = 0; i < 48; i++) { const uint16_t a = *t2; f('.'); const uint16_t b = *t2; o[i] = b - a; } }
static int pf(int) { printf("."); return 0; }
static int ps(int) { printf("%s", "."); return 0; }

int main() {
    printf("\ncpu/print-cost\n");
    printf("One printed character, layer by layer: cycles, 48 calls each.\n");
    printf("No assertions - compare against your emulator.\n\n");
    initTimer(2, 0);
    EnterCriticalSection();
    const Fn r = (Fn)((volatile uint32_t*)0x80000200)[0x3C];
    const uint32_t* const rom = (const uint32_t*)0xBFC0D880;
    const bool st = rom[0] == 0x240A00B0 && rom[1] == 0x01400008 && rom[2] == 0x2409003D;
    const Fn f[7] = { pc_n, r, pc_a, pc_b, st ? (Fn)rom : pc_n, pf, ps };
    for (int k = 0; k < 7; k++) { go(f[k], len[k]); printf("\n"); }
    static const char nm[8] = "NRABSDE";
    for (int k = 0; k < 7; k++) { uint32_t sum = 0; for (int i = 8; i < 40; i++) sum += len[k][i]; printf("%c sum %d :", nm[k], sum); for (int i = 0; i < 48; i++) printf(" %d", len[k][i]); printf("\n"); }
    ExitCriticalSection();
    printf("\ncpu/print-cost: Done.\n");
    for (;;) VSync(0);
}
