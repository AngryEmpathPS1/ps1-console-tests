/*
 * rfr-anchor6: A RUN OF TIMER STORES - TARGET AGAINST MODE, ONE TO FIVE (the clock-map session, 2026-12-04, main's ask)
 *
 * rfr-anchor3 (9001, 7501-u2): 1-3 stores to Timer 0's TARGET then the Timer 2 restart read as here, 4 read 1 more on the consoles, 4 then
 * four nops as here. rfr-anchor5: the runner's own run - Timer 0 MODE, Timer 1 target, Timer 1 MODE, Timer 2 MODE, then the restart - reads
 * ~4 more on the consoles (with experiments/land_twhold.js). So: is it the run's length, or a MODE store's own cost? Each segment, warm:
 *   T1..T5  k stores of zero to Timer 0's TARGET (1F801108h)          M1..M5  k stores of zero to Timer 0's MODE (1F801104h)
 *   T4n     four TARGET stores then four nops                         M4n     four MODE stores then four nops
 * then the measuring Timer 2 restart and the probe (rfr-anchor's align / restart / probe). A segment's length mod 256 is refR0 after S0
 * less after it. X = 0, 32 ... 224 (the warm errors so far are phase-steady), once each; one warm-up trial first.
 * A row: X, then refR0 after S0, T1-T5, T4n, M1-M5, M4n. No assertions. (A MODE store restarts Timer 0: nothing here reads it.)
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" {
uint32_t rf_probe(volatile uint16_t *t2, uint32_t target, volatile uint32_t *ramWord);
void rf_align(volatile uint16_t *t2, uint32_t target);
uint32_t rf_getsr(void);
void rf_setsr(uint32_t);
void rf_s0(void);
void rf_t1(void); void rf_t2(void); void rf_t3(void); void rf_t4(void); void rf_t5(void); void rf_t4n(void);
void rf_m1(void); void rf_m2(void); void rf_m3(void); void rf_m4(void); void rf_m5(void); void rf_m4n(void);
}
#define BASE "  lui $t0, 0x1F80\n"
#define TS "  sh $zero, 0x1108($t0)\n"
#define MS "  sh $zero, 0x1104($t0)\n"
#define N4 "  nop\n  nop\n  nop\n  nop\n"
#define RET "  jr $ra\n  nop\n"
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
    ".global rf_s0\nrf_s0:\n" BASE RET
    ".global rf_t1\nrf_t1:\n" BASE TS RET
    ".global rf_t2\nrf_t2:\n" BASE TS TS RET
    ".global rf_t3\nrf_t3:\n" BASE TS TS TS RET
    ".global rf_t4\nrf_t4:\n" BASE TS TS TS TS RET
    ".global rf_t5\nrf_t5:\n" BASE TS TS TS TS TS RET
    ".global rf_t4n\nrf_t4n:\n" BASE TS TS TS TS N4 RET
    ".global rf_m1\nrf_m1:\n" BASE MS RET
    ".global rf_m2\nrf_m2:\n" BASE MS MS RET
    ".global rf_m3\nrf_m3:\n" BASE MS MS MS RET
    ".global rf_m4\nrf_m4:\n" BASE MS MS MS MS RET
    ".global rf_m5\nrf_m5:\n" BASE MS MS MS MS MS RET
    ".global rf_m4n\nrf_m4n:\n" BASE MS MS MS MS N4 RET
    ".set pop\n");

#define T2C ((volatile uint16_t *)0x1F801120u)
#define T2MODE (*(volatile uint16_t *)0x1F801124u)

static volatile uint32_t probeWord;
static uint8_t tab[256];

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

typedef void (*seg_t)(void);
#define NS 13
static const seg_t SEG[NS] = { rf_s0, rf_t1, rf_t2, rf_t3, rf_t4, rf_t5, rf_t4n, rf_m1, rf_m2, rf_m3, rf_m4, rf_m5, rf_m4n };
static uint8_t res[8][NS];
static uint32_t r0;

static void trial(int s, uint32_t x, uint8_t *out) {
    SEG[s]();                                    /* warm */
    const uint32_t tgt = ((((uint32_t)*T2C + 600u) & 0xFF00u) | ((r0 + x) & 0xFFu)) & 0xFFFF;
    rf_align(T2C, tgt);
    SEG[s]();
    T2MODE = 0;
    r0 = probe();
    *out = (uint8_t)r0;
}

int main() {
    printf("\ncpu/rfr-anchor6\n");
    printf("k timer stores then the Timer 2 restart: TARGET (T1-T5, T4 + 4 nops) and MODE (M1-M5, M4 + 4 nops). refR0 after S0 and each.\n");
    const uint32_t sr = rf_getsr();
    rf_setsr(sr & ~1u);
    T2MODE = 0;
    r0 = probe();
    { uint8_t w; trial(0, 0, &w); }
    for (int i = 0; i < 8; i++) for (int s = 0; s < NS; s++) trial(s, (uint32_t)i * 32u, &res[i][s]);
    rf_setsr(sr);
    for (int i = 0; i < 8; i++) {
        printf("X %3d ", i * 32);
        for (int s = 0; s < NS; s++) printf(" %3u", (unsigned)res[i][s]);
        printf("\n");
    }
    printf("Done.\n");
    return 0;
}
