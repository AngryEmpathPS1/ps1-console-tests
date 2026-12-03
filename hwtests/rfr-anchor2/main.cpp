/*
 * rfr-anchor2: rfr-anchor's byte-store loop (S1) and timer writes (S3) at every fourth refresh phase (the clock-map session, 2026-12-03).
 * rfr-anchor on the SCPH-7001 and 9001 (job 20261203182833699-rfr-anchor-948): S1 228 at X = 0, 64, 128, 192 on both consoles, the
 * emulator 228 except 246 at X = 64; S3 7 on the consoles, 6 here. So: where, over the 256 phases a .bss clear can start at, does the
 * emulator part from the console, and by how much? Each X = 0, 4 ... 252: S0, S1, S3, twice, after one warm-up trial (not used).
 * The probe, the alignment and the segments are rfr-anchor's (copied below unchanged). A row: X, then refR0 after S0, S1, S3 for each
 * repeat; a segment's length is refR0 after S0 less after it, mod 256. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" {
uint32_t rf_probe(volatile uint16_t *t2, uint32_t target, volatile uint32_t *ramWord);
void rf_align(volatile uint16_t *t2, uint32_t target);
void rf_s0(uint8_t *a, uint8_t *b);
void rf_s1(uint8_t *a, uint8_t *b);
void rf_s2(uint8_t *a, uint8_t *b);
void rf_s3(uint8_t *a, uint8_t *b);
void rf_s4(uint8_t *a, uint8_t *b);
uint32_t rf_getsr(void);
void rf_setsr(uint32_t);
}
__asm__(
    ".text\n.set push\n.set noreorder\n.set noat\n"
    ".global rf_getsr\nrf_getsr:\n  mfc0 $v0, $12\n  jr $ra\n  nop\n"
    ".global rf_setsr\nrf_setsr:\n  mtc0 $a0, $12\n  nop\n  jr $ra\n  nop\n"
    /* rf_align / rf_probe: hwtests/fuzz-all's fz_align / fz_probe as they are (a spin to within 240 counts, one more read, a slide down
     * 256 cached nops; one RAM load between two reads of Timer 2), its bound and its slide check kept */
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
    /* the segments: each called as rf_sN(a, b) */
    ".global rf_s0\nrf_s0:\n  jr $ra\n  nop\n"
    /* S1: PSn00bSDK _start's .bss clear, instruction for instruction (fuzz-all's exe, 800154C8h-800154D4h) */
    ".global rf_s1\nrf_s1:\n"
    "1:\n  sb $zero, 0($a0)\n  slt $at, $a0, $a1\n  bnez $at, 1b\n  addiu $a0, $a0, 1\n"
    "  jr $ra\n  nop\n"
    ".global rf_s2\nrf_s2:\n"
    "  lui $t0, 0x1F80\n  lui $t2, 0xFFFE\n"
    "  lw $t1, 0x1008($t0)\n  lw $t1, 0x100C($t0)\n  lw $t1, 0x1010($t0)\n  lw $t1, 0x1014($t0)\n  lw $t1, 0x1018($t0)\n  lw $t1, 0x101C($t0)\n  lw $t1, 0x1020($t0)\n"
    "  lw $t1, 0x1060($t0)\n  lw $t1, 0x0130($t2)\n  lw $t1, 0x10F0($t0)\n  lw $t1, 0x10F4($t0)\n  lw $t1, 0x1074($t0)\n"
    "  mfc0 $t1, $12\n"
    "  lhu $t1, 0x1104($t0)\n  lhu $t1, 0x1108($t0)\n  lhu $t1, 0x1114($t0)\n  lhu $t1, 0x1118($t0)\n  lhu $t1, 0x1124($t0)\n  lhu $t1, 0x1128($t0)\n"
    "  jr $ra\n  nop\n"
    ".global rf_s3\nrf_s3:\n"
    "  lui $t0, 0x1F80\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1104($t0)\n  sh $zero, 0x1118($t0)\n  sh $zero, 0x1114($t0)\n"
    "  jr $ra\n  nop\n"
    ".global rf_s4\nrf_s4:\n  .rept 100\n  nop\n  .endr\n  jr $ra\n  nop\n"
    ".set pop\n");

#define T2C ((volatile uint16_t *)0x1F801120u)
#define T2MODE (*(volatile uint16_t *)0x1F801124u)

static volatile uint32_t probeWord;
static uint8_t tab[256];
static uint8_t clr[768] __attribute__((aligned(16)));

static uint32_t probe() {
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t p = 0; p < 256; p++) {
            const uint32_t tgt = (((uint32_t)*T2C + 600u) & 0xFF00u) | p;
            const uint32_t d = rf_probe(T2C, tgt & 0xFFFF, &probeWord);
            if (pass) tab[p] = d > 255 ? 255 : (uint8_t)d;
        }
    uint32_t best = 0;
    for (uint32_t p = 1; p < 256; p++) if (tab[p] > tab[best]) best = p;
    for (int i = 0; i < 255 && tab[(best + 255) & 255] == tab[best]; i++) best = (best + 255) & 255;   /* the run's first phase */
    return best;
}

typedef void (*seg_t)(uint8_t *, uint8_t *);
static const seg_t SEG[3] = { rf_s0, rf_s1, rf_s3 };
static uint8_t res[64][2][3];

static uint32_t trial(uint32_t r0, uint32_t x, int s) {
    SEG[s](clr, clr);                            /* the segment's lines in the I-cache */
    const uint32_t tgt = ((((uint32_t)*T2C + 600u) & 0xFF00u) | ((r0 + x) & 0xFFu)) & 0xFFFF;
    rf_align(T2C, tgt);
    SEG[s](clr, clr + 760);
    T2MODE = 0;
    return probe();
}

int main() {
    printf("\ncpu/rfr-anchor2\n");
    printf("S1 (crt0's .bss clear) and S3 (four timer writes) at every fourth refresh phase X: refR0 after S0, S1, S3, two repeats.\n");
    const uint32_t sr = rf_getsr();
    rf_setsr(sr & ~1u);
    T2MODE = 0;
    uint32_t r0 = probe();
    r0 = trial(r0, 0, 0);                        /* the warm-up: rfr-anchor's first trial read 25 off on every machine */
    for (int i = 0; i < 64; i++)
        for (int rep = 0; rep < 2; rep++)
            for (int s = 0; s < 3; s++) { r0 = trial(r0, (uint32_t)i * 4u, s); res[i][rep][s] = (uint8_t)r0; }
    rf_setsr(sr);
    for (int i = 0; i < 64; i++)
        printf("X %3d  %3u %3u %3u  %3u %3u %3u\n", i * 4, (unsigned)res[i][0][0], (unsigned)res[i][0][1], (unsigned)res[i][0][2], (unsigned)res[i][1][0], (unsigned)res[i][1][1], (unsigned)res[i][1][2]);
    printf("Done.\n");
    return 0;
}
