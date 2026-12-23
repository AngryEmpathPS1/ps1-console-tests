/*
 * bus/bus-coldstep - forty real bus steps of the scoreboard's open rounds, each alone and in cold code, with every subset of its reads. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldop, coldop2 and coldop3 gave two causes for the cold bus steps' errors; with both in, most steps of the ladder are still wrong. The steps themselves, then: the fuzzer's own
 * words and delay values (steps.h, made by gen.js), taken apart as zero-reach did.
 *
 * WHAT IT DOES. Interrupts off, FlushCache before every run. s1 = 1F801000h, the step's register is loaded with the delay register's value at word 2; k0 = Timer 2 at word 8; the step's words from
 * word 16 + its own place in the line; 2 no-ops; k1 = Timer 2. A read left out is a no-op. The delay registers are put back after every run.
 *   P id V v : k1 - k0 for each subset of the reads (bit 0 = the first read; 2 to the reads' number values), the least of 8 cold runs
 *   V 1: the step's delay value is stored; 0: the register's own value is (the set store carries it), so only the accesses differ from V 1 by the value
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldstep`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include "steps.h"
extern "C" { void ip_flush(void); uint32_t cs_call(void* f); }
__asm__(".text\n.set push\n.set noreorder\n.set noat\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
    ".global cs_call\ncs_call:\n  addiu $sp, $sp, -48\n  sw $ra, 40($sp)\n  sw $s0, 0($sp)\n  sw $s1, 4($sp)\n  sw $s2, 8($sp)\n  sw $s3, 12($sp)\n  sw $s4, 16($sp)\n  sw $s5, 20($sp)\n  sw $s6, 24($sp)\n  sw $s7, 28($sp)\n  sw $fp, 32($sp)\n  sw $gp, 36($sp)\n  jalr $a0\n  nop\n"
    "  lw $ra, 40($sp)\n  lw $s0, 0($sp)\n  lw $s1, 4($sp)\n  lw $s2, 8($sp)\n  lw $s3, 12($sp)\n  lw $s4, 16($sp)\n  lw $s5, 20($sp)\n  lw $s6, 24($sp)\n  lw $s7, 28($sp)\n  lw $fp, 32($sp)\n  lw $gp, 36($sp)\n  jr $ra\n  addiu $sp, $sp, 48\n.set pop\n");
static uint32_t code[96] __attribute__((aligned(256)));
static const int NS = sizeof(ST) / sizeof(ST[0]);
static uint16_t res[NS][2][8];
static void gen(const Step& s, int v, int mask) {
    int n = 0;
    code[n++] = 0x3C111F80u; code[n++] = 0x36311000u;   /* s1 = 1F801000h, the fuzzer's base */
    code[n++] = 0x8E200000u | ((uint32_t)s.drt << 16) | s.dreg;
    while (n < 8) code[n++] = 0;
    code[n++] = 0x963A0120u;                       /* lhu k0, 120h(s1): Timer 2 */
    while (n < 16 + s.from) code[n++] = 0;
    const int at = n;
    for (int i = 0; i < s.n; i++) code[n++] = s.w[i];
    if (!v) code[at + s.set] = (code[at + s.set] & ~0x001F0000u) | ((uint32_t)s.drt << 16);
    for (int i = 0; i < s.nr; i++) if (!(mask >> i & 1)) code[at + s.r[i]] = 0;
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x963B0120u;                       /* lhu k1, 120h(s1) */
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = 0x037A1023u;
    while (n < 64) code[n++] = 0;
}
int main() {
    printf("\nbus/bus-coldstep\n");
    printf("%d real bus steps alone in cold code, every subset of their reads: P id V v, Timer 2 for subset 0, 1, 2 ..., the least of 8 cold runs.\n", NS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    uint32_t kd[9];
    for (int i = 0; i < 9; i++) kd[i] = read32(0x1F801000u + 4 * i);
    for (int s = 0; s < NS; s++) for (int v = 0; v < 2; v++) for (int m = 0; m < 1 << ST[s].nr; m++) {
        gen(ST[s], v, m);
        uint16_t l = 0xFFFF;
        for (int i = 0; i < 8; i++) {
            for (volatile int d = 0; d < i; d++) {}
            ip_flush();
            const uint16_t t = (uint16_t)cs_call(code);
            write32(0x1F801000u + ST[s].dreg, kd[ST[s].dreg >> 2]);
            if (t < l) l = t;
        }
        res[s][v][m] = l;
    }
    int bad = 0;
    for (int i = 0; i < 9; i++) if (read32(0x1F801000u + 4 * i) != kd[i]) bad++;
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("delay registers not as found: %d\n", bad);
    for (int s = 0; s < NS; s++) for (int v = 0; v < 2; v++) {
        printf("  P %s V %d ", ST[s].id, v);
        for (int m = 0; m < 1 << ST[s].nr; m++) printf(" %d", res[s][v][m]);
        printf("\n");
    }
    printf("\nbus/bus-coldstep: Done.\n");
    for (;;) VSync(0);
}
