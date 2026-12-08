/*
 * cpu/cpu-memctrl-line2 - the fuzz host's first setup reads (the seven memory-control words 1F801008h-1F801020h, each `lw; sw; sw`
 * as gcc laid them out), run cold and warm from each word of a cache line at 16 refresh phases (the cold-io session, 2026-12-08)
 *
 * WHY. hwtests/fuzz-host-walk: those seven reads were 5 and 15 cycles SHORT in the core on two builds of the host, while the stretches
 * after them parted the other way, and the sign flipped with the layout - so where the code sits in its lines may be what decides it
 * (main, 2026-12-08). land_coldio's burst pass (CB_IOBST) traded the two builds (STATUS, "The fuzz host's start on the SCPH-7001").
 * This test parts the register's cost (warm), the line fills (cold) and the line position (w).
 *
 * WHAT IT DOES. Per row: Timer 2 aligned to refresh phase p (0, 16 ... 240; its period 49,152); then, timed by Timer 2, from word w
 * of a line (w nops before, outside the timing):
 *   H (the host's shape): 7 x { lw v0, <1F801008h + 4i>; sw t5, RAM; sw v0, RAM }
 *   R (the reads alone):  7 x { lw v0, <1F801008h + 4i>; nop; nop }
 * c 0: the code made cold first (a block aliasing it in the I-cache runs; the timing code stays cached); c 1: the same row again at
 * once, its lines in. The stores go to a RAM buffer.
 *
 * READ IT LIKE THIS. R pass shape w c p d: d Timer 2 counts from the read before the first instruction to the one after the last.
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/cpu-memctrl-line2.exe --emu`.
 *
 * LINE2 (the same day): cpu-memctrl-line ran its warm row from C after the cold one, and main()'s loop sits on cache lines 24h-27h -
 * the w 2 variant's - so its warm row refetched four lines on the console (+24) and the core (+43) alike (an instrument fault, found
 * with a dump of the core's valid bits). Here ml_pair runs the cold row and the warm one back to back in the timing code (block A),
 * nothing else between them.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define T2_TGT   0x1F801128u
#define NP 16

extern "C" {
uint32_t ml_trial(volatile uint16_t *t2, uint32_t target, uint32_t go, uint32_t *data);
void ml_pair(volatile uint16_t *t2, uint32_t target, uint32_t go, uint32_t *data);
extern char ml_P[], ml_T[], ml_A[], ml_Aend[];
extern char ml_v0_go[], ml_v1_go[], ml_v2_go[], ml_v3_go[], ml_v4_go[], ml_v5_go[], ml_v6_go[], ml_v7_go[];
uint32_t mlData[8][20] __attribute__((aligned(16)));   /* [0] 1 = make the code cold first; [3] the warm-up align's target; [4..] the stores */
}

/* one variant, 256 bytes from a 256-byte boundary: w nops, then the timed body; sh 0 = H, 1 = R */
#define ML_ONE(i) \
    "  lw $v0, -0x118 + 4 * " #i "($t8)\n" \
    "  .if \\sh\n  nop\n  nop\n  .else\n  sw $t5, 16 + 8 * " #i "($a3)\n  sw $v0, 20 + 8 * " #i "($a3)\n  .endif\n"
__asm__(
    ".set push\n.set noreorder\n.set noat\n"
    ".macro MLV name, w, sh\n"
    "  .balign 256\n"
    "\\name\\()_base:\n"
    "  .rept 4 + \\w\n  nop\n  .endr\n"
    ".global \\name\\()_go\n\\name\\()_go:\n"
    "  lhu $t4, 0($t8)\n"
    ML_ONE(0) ML_ONE(1) ML_ONE(2) ML_ONE(3) ML_ONE(4) ML_ONE(5) ML_ONE(6)
    "  lhu $t6, 0($t8)\n  nop\n"
    "  subu $v0, $t6, $t4\n  jr $t9\n  andi $v0, $v0, 0xFFFF\n"
    ".endm\n"
    /* P: the eight variants (2 KB from a 4 KB boundary: cache lines 0-127). go is word w of the line after the base's first */
    ".text\n.balign 4096\n.global ml_P\nml_P:\n"
    "MLV ml_v0, 0, 0\n"
    "MLV ml_v1, 1, 0\n"
    "MLV ml_v2, 2, 0\n"
    "MLV ml_v3, 3, 0\n"
    "MLV ml_v4, 0, 1\n"
    "MLV ml_v5, 1, 1\n"
    "MLV ml_v6, 2, 1\n"
    "MLV ml_v7, 3, 1\n"
    /* T: 4 KB on, the same cache lines - run straight through, every line of P is out */
    ".balign 4096\n.global ml_T\nml_T:\n"
    "  .rept 512\n  nop\n  .endr\n  jr $ra\n  nop\n"
    /* A: the timing code, from 900h in its 4 KB (cache lines 144 on, clear of P and T); ml_align is the fuzz host's fz_align */
    ".balign 4096\n.skip 0x900\n.global ml_A\nml_A:\n"
    "ml_align:\n"
    "  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n"
    "  bltz $t1, 3f\n  nop\n"
    "  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "ml_slide:\n  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    /* ml_trial(T2, target, go, data): P out if data[0] (T); the slide run whole and the align run once to data[3] so all their lines
     * are in; the align to target; into the variant, whose last instruction returns to the caller through t9 */
    ".global ml_trial\nml_trial:\n"
    "  move $t9, $ra\n  move $t8, $a0\n  move $v1, $a2\n  move $a2, $a1\n"
    "  lw $t5, 0($a3)\n  nop\n  beqz $t5, 4f\n  nop\n"
    "  jal ml_T\n  nop\n"
    "4:\n  jal ml_slide\n  nop\n"
    "  lw $a1, 12($a3)\n  jal ml_align\n  nop\n"
    "  move $a1, $a2\n  jal ml_align\n  nop\n"
    "  jr $v1\n  nop\n"
    /* ml_pair(T2, target, go, data): the row cold (data[0] 1: T first) into data[1], then at once warm (2,048 counts on, the same refresh
     * phase) into data[2] - only block A runs between them */
    ".global ml_pair\nml_pair:\n"
    "  addiu $sp, $sp, -16\n  sw $ra, 0($sp)\n  sw $s0, 4($sp)\n  sw $s1, 8($sp)\n  sw $s2, 12($sp)\n"
    "  move $s0, $a0\n  move $s1, $a1\n  move $s2, $a2\n"
    "  li $t0, 1\n  sw $t0, 0($a3)\n"
    "  jal ml_trial\n  nop\n"
    "  sw $v0, 4($a3)\n  sw $0, 0($a3)\n"
    "  addiu $t0, $s1, 1024\n  sw $t0, 12($a3)\n"
    "  move $a0, $s0\n  addiu $a1, $s1, 2048\n  move $a2, $s2\n"
    "  jal ml_trial\n  nop\n"
    "  sw $v0, 8($a3)\n"
    "  lw $ra, 0($sp)\n  lw $s0, 4($sp)\n  lw $s1, 8($sp)\n  lw $s2, 12($sp)\n  jr $ra\n  addiu $sp, $sp, 16\n"
    ".global ml_Aend\nml_Aend:\n"
    ".set pop\n");

static uint32_t res[2][8][2][NP];

int main() {
    printf("\ncpu/cpu-memctrl-line2\n");
    printf("R pass shape w c p d: the fuzz host's seven memory-control reads (H: lw; sw; sw as gcc laid them, R: the reads alone) from\n");
    printf("word w of a line, c 0 cold / c 1 warm, at refresh phase p; d Timer 2 counts. No assertions.\n\n");
    const char *go[8] = { ml_v0_go, ml_v1_go, ml_v2_go, ml_v3_go, ml_v4_go, ml_v5_go, ml_v6_go, ml_v7_go };
    const uint32_t pI = ((uint32_t)ml_P >> 4) & 0xFF, tI = ((uint32_t)ml_T >> 4) & 0xFF, aI = ((uint32_t)ml_A >> 4) & 0xFF, aE = (((uint32_t)ml_Aend + 15) >> 4) & 0xFF;
    const bool ok = pI == tI && aI >= pI + 129 && aE > aI && (((uint32_t)go[1] >> 2) & 3) == 1 && (((uint32_t)go[3] >> 2) & 3) == 3;
    printf("LAYOUT P %x T %x A %x-%x go0 %x go3 %x %s\n", (uint32_t)ml_P, (uint32_t)ml_T, (uint32_t)ml_A, (uint32_t)ml_Aend, (uint32_t)go[0], (uint32_t)go[3], ok ? "OK" : "BAD");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), g2 = read16(T2_TGT);
    write16(T2_TGT, 49150);                    /* a period of 49,152 = 192 x 256: the refresh phase holds against the count (fuzz host) */
    write16(T2_MODE, 0x0008);
    volatile uint16_t *t2 = (volatile uint16_t *)T2_COUNT;
    for (int pass = 0; pass < 2; pass++)
        for (int v = 0; v < 8; v++)
            for (int p = 0; p < NP; p++)
                {
                    /* the pair never across Timer 2's reset: no base in the last 6,144 counts (the warm row aligns 2,048 on) */
                    uint32_t base = (((uint32_t)*t2 + 8000u) % 49152u) & ~0xFFu; if (base >= 49152u - 6144u) base = 256;
                    const uint32_t tg = base | (uint32_t)(p * 16);
                    mlData[v][3] = (tg + 49152u - 1024u) % 49152u;
                    ml_pair(t2, tg, (uint32_t)go[v], mlData[v]);
                    res[pass][v][0][p] = mlData[v][1]; res[pass][v][1][p] = mlData[v][2];
                }
    write16(T2_TGT, g2);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int pass = 0; pass < 2; pass++)
        for (int v = 0; v < 8; v++)
            for (int c = 0; c < 2; c++)
                for (int p = 0; p < NP; p++) printf("R %d %c %d %d %d %u\n", pass, (v >> 2) ? 'R' : 'H', v & 3, c, p * 16, res[pass][v][c][p]);
    printf("\ncpu/cpu-memctrl-line2: Done.\n");
    for (;;) VSync(0);
}
