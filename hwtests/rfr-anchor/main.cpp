/*
 * rfr-anchor: HOW LONG, MOD 256, IS EACH PART OF A TEST'S START? (the clock-map session, 2026-12-03, main's ask; the SCPH-7001
 * scoreboard r1, experiments/fuzz-all/scoreboard/r1/REPORT.md)
 *
 * WHY. The fuzz host's refresh probe at its anchor reads RFR 36 on every console and 32 on the emulator once its vernier line matches
 * the console's (experiments/clockmap/rfranchor/FINDINGS.md). The anchor's own Timer 2 count is 7 on both, and the two refresh tables
 * have the same shape, one shifted. So between the runner's landing and the host's Timer 2 restart the emulator takes 4 cycles more or
 * fewer than a console, mod 256. That window is the exe's crt0 (PSn00bSDK _start: 760 byte stores clearing .bss, sb in a 4-instruction
 * loop, ~3,800 cycles), then main's reads before the anchor, and the runner's timer restores before the jump.
 *
 * WHAT. Each trial: align to the refresh grid's phase X (Timer 2 against the last probe's refR0), run one segment S, restart Timer 2
 * (a write to its mode), and probe the refresh again (the fuzz host's probe as it is: one RAM load timed between two Timer 2 reads at
 * each of 256 phases, the first phase of the longest, twice with the first pass to warm the cache). The probe's refR0 after S, against
 * its refR0 after S0 (nothing), is S's length mod 256: a restart d cycles later puts the refresh d phases earlier on the new count. Every
 * S is an asm routine called the same way, so the call costs the same and cancels against S0.
 *   S0  nothing (jr ra)
 *   S1  crt0's .bss clear as it is: sb zero / slt / bnez / addiu (delay slot), 760 bytes
 *   S2  main's reads before the anchor (fuzz-all main.cpp): 1F801008h-20h, 60h, FFFE0130h, 10F0h, 10F4h, 1074h (lw), SR (mfc0),
 *       1104h, 1108h, 1114h, 1118h, 1124h, 1128h (lhu)
 *   S3  the runner's timer restores before its jump: four 16-bit writes, Timer 0 and 1's target and mode (zero)
 *   S4  100 cached nops: A KNOWN ANSWER, 100 on any machine (the instrument's own check)
 * X = 0, 64, 128, 192; each (X, S) four times. Interrupts off throughout (SR IEc 0). Timer 2 free at the system clock (mode 0: its 65,536
 * is 256 refresh periods, so the grid stays put on its count across wraps). No assertions: a row is X, S, the repeat and refR0.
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
static const seg_t SEG[5] = { rf_s0, rf_s1, rf_s2, rf_s3, rf_s4 };
static uint8_t res[4][5][4];

int main() {
    printf("\ncpu/rfr-anchor\n");
    printf("Each part of a test's start, mod 256: align to refresh phase X, run S, restart Timer 2, probe. refR0 after S0 less after S is S's length.\n");
    const uint32_t sr = rf_getsr();
    rf_setsr(sr & ~1u);
    T2MODE = 0;                                      /* free at the system clock */
    uint32_t r0 = probe();
    printf("first refR0 %u, table:", (unsigned)r0);
    for (int i = 0; i < 16; i++) printf(" %u", (unsigned)tab[(r0 + 252 + i) & 255]);
    printf(" (from %u)\n", (unsigned)((r0 + 252) & 255));
    for (int x = 0; x < 4; x++)
        for (int rep = 0; rep < 4; rep++)
            for (int s = 0; s < 5; s++) {
                SEG[s](clr, clr);                    /* once unaligned: the segment's lines in the I-cache, as crt0's loop is after its first lap */
                const uint32_t tgt = ((((uint32_t)*T2C + 600u) & 0xFF00u) | ((r0 + (uint32_t)x * 64u) & 0xFFu)) & 0xFFFF;
                rf_align(T2C, tgt);
                SEG[s](clr, clr + 760);
                T2MODE = 0;                          /* the restart: the count from 0 */
                r0 = probe();
                res[x][s][rep] = (uint8_t)r0;
            }
    rf_setsr(sr);
    for (int x = 0; x < 4; x++)
        for (int s = 0; s < 5; s++)
            printf("X %3d S%d  refR0 %3u %3u %3u %3u\n", x * 64, s, (unsigned)res[x][s][0], (unsigned)res[x][s][1], (unsigned)res[x][s][2], (unsigned)res[x][s][3]);
    printf("Done.\n");
    return 0;
}
