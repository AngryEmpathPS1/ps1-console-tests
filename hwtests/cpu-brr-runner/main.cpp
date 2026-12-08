/*
 * cpu/cpu-brr-runner - the fuzz host's start, taken apart: is a branch fixup left over from a backward jal (the runner's jump into
 * the host) paid later, at the next cache hit, or not at all? (the cold-io session, 2026-12-08)
 *
 * WHY. land_brrm (v0.377.416) lets a branch to a MISSING target with the delay slot's load still due leave the line-fill fixup unpaid,
 * from golf's rows (forward, slot word 3, the load >= 4 cycles off). The fuzz host's refresh reading moved 232 -> 239 with it (the
 * consoles: 225 on all 30 runs) through ONE such fixup outside that shape: hwtests/runner's jal 80182114h -> 80180090h (backward,
 * target word 0, slot word 2, three stack loads before it, the last 3 cycles off), charged 199 cycles later at the first hit of the
 * host's BSS-clear loop (STATUS, the ADDED paragraph under v0.377.416's land_brrm entry). This test runs that shape cold and times it.
 *
 * WHAT IT DOES. Per row: the variant's code made cold (a block aliasing it in the I-cache runs first; the timing code stays cached),
 * Timer 2 aligned to a refresh phase p (0, 16 ... 240 of its 256-cycle grid; Timer 2's period is 49,152), then, timed by Timer 2:
 *   lhu T2 / lw t0 / lw t1 / lw t2 (RAM) / k nops / jal STUB (backward, the stub at word 0 of a far line) / nop (slot word 2)
 *   STUB: or / or / jalr t2 (the loaded address) / nop
 *   ENTRY (word 1): addiu sp / sw / sw | sw / sw / or / or | nop / nop / jal LOOP (forward, far) / nop
 *   LOOP setup (word 2): lui / addiu | lui / addiu | L: sb $0 (or an ALU nop) / slt | bnez L / addiu (256 turns) | lhu T2
 * k 0 is the runner's own spacing (lw at words 2, 3, 0, jal at word 1); k 1-3 move the loads earlier with the jal fixed at word 1.
 * S 0: the host's byte-store loop; S 1: the same loop with addu $0 for the sb (no store, the fixup alone).
 *
 * READ IT LIKE THIS. R pass S k p d: d Timer 2 counts (system clock) from the first read to the last. Pass 0 and pass 1 alike.
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/cpu-brr-runner.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define T2_TGT   0x1F801128u
#define NP 16

extern "C" {
uint32_t rs_trial(volatile uint16_t *t2, uint32_t target, uint32_t go, uint32_t *data);
extern char rs_P[], rs_T[], rs_A[], rs_Aend[];
extern char rs_v0_go[], rs_v1_go[], rs_v2_go[], rs_v3_go[], rs_v4_go[], rs_v5_go[], rs_v6_go[], rs_v7_go[];
extern char rs_v0_en[], rs_v1_en[], rs_v2_en[], rs_v3_en[], rs_v4_en[], rs_v5_en[], rs_v6_en[], rs_v7_en[];
uint8_t rsBuf[256] __attribute__((aligned(16)));
uint32_t rsData[8][4] __attribute__((aligned(16)));
}


/* one variant, 256 bytes from a 256-byte boundary: ws the start word that puts the jal at word 1 of its line; st 0 the sb, 1 an ALU nop */
__asm__(
    ".set push\n.set noreorder\n.set noat\n"
    ".macro RSV name, k, ws, st\n"
    "  .balign 256\n"
    "\\name\\()_base:\n"
    "  or $t3, $t1, $0\n  or $t5, $t0, $0\n  jalr $t2\n  nop\n"
    "  .skip 0x10 + \\ws * 4\n"
    ".global \\name\\()_go\n\\name\\()_go:\n"
    "  lhu $t4, 0($t8)\n  lw $t0, 0($a3)\n  lw $t1, 4($a3)\n  lw $t2, 8($a3)\n"
    "  .rept \\k\n  nop\n  .endr\n"
    "  jal \\name\\()_base\n  nop\n"
    "  .skip 0x44 - (\\ws + 6 + \\k) * 4\n"
    ".global \\name\\()_en\n\\name\\()_en:\n"
    "  addiu $sp, $sp, -32\n  sw $s1, 20($sp)\n  sw $s0, 16($sp)\n"
    "  sw $ra, 28($sp)\n  sw $s2, 24($sp)\n  or $s1, $a0, $0\n  or $s0, $a1, $0\n"
    "  nop\n  nop\n  jal \\name\\()_bss\n  nop\n"
    "  .skip 0x28\n"
    "\\name\\()_bss:\n"
    "  lui $a0, %hi(rsBuf)\n  addiu $a0, $a0, %lo(rsBuf)\n  lui $a1, %hi(rsBuf + 256)\n  addiu $a1, $a1, %lo(rsBuf + 256)\n"
    "\\name\\()_L:\n"
    "  .if \\st\n  addu $0, $0, $0\n  .else\n  sb $0, 0($a0)\n  .endif\n"
    "  slt $1, $a0, $a1\n  bnez $1, \\name\\()_L\n  addiu $a0, $a0, 1\n"
    "  lhu $t6, 0($t8)\n  nop\n"
    "  subu $v0, $t6, $t4\n  andi $v0, $v0, 0xFFFF\n  lw $s1, 20($sp)\n  lw $s0, 16($sp)\n"
    "  lw $s2, 24($sp)\n  addiu $sp, $sp, 32\n  jr $t9\n  nop\n"
    ".endm\n"
    /* P: the eight variants (2 KB from a 4 KB boundary: cache lines 0-127) */
    ".text\n.balign 4096\n.global rs_P\nrs_P:\n"
    "RSV rs_v0, 0, 1, 0\n"
    "RSV rs_v1, 1, 0, 0\n"
    "RSV rs_v2, 2, 3, 0\n"
    "RSV rs_v3, 3, 2, 0\n"
    "RSV rs_v4, 0, 1, 1\n"
    "RSV rs_v5, 1, 0, 1\n"
    "RSV rs_v6, 2, 3, 1\n"
    "RSV rs_v7, 3, 2, 1\n"
    /* T: 4 KB on, the same cache lines - run straight through, every line of P is out */
    ".balign 4096\n.global rs_T\nrs_T:\n"
    "  .rept 512\n  nop\n  .endr\n  jr $ra\n  nop\n"
    /* A: the timing code, from 900h in its 4 KB (cache lines 144 on, clear of P and T). rs_align is the fuzz host's fz_align
     * (hwtests/fuzz-all/main.cpp: a spin to within 240 counts, one more read, a slide down 256 cached nops; bounded) */
    ".balign 4096\n.skip 0x900\n.global rs_A\nrs_A:\n"
    "rs_align:\n"
    "  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n"
    "  bltz $t1, 3f\n  nop\n"
    "  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "rs_slide:\n  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    /* rs_trial(T2, target, go, data): P out (T); the slide run whole and the align run once to data[3] (1,024 counts earlier) so
     * every line of both is in; the align to target; into the variant, whose last instruction returns to the caller through t9 */
    ".global rs_trial\nrs_trial:\n"
    "  move $t9, $ra\n  move $t8, $a0\n  move $v1, $a2\n  move $a2, $a1\n"
    "  jal rs_T\n  nop\n"
    "  jal rs_slide\n  nop\n"
    "  lw $a1, 12($a3)\n  jal rs_align\n  nop\n"
    "  move $a1, $a2\n  jal rs_align\n  nop\n"
    "  jr $v1\n  nop\n"
    ".global rs_Aend\nrs_Aend:\n"
    ".set pop\n");

static uint32_t res[2][8][NP];

int main() {
    printf("\ncpu/cpu-brr-runner\n");
    printf("R pass S k p d: the runner's jal into the host (backward, target word 0, slot word 2, k nops after its three loads) run cold\n");
    printf("into a host-like entry and loop (S 0 byte stores, S 1 none) at refresh phase p; d Timer 2 counts. No assertions.\n\n");
    const char *go[8] = { rs_v0_go, rs_v1_go, rs_v2_go, rs_v3_go, rs_v4_go, rs_v5_go, rs_v6_go, rs_v7_go };
    const char *en[8] = { rs_v0_en, rs_v1_en, rs_v2_en, rs_v3_en, rs_v4_en, rs_v5_en, rs_v6_en, rs_v7_en };
    /* the layout this test rests on: P and T on the same cache lines, A on none of theirs */
    const uint32_t pI = ((uint32_t)rs_P >> 4) & 0xFF, tI = ((uint32_t)rs_T >> 4) & 0xFF, aI = ((uint32_t)rs_A >> 4) & 0xFF, aE = (((uint32_t)rs_Aend + 15) >> 4) & 0xFF;
    const bool ok = pI == tI && aI >= pI + 129 && aE > aI;
    printf("LAYOUT P %x T %x A %x-%x go0 %x en0 %x %s\n", (uint32_t)rs_P, (uint32_t)rs_T, (uint32_t)rs_A, (uint32_t)rs_Aend, (uint32_t)go[0], (uint32_t)en[0], ok ? "OK" : "BAD");
    for (int v = 0; v < 8; v++) { rsData[v][0] = 0; rsData[v][1] = 0; rsData[v][2] = (uint32_t)en[v]; }
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), g2 = read16(T2_TGT);
    write16(T2_TGT, 49150);                    /* a period of 49,152 = 192 x 256: the refresh phase holds against the count (fuzz host) */
    write16(T2_MODE, 0x0008);
    volatile uint16_t *t2 = (volatile uint16_t *)T2_COUNT;
    for (int pass = 0; pass < 2; pass++)
        for (int v = 0; v < 8; v++)
            for (int p = 0; p < NP; p++) {
                /* the row's ~1,150 counts never across Timer 2's reset: no base in the last 4,096 counts */
                uint32_t base = (((uint32_t)*t2 + 8000u) % 49152u) & ~0xFFu; if (base >= 49152u - 4096u) base = 256;
                const uint32_t tg = base | (uint32_t)(p * 16);
                rsData[v][3] = (tg + 49152u - 1024u) % 49152u;
                res[pass][v][p] = rs_trial(t2, tg, (uint32_t)go[v], rsData[v]);
            }
    write16(T2_TGT, g2);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int pass = 0; pass < 2; pass++)
        for (int v = 0; v < 8; v++)
            for (int p = 0; p < NP; p++) printf("R %d %d %d %d %u\n", pass, v >> 2, v & 3, p * 16, res[pass][v][p]);
    printf("\ncpu/cpu-brr-runner: Done.\n");
    for (;;) VSync(0);
}
