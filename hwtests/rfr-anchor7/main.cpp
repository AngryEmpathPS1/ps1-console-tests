/*
 * rfr-anchor7: WHICH REGISTER THE STORE RIGHT AHEAD OF THE TIMER 2 RESTART WRITES (the clock-map session, 2026-12-04)
 *
 * experiments/land_twhold.js with TWOD (a timer restart behind an on-die store lands a cycle after its own store's end) reads rfr-anchor6
 * (Timer 0 stores ahead) and rfr-anchor3 exactly, but rfr-anchor5's R5 - the runner's own Timer 2 MODE store right ahead of the restart -
 * 2 long. So: does it matter which register that store writes? Each segment, warm, then the measuring restart and the probe:
 *   A1  T0 target, T0 target, T0 MODE          A2  T0 target, T0 target, T1 MODE
 *   A3  T0 target, T0 target, T2 TARGET        A4  T0 target, T0 target, T2 MODE
 *   A5  T2 MODE alone                           A6  T0 MODE alone
 * X = 0, 32 ... 224, once each; one warm-up trial first. A row: X, then refR0 after S0, A1-A6. No assertions.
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
void rf_a1(void); void rf_a2(void); void rf_a3(void); void rf_a4(void); void rf_a5(void); void rf_a6(void);
}
#define BASE "  lui $t0, 0x1F80\n"
#define TT "  sh $zero, 0x1108($t0)\n"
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
    ".global rf_a1\nrf_a1:\n" BASE TT TT "  sh $zero, 0x1104($t0)\n" RET
    ".global rf_a2\nrf_a2:\n" BASE TT TT "  sh $zero, 0x1114($t0)\n" RET
    ".global rf_a3\nrf_a3:\n" BASE TT TT "  sh $zero, 0x1128($t0)\n" RET
    ".global rf_a4\nrf_a4:\n" BASE TT TT "  sh $zero, 0x1124($t0)\n" RET
    ".global rf_a5\nrf_a5:\n" BASE "  sh $zero, 0x1124($t0)\n" RET
    ".global rf_a6\nrf_a6:\n" BASE "  sh $zero, 0x1104($t0)\n" RET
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
#define NS 7
static const seg_t SEG[NS] = { rf_s0, rf_a1, rf_a2, rf_a3, rf_a4, rf_a5, rf_a6 };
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
    printf("\ncpu/rfr-anchor7\n");
    printf("The store right ahead of the Timer 2 restart: A1-A4 two T0 targets then T0 MODE / T1 MODE / T2 TARGET / T2 MODE; A5 T2 MODE alone; A6 T0 MODE alone.\n");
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
