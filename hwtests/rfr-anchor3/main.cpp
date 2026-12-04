/*
 * rfr-anchor3: A FRESH DRAW FOR experiments/land_twhold.js, AND THE QUESTION FOR THE TIMER WRITES (the clock-map session, 2026-12-04, main's ask)
 *
 * rfr-anchor2 (SCPH-7001 and 9001, byte-identical) chose land_twhold.js: a timer write behind a queue of RAM stores restarts its count 2 cycles
 * before the queue's last store ends, and only a store queued inside the write's own 3 cycles holds it on. That was fitted on ONE stream (760
 * byte stores) and ONE segment of timer writes. This test is judged, not fitted:
 *   A. STORE STREAMS IT WAS NOT FITTED ON, then a Timer 2 MODE store, at every fourth refresh phase X: A1 300 byte stores, A2 1000 byte stores,
 *      A3 380 halfword stores, A4 190 word stores (each the crt0 loop's shape: store, slt, bnez, add in the delay slot).
 *   B. THE TIMER WRITES (rfr-anchor2's S3 reads 6 on the consoles and 5 here at every phase): k stores of zero to Timer 0's target
 *      (1F801108h) in a row, k = 1, 2, 3, 4 (B1-B4), and B5 four of them then four nops, at every 16th phase.
 * Each trial: align to the refresh grid's phase X, run the segment, restart Timer 2 (a MODE store), probe the refresh (rfr-anchor's probe as it is).
 * A segment's length mod 256 is refR0 after S0 (nothing) less refR0 after it. Every segment an asm routine called the same way. Interrupts off.
 * One warm-up trial first (rfr-anchor's first read 25 off on every machine). A row: the set, X, refR0 after S0 then after each segment. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" {
uint32_t rf_probe(volatile uint16_t *t2, uint32_t target, volatile uint32_t *ramWord);
void rf_align(volatile uint16_t *t2, uint32_t target);
void rf_s0(uint8_t *a, uint8_t *b);
void rf_sb(uint8_t *a, uint8_t *b);
void rf_sh(uint8_t *a, uint8_t *b);
void rf_sw(uint8_t *a, uint8_t *b);
void rf_t1(uint8_t *a, uint8_t *b);
void rf_t2(uint8_t *a, uint8_t *b);
void rf_t3(uint8_t *a, uint8_t *b);
void rf_t4(uint8_t *a, uint8_t *b);
void rf_t4n(uint8_t *a, uint8_t *b);
uint32_t rf_getsr(void);
void rf_setsr(uint32_t);
}
__asm__(
    ".text\n.set push\n.set noreorder\n.set noat\n"
    ".global rf_getsr\nrf_getsr:\n  mfc0 $v0, $12\n  jr $ra\n  nop\n"
    ".global rf_setsr\nrf_setsr:\n  mtc0 $a0, $12\n  nop\n  jr $ra\n  nop\n"
    /* rf_align / rf_probe: rfr-anchor's (hwtests/fuzz-all's fz_align / fz_probe) as they are */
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
    ".global rf_s0\nrf_s0:\n  jr $ra\n  nop\n"
    /* the streams: crt0's loop shape at three widths (a1 the last address) */
    ".global rf_sb\nrf_sb:\n1:\n  sb $zero, 0($a0)\n  slt $at, $a0, $a1\n  bnez $at, 1b\n  addiu $a0, $a0, 1\n  jr $ra\n  nop\n"
    ".global rf_sh\nrf_sh:\n1:\n  sh $zero, 0($a0)\n  slt $at, $a0, $a1\n  bnez $at, 1b\n  addiu $a0, $a0, 2\n  jr $ra\n  nop\n"
    ".global rf_sw\nrf_sw:\n1:\n  sw $zero, 0($a0)\n  slt $at, $a0, $a1\n  bnez $at, 1b\n  addiu $a0, $a0, 4\n  jr $ra\n  nop\n"
    /* the timer writes: k stores to Timer 0's target */
    ".global rf_t1\nrf_t1:\n  lui $t0, 0x1F80\n  sh $zero, 0x1108($t0)\n  jr $ra\n  nop\n"
    ".global rf_t2\nrf_t2:\n  lui $t0, 0x1F80\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  jr $ra\n  nop\n"
    ".global rf_t3\nrf_t3:\n  lui $t0, 0x1F80\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  jr $ra\n  nop\n"
    ".global rf_t4\nrf_t4:\n  lui $t0, 0x1F80\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  jr $ra\n  nop\n"
    ".global rf_t4n\nrf_t4n:\n  lui $t0, 0x1F80\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  sh $zero, 0x1108($t0)\n  nop\n  nop\n  nop\n  nop\n  jr $ra\n  nop\n"
    ".set pop\n");

#define T2C ((volatile uint16_t *)0x1F801120u)
#define T2MODE (*(volatile uint16_t *)0x1F801124u)

static volatile uint32_t probeWord;
static uint8_t tab[256];
static uint8_t buf[1024] __attribute__((aligned(16)));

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

typedef void (*seg_t)(uint8_t *, uint8_t *);
struct Seg { seg_t f; uint32_t len; };
/* A: S0, A1 300 sb, A2 1000 sb, A3 380 sh, A4 190 sw (the last address given: buf + len - width) */
static const Seg SA[5] = { { rf_s0, 0 }, { rf_sb, 299 }, { rf_sb, 999 }, { rf_sh, 758 }, { rf_sw, 756 } };
static const Seg SB[6] = { { rf_s0, 0 }, { rf_t1, 0 }, { rf_t2, 0 }, { rf_t3, 0 }, { rf_t4, 0 }, { rf_t4n, 0 } };
static uint8_t ra[64][5], rb[16][6];
static uint32_t r0;

static void trial(const Seg &s, uint32_t x, uint8_t *out) {
    s.f(buf, buf);                               /* the segment's lines in the I-cache */
    const uint32_t tgt = ((((uint32_t)*T2C + 600u) & 0xFF00u) | ((r0 + x) & 0xFFu)) & 0xFFFF;
    rf_align(T2C, tgt);
    s.f(buf, buf + s.len);
    T2MODE = 0;
    r0 = probe();
    *out = (uint8_t)r0;
}

int main() {
    printf("\ncpu/rfr-anchor3\n");
    printf("A: store streams then a Timer 2 restart (S0, 300 sb, 1000 sb, 380 sh, 190 sw); B: k timer writes (S0, 1, 2, 3, 4, 4 + 4 nops). refR0 after each.\n");
    const uint32_t sr = rf_getsr();
    rf_setsr(sr & ~1u);
    T2MODE = 0;
    r0 = probe();
    { uint8_t w; trial(SA[0], 0, &w); }          /* the warm-up */
    for (int i = 0; i < 64; i++) for (int s = 0; s < 5; s++) trial(SA[s], (uint32_t)i * 4u, &ra[i][s]);
    for (int i = 0; i < 16; i++) for (int s = 0; s < 6; s++) trial(SB[s], (uint32_t)i * 16u, &rb[i][s]);
    rf_setsr(sr);
    for (int i = 0; i < 64; i++) printf("A %3d  %3u %3u %3u %3u %3u\n", i * 4, (unsigned)ra[i][0], (unsigned)ra[i][1], (unsigned)ra[i][2], (unsigned)ra[i][3], (unsigned)ra[i][4]);
    for (int i = 0; i < 16; i++) printf("B %3d  %3u %3u %3u %3u %3u %3u\n", i * 16, (unsigned)rb[i][0], (unsigned)rb[i][1], (unsigned)rb[i][2], (unsigned)rb[i][3], (unsigned)rb[i][4], (unsigned)rb[i][5]);
    printf("Done.\n");
    return 0;
}
