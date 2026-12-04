/*
 * rfr-anchor5: THE TWO WARM PIECES rfr-anchor4 FOUND WRONG, INSTRUCTION GROUP BY GROUP (the clock-map session, 2026-12-04, main's ask)
 *
 * rfr-anchor4 on the 9001 and 7501-u2: warm, the runner's restore block runs 2-3 cycles long here at every phase, and its tail to the jump
 * ~3 short (experiments/clockmap/rfranchor/FINDINGS.md). This times prefixes of the same code, warm, each ending in the measuring restart
 * (rfr-anchor's align / restart / probe, as before), so a prefix's length less the one before is that group's cost, mod 256:
 *   R1  lw (ctx); nop; lhu (a global)                    R2  R1 + lui; sh Timer 0 target
 *   R3  R2 + lw; nop; lhu                                R4  R3 + lw; nop; lhu; lw; nop; lhu
 *   R5  R4 + sh Timer 0 mode, Timer 1 target, Timer 1 mode, sh zero Timer 2 MODE (the whole block, as rfr-anchor4's P1)
 *   T1  lui; lhu Timer 2; addiu; andi; sh (a global)       T2  T1 + lhu Timer 2; addiu; andi; sltu; sll; or; lw (ctx)
 *   T3  T2 + sw; sh; sw (globals)                          T4  T3 + mtc0 SR (IEc off); nop; nop
 *   T5  T4 + lw; lw; lw (the arguments: the whole tail, as rfr-anchor4's)
 * Each the code of hwtests/rfr-anchor4 (runner.exe 80182E74h-80182EB8h, 801820BCh-80182118h), cut. X = 0, 16 ... 240, once each, warm
 * (each prefix run once before its trial); one warm-up trial first. A row: X, then refR0 after S0, R1-R5, T1-T5. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" {
uint32_t rf_probe(volatile uint16_t *t2, uint32_t target, volatile uint32_t *ramWord);
void rf_align(volatile uint16_t *t2, uint32_t target);
uint32_t rf_getsr(void);
void rf_setsr(uint32_t);
void rf_s0(uint32_t *); void rf_r1(uint32_t *); void rf_r2(uint32_t *); void rf_r3(uint32_t *); void rf_r4(uint32_t *); void rf_r5(uint32_t *);
void rf_t1(uint32_t *); void rf_t2(uint32_t *); void rf_t3(uint32_t *); void rf_t4(uint32_t *); void rf_t5(uint32_t *);
}
#define R_A "  lw $v0, 0($a0)\n  nop\n  lhu $v1, 0($v0)\n"
#define R_B "  lui $v0, 0x1F80\n  sh $v1, 0x1108($v0)\n"
#define R_C "  lw $v1, 4($a0)\n  nop\n  lhu $a1, 0($v1)\n"
#define R_D "  lw $v1, 8($a0)\n  nop\n  lhu $t8, 2($v1)\n  lw $v1, 12($a0)\n  nop\n  lhu $v1, 2($v1)\n"
#define R_E "  sh $a1, 0x1104($v0)\n  sh $t8, 0x1118($v0)\n  sh $v1, 0x1114($v0)\n  sh $zero, 0x1124($v0)\n"
#define T_A "  lui $v1, 0x1F80\n  lhu $v0, 0x1120($v1)\n  addiu $a2, $a0, 32\n  andi $v0, $v0, 0xFFFF\n  sh $v0, 0($a2)\n"
#define T_B "  lhu $v1, 0x1120($v1)\n  addiu $a3, $a0, 36\n  andi $v1, $v1, 0xFFFF\n  sltu $v0, $v1, $v0\n  sll $t8, $v0, 16\n  or $t8, $t8, $v1\n  lw $a1, 16($a0)\n"
#define T_C "  sw $v0, 0($a3)\n  sh $v1, 0($a2)\n  sw $t8, 8($a2)\n"
#define T_D "  mtc0 $a1, $12\n  nop\n  nop\n"
#define T_E "  lw $a2, 20($a0)\n  lw $a1, 24($a0)\n  lw $t8, 28($a0)\n"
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
    ".global rf_s0\nrf_s0:\n" RET
    ".global rf_r1\nrf_r1:\n" R_A RET
    ".global rf_r2\nrf_r2:\n" R_A R_B RET
    ".global rf_r3\nrf_r3:\n" R_A R_B R_C RET
    ".global rf_r4\nrf_r4:\n" R_A R_B R_C R_D RET
    ".global rf_r5\nrf_r5:\n" R_A R_B R_C R_D R_E RET
    ".global rf_t1\nrf_t1:\n" T_A RET
    ".global rf_t2\nrf_t2:\n" T_A T_B RET
    ".global rf_t3\nrf_t3:\n" T_A T_B T_C RET
    ".global rf_t4\nrf_t4:\n" T_A T_B T_C T_D RET
    ".global rf_t5\nrf_t5:\n" T_A T_B T_C T_D T_E RET
    ".set pop\n");

#define T2C ((volatile uint16_t *)0x1F801120u)
#define T2MODE (*(volatile uint16_t *)0x1F801124u)

static volatile uint32_t probeWord;
static uint8_t tab[256];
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
#define NS 11
static const seg_t SEG[NS] = { rf_s0, rf_r1, rf_r2, rf_r3, rf_r4, rf_r5, rf_t1, rf_t2, rf_t3, rf_t4, rf_t5 };
static uint8_t res[16][NS];
static uint32_t r0;

static void trial(int s, uint32_t x, uint8_t *out) {
    SEG[s](ctx);                                 /* warm */
    const uint32_t tgt = ((((uint32_t)*T2C + 600u) & 0xFF00u) | ((r0 + x) & 0xFFu)) & 0xFFFF;
    rf_align(T2C, tgt);
    SEG[s](ctx);
    T2MODE = 0;
    r0 = probe();
    *out = (uint8_t)r0;
}

int main() {
    printf("\ncpu/rfr-anchor5\n");
    printf("The runner's restore block and tail, warm, by groups: refR0 after S0, R1-R5, T1-T5.\n");
    const uint32_t sr = rf_getsr();
    rf_setsr(sr & ~1u);
    globs[0] = *(volatile uint16_t *)0x1F801108u; globs[1] = *(volatile uint16_t *)0x1F801104u; globs[2] = 0; globs[3] = *(volatile uint16_t *)0x1F801118u;
    globs[4] = 0; globs[5] = *(volatile uint16_t *)0x1F801114u;
    ctx[0] = (uint32_t)&globs[0]; ctx[1] = (uint32_t)&globs[1]; ctx[2] = (uint32_t)&globs[2]; ctx[3] = (uint32_t)&globs[4];
    ctx[4] = sr & ~1u;
    T2MODE = 0;
    r0 = probe();
    { uint8_t w; trial(0, 0, &w); }
    for (int i = 0; i < 16; i++) for (int s = 0; s < NS; s++) trial(s, (uint32_t)i * 16u, &res[i][s]);
    rf_setsr(sr);
    for (int i = 0; i < 16; i++) {
        printf("X %3d ", i * 16);
        for (int s = 0; s < NS; s++) printf(" %3u", (unsigned)res[i][s]);
        printf("\n");
    }
    printf("Done.\n");
    return 0;
}
