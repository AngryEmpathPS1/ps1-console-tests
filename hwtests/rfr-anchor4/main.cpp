/*
 * rfr-anchor4: THE RUNNER'S OWN START PATH, PIECE BY PIECE, MOD 256 (the clock-map session, 2026-12-04, main's ask)
 *
 * WHY. The fuzz host's anchor reads RFR 36 on every console. On the core it read 32 before land_iopost3 and 24 with it: iopost3 alone moves
 * the host's Timer 2 restart 8 cycles later (experiments/clockmap/rfranchor/FINDINGS.md, bisect.sh), along cached runner and crt0 code -
 * +2 from the lock's landing to the runner's timer restores, +3 from there into crt0's .bss clear, +2 in the clear, +1 after. rfr-anchor's own
 * align / restart / probe reads the same on the consoles, v0.377.395 and next, so the moved time is in the runner's code itself. This copies
 * it, instruction for instruction (hwtests/build/runner.exe 80182E74h-80182EBCh and 801820BCh-80182118h, the fuzz host's crt0 80015114h-
 * 800154D4h), with the test's own buffers for its RAM loads and stores, and SR kept with interrupts off.
 *
 * WHAT. Each trial: align to the refresh grid's phase X, run a prefix of the path, restart Timer 2, probe (rfr-anchor's way). A prefix's
 * length mod 256 is refR0 after S0 (nothing) less refR0 after it; the difference of two prefixes is the piece between them.
 *   P1  the runner's restore block: three loads, sh Timer 0 target; three loads; sh Timer 0 mode, Timer 1 target, Timer 1 mode; and its
 *       own sh zero to Timer 2's MODE (so the measuring restart is a second one, right behind)
 *   P2  P1, then the runner's tail to its jump: a Timer 2 read, a halfword store, a Timer 2 read, the compare, word stores, mtc0 SR (the
 *       value read first, IEc off), two nops, three argument loads
 *   P3  P2, then the jump and crt0's start: jalr into a copy of _start's prologue (four sw to the stack, two moves, lui gp, jal), its .bss
 *       clear (760 sb in the 4-instruction loop), and back
 * X = 0, 16 ... 240, each prefix twice: WARM (the path in the I-cache first) and COLD (the I-cache flushed first: crt0 runs once in a
 * test's life). One warm-up trial first. A row: X, then refR0 after S0, P1, P2, P3 warm, then cold. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" {
uint32_t rf_probe(volatile uint16_t *t2, uint32_t target, volatile uint32_t *ramWord);
void rf_align(volatile uint16_t *t2, uint32_t target);
void rf_s0(uint32_t *ctx);
void rf_p1(uint32_t *ctx);
void rf_p2(uint32_t *ctx);
void rf_p3(uint32_t *ctx);
uint32_t rf_getsr(void);
void rf_setsr(uint32_t);
void rf_flush(void);
}
/* ctx (a0): words 0-3 pointers the restore block loads through, 4 the SR value to write, 5-7 the argument words, 8.. the runner's
 * globals it stores to; ctx[16] the .bss buffer's first byte, ctx[17] its last; ctx[18] the stack for the prologue. Set up in main(). */
__asm__(
    ".text\n.set push\n.set noreorder\n.set noat\n"
    ".global rf_getsr\nrf_getsr:\n  mfc0 $v0, $12\n  jr $ra\n  nop\n"
    ".global rf_setsr\nrf_setsr:\n  mtc0 $a0, $12\n  nop\n  jr $ra\n  nop\n"
    ".global rf_align\nrf_align:\n"
    "  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n"
    "  bltz $t1, 3f\n  nop\n"
    "  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    ".global rf_probe\nrf_probe:\n"
    "  move $t9, $ra\n  jal rf_align\n  nop\n"
    "  lhu $t4, 0($a0)\n  lw $t5, 0($a2)\n  lhu $t6, 0($a0)\n  nop\n"
    "  subu $v0, $t6, $t4\n  andi $v0, $v0, 0xFFFF\n  jr $t9\n  nop\n"
    ".global rf_flush\nrf_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"   /* BIOS A(44h) FlushCache, as hwtests/cpu-brk-line */
    ".global rf_s0\nrf_s0:\n  jr $ra\n  nop\n"
    /* THE RESTORE BLOCK (runner 80182E74h-80182EB8h; its sp-relative loads are ctx's words here, its globals' halfwords ctx's too) */
    "rf_restore:\n"
    "  lw $v0, 0($a0)\n  nop\n  lhu $v1, 0($v0)\n  lui $v0, 0x1F80\n  sh $v1, 0x1108($v0)\n"
    "  lw $v1, 4($a0)\n  nop\n  lhu $a1, 0($v1)\n  lw $v1, 8($a0)\n  nop\n  lhu $t8, 2($v1)\n  lw $v1, 12($a0)\n  nop\n  lhu $v1, 2($v1)\n"
    "  sh $a1, 0x1104($v0)\n  sh $t8, 0x1118($v0)\n  sh $v1, 0x1114($v0)\n  sh $zero, 0x1124($v0)\n"
    "  jr $ra\n  nop\n"
    /* THE TAIL (runner 801820BCh-80182118h; its stores to its globals go to ctx[8..]) */
    "rf_tail:\n"
    "  lui $v1, 0x1F80\n  lhu $v0, 0x1120($v1)\n  addiu $a2, $a0, 32\n  andi $v0, $v0, 0xFFFF\n  sh $v0, 0($a2)\n  lhu $v1, 0x1120($v1)\n"
    "  addiu $a3, $a0, 36\n  andi $v1, $v1, 0xFFFF\n  sltu $v0, $v1, $v0\n  sll $t8, $v0, 16\n  or $t8, $t8, $v1\n  lw $a1, 16($a0)\n"
    "  sw $v0, 0($a3)\n  sh $v1, 0($a2)\n  sw $t8, 8($a2)\n  mtc0 $a1, $12\n  nop\n  nop\n"
    "  lw $a2, 20($a0)\n  lw $a1, 24($a0)\n  lw $t8, 28($a0)\n"
    "  jr $ra\n  nop\n"
    /* CRT0's START (the fuzz host 80015114h-80015138h, then its .bss clear 800154B8h-800154D4h; the clear's range from ctx[16], ctx[17]) */
    "rf_crt0:\n"
    "  addiu $sp, $sp, -0x20\n  sw $s1, 0x14($sp)\n  sw $s0, 0x10($sp)\n  sw $ra, 0x1C($sp)\n  sw $s2, 0x18($sp)\n"
    "  or $s1, $a0, $zero\n  or $s0, $a1, $zero\n  lui $at, 0x8002\n  jal rf_clear\n  addiu $at, $at, -0x16D0\n"
    "  lw $ra, 0x1C($sp)\n  lw $s0, 0x10($sp)\n  lw $s1, 0x14($sp)\n  lw $s2, 0x18($sp)\n  jr $ra\n  addiu $sp, $sp, 0x20\n"
    "rf_clear:\n"
    "  lw $a0, 64($s1)\n  lw $a1, 68($s1)\n"
    "1:\n  sb $zero, 0($a0)\n  slt $at, $a0, $a1\n  bnez $at, 1b\n  addiu $a0, $a0, 1\n"
    "  jr $ra\n  nop\n"
    /* the prefixes; t9 keeps ra (the pieces use no t9) */
    ".global rf_p1\nrf_p1:\n  move $t9, $ra\n  jal rf_restore\n  nop\n  jr $t9\n  nop\n"
    ".global rf_p2\nrf_p2:\n  move $t9, $ra\n  jal rf_restore\n  nop\n  jal rf_tail\n  nop\n  jr $t9\n  nop\n"
    ".global rf_p3\nrf_p3:\n  move $t9, $ra\n  addiu $sp, $sp, -8\n  sw $a0, 0($sp)\n  jal rf_restore\n  nop\n  lw $a0, 0($sp)\n  jal rf_tail\n  nop\n"
    "  lw $a0, 0($sp)\n  la $t0, rf_crt0\n  jalr $t0\n  nop\n  addiu $sp, $sp, 8\n  jr $t9\n  nop\n"
    ".set pop\n");

#define T2C ((volatile uint16_t *)0x1F801120u)
#define T2MODE (*(volatile uint16_t *)0x1F801124u)

static volatile uint32_t probeWord;
static uint8_t tab[256];
static uint8_t bss[768] __attribute__((aligned(64)));
static uint16_t globs[8];
static uint32_t ctx[24];

static uint32_t probe() {
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t p = 0; p < 256; p++) {
            const uint32_t tgt = (((uint32_t)*T2C + 600u) & 0xFF00u) | p;
            const uint32_t d = rf_probe(T2C, tgt & 0xFFFF, &probeWord);
            if (pass) tab[p] = d > 255 ? 255 : (uint8_t)d;
        }
    uint32_t best = 0;
    for (uint32_t p = 1; p < 256; p++) if (tab[p] > tab[best]) best = p;
    for (int i = 0; i < 255 && tab[(best + 255) & 255] == tab[best]; i++) best = (best + 255) & 255;
    return best;
}

typedef void (*seg_t)(uint32_t *);
static const seg_t SEG[4] = { rf_s0, rf_p1, rf_p2, rf_p3 };
static uint8_t res[16][2][4];
static uint32_t r0;

/* cold 0: the path warmed in the I-cache first; cold 1: the I-cache flushed first (A(44h)), so the path's code comes from RAM - crt0 runs
 * once in a test's life, and the runner's restore block follows its vernier (rf_align and the probe warm themselves: the slide's lines
 * on the align's first lap, the probe's on its first pass) */
static void trial(int s, uint32_t x, uint8_t *out, int cold) {
    if (cold) rf_flush(); else SEG[s](ctx);
    const uint32_t tgt = ((((uint32_t)*T2C + 600u) & 0xFF00u) | ((r0 + x) & 0xFFu)) & 0xFFFF;
    rf_align(T2C, tgt);
    SEG[s](ctx);
    T2MODE = 0;
    r0 = probe();
    *out = (uint8_t)r0;
}

int main() {
    printf("\ncpu/rfr-anchor4\n");
    printf("The runner's start path, copied: P1 its restore block, P2 + its tail to the jump, P3 + crt0's prologue and .bss clear. refR0 after S0, P1, P2, P3.\n");
    const uint32_t sr = rf_getsr();
    rf_setsr(sr & ~1u);
    /* the restore block's pointers: the timers' own values as they are now (the runner restores what it found) */
    globs[0] = *(volatile uint16_t *)0x1F801108u; globs[1] = *(volatile uint16_t *)0x1F801104u; globs[2] = 0; globs[3] = *(volatile uint16_t *)0x1F801118u;
    globs[4] = 0; globs[5] = *(volatile uint16_t *)0x1F801114u;
    ctx[0] = (uint32_t)&globs[0]; ctx[1] = (uint32_t)&globs[1]; ctx[2] = (uint32_t)&globs[2]; ctx[3] = (uint32_t)&globs[4];
    ctx[4] = sr & ~1u;                           /* the tail's mtc0: SR as found, IEc off */
    ctx[5] = ctx[6] = ctx[7] = 0;
    ctx[16] = (uint32_t)&bss[0]; ctx[17] = (uint32_t)&bss[759];
    T2MODE = 0;
    r0 = probe();
    { uint8_t w; trial(0, 0, &w, 0); }           /* the warm-up */
    for (int i = 0; i < 16; i++) for (int rep = 0; rep < 2; rep++) for (int s = 0; s < 4; s++) trial(s, (uint32_t)i * 16u, &res[i][rep][s], rep);
    rf_setsr(sr);
    for (int i = 0; i < 16; i++)
        printf("X %3d  %3u %3u %3u %3u  %3u %3u %3u %3u\n", i * 16, (unsigned)res[i][0][0], (unsigned)res[i][0][1], (unsigned)res[i][0][2], (unsigned)res[i][0][3],
               (unsigned)res[i][1][0], (unsigned)res[i][1][1], (unsigned)res[i][1][2], (unsigned)res[i][1][3]);
    printf("Done.\n");
    return 0;
}
