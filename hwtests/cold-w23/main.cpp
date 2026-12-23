/*
 * cpu/cold-w23 - two on-die reads side by side at words 2 and 3 of a cold line, a third one before them: does the first pay its own cycle, and what is behind any load there? (2026-12-23, the cold-io session, AngryEmpath's project.)
 *
 * WHY. The core lets an on-die read at word 2 of a cold line hand a cycle to an on-die read at word 3 (v0.377.77). Without that rule 262 numbers of seven older tests come nearer and 33 go further, but only four of the seven programs gain
 * (experiments/coldio/base/NOTES.md). And behind ANY load at word 2 with an on-die read at word 3 the core is a cycle short from word 3 of the next line on. pair-mid has one neighbour at a time and always a Timer 2 read at word 3.
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock, no disc, generated code. Timer 2; a cached line; K cold lines of no-ops (0, 1); the cold line w0 w1 w2 w3; two cold lines with the closing Timer 2 read at word c (0..7); the most common of 160.
 *   w0: -- a no-op, T2, IS (lhu I_STAT), DP (lw DPCR), T0 (lhu Timer 0). w1: --, sA, sB (another DRAM page), lA, hA (lhu), sT (Timer 0's target), sP (scratchpad), IS. w2: --, IS, DP, T0, lA, SP (lhu SPUSTAT). w3: T2, IS.
 *   A line: W w0 w1 w2 w3 kK, the eight closes, less the first Timer 2 read; behind | the read at word 3 when it is Timer 2.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js cold-w23 --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE 0x1F801124u
#define RUNS 160
enum { LUI = 0x0F, LW = 0x23, LHU = 0x25, SW = 0x2B, SH = 0x29, LWC2 = 0x32, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16, S1 = 17, S2 = 18, S3 = 19, S4 = 20, T8 = 24, T9 = 25 };
extern "C" { void ce_flush(void); void ce_call(void* code); void ce_cu2(void); extern uint32_t ce_out[8]; extern uint8_t ce_data[]; }
/* the registers a block finds: s0 data A, s3 data B (another DRAM page), s1 the scratchpad, s2 1F801000h, s4 the BIOS, t9 the results; t8 the way back */
__asm__(".text\n.set push\n.set noreorder\n.set noat\n"
    ".global ce_flush\nce_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
    ".global ce_cu2\nce_cu2:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n"
    ".balign 16\n.global ce_call\nce_call:\n  addiu $sp, $sp, -32\n  sw $ra, 0($sp)\n  sw $s0, 4($sp)\n  sw $s1, 8($sp)\n  sw $s2, 12($sp)\n  sw $s3, 16($sp)\n  sw $s4, 20($sp)\n"
    "  lui $s0, %hi(ce_data)\n  addiu $s0, $s0, %lo(ce_data)\n  lui $s3, 1\n  addiu $s3, $s3, -32768\n  addu $s3, $s3, $s0\n  lui $s1, 0x1F80\n  lui $s2, 0x1F80\n  ori $s2, $s2, 0x1000\n  lui $s4, 0x9FC0\n  lui $t9, %hi(ce_out)\n  addiu $t9, $t9, %lo(ce_out)\n"
    "  li $t0, 24\n1:\n  bnez $t0, 1b\n  addiu $t0, $t0, -1\n  jalr $t8, $a0\n  nop\n"
    "  lw $ra, 0($sp)\n  lw $s0, 4($sp)\n  lw $s1, 8($sp)\n  lw $s2, 12($sp)\n  lw $s3, 16($sp)\n  lw $s4, 20($sp)\n  jr $ra\n  addiu $sp, $sp, 32\n.set pop\n"
    ".data\n.balign 16\n.global ce_out\nce_out:\n  .space 32\n.bss\n.balign 2048\n.global ce_data\nce_data:\n  .space 36864\n.text\n");

static uint32_t pool[3 * 1024] __attribute__((aligned(4096)));
static uint32_t* code; static uint32_t* alias;   /* alias: 4 KB behind code, the same cache lines */
static uint8_t cold[128]; static int n;
typedef void (*Fn)(void);
static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t im) { return (op << 26) | (rs << 21) | (rt << 16) | (im & 0xFFFF); }
static uint32_t R(uint32_t rs, uint32_t rt, uint32_t rd, uint32_t f) { return (rs << 21) | (rt << 16) | (rd << 11) | f; }
static uint32_t MV(uint32_t rd, uint32_t rs) { return R(rs, 0, rd, 0x21); }
static uint32_t TM(uint32_t rt) { return I(LHU, S2, rt, 0x120); }
static void line(int c, uint32_t a = 0, uint32_t b = 0, uint32_t d = 0, uint32_t e = 0) { cold[n >> 2] = c; code[n++] = a; code[n++] = b; code[n++] = d; code[n++] = e; }
static void begin() { n = 0; for (int i = 0; i < 128; i++) cold[i] = 0; }
static uint16_t best[8];
__attribute__((noinline, aligned(16))) static void ceRun(const uint32_t* list, int count) {
    static uint16_t got[RUNS][8]; int top = 0, tn = 0;
    for (int r = 0; r < RUNS + 1; r++) {
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        for (volatile int z = 0; z < (r & 31); z++) {}
        ce_call(code);
        if (!r) continue;
        for (int i = 1; i < 8; i++) got[r - 1][i] = (uint16_t)(ce_out[i] - ce_out[0]);
    }
    for (int r = 0; r < RUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < RUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][1] < got[top][1])) { tn = k; top = r; }
    }
    for (int i = 1; i < 8; i++) best[i] = got[top][i];
}
static void run() {
    static uint32_t list[128]; int c = 0;
    for (int i = 0; i < n >> 2; i++) { alias[4 * i] = R(31, 0, 0, 0x08); alias[4 * i + 1] = alias[4 * i + 2] = alias[4 * i + 3] = 0; if (cold[i]) list[c++] = (uint32_t)(alias + 4 * i); }
    ce_flush();
    ceRun(list, c);
}
#define SWA(k) I(SW, S0, 0, 0x40 + 4 * (k))
#define SWB(k) I(SW, S3, 0, 0x40 + 4 * (k))
#define LWA(rt, k) I(LW, S0, rt, 0x80 + 4 * (k))

static const char* const N0[5] = { "--", "T2", "IS", "DP", "T0" };
static const char* const N1[8] = { "--", "sA", "sB", "lA", "hA", "sT", "sP", "IS" };
static const char* const N2[6] = { "--", "IS", "DP", "T0", "lA", "SP" };
static const char* const N3[2] = { "T2", "IS" };
static void build(int w0, int w1, int w2, int w3, int k, int c) {
    const uint32_t A[5] = { 0, TM(T3), I(LHU, S2, T3, 0x70), I(LW, S2, T3, 0xF0), I(LHU, S2, T3, 0x100) }, B[8] = { 0, SWA(1), SWB(1), LWA(T0, 0), I(LHU, S0, T0, 0x80), I(SH, S2, 0, 0x108), I(SW, S1, 0, 0x20), I(LHU, S2, T0, 0x70) };
    const uint32_t C[6] = { 0, I(LHU, S2, T1, 0x70), I(LW, S2, T1, 0xF0), I(LHU, S2, T1, 0x100), LWA(T1, 1), I(LHU, S2, T1, 0xDAE) }, D[2] = { TM(A0), I(LHU, S2, T2, 0x70) };
    begin();
    line(0); line(0, TM(V0), 0, MV(A0, V0)); line(0);
    for (int i = 0; i < k; i++) line(1);
    line(1, A[w0], B[w1], C[w2], D[w3]);
    for (int l = 0; l < 2; l++) { uint32_t w[4] = { 0, 0, 0, 0 }; if (c >> 2 == l) w[c & 3] = TM(V1); line(1, w[0], w[1], w[2], w[3]); }
    line(1); line(0, I(SW, T9, V0, 0), I(SW, T9, V1, 4), I(SW, T9, A0, 8)); line(0, R(T8, 0, 0, 0x08));
}

int main() {
    printf("\ncpu/cold-w23\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xE00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. Two reads at words 2 and 3 of a cold line; the most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    for (int w3 = 0; w3 < 2; w3++) for (int w2 = 0; w2 < 6; w2++) for (int w1 = 0; w1 < 8; w1++) for (int w0 = 0; w0 < 5; w0++) for (int k = 0; k < 2; k++) {
        uint16_t mid[8];
        printf("W %s %s %s %s k%d", N0[w0], N1[w1], N2[w2], N3[w3], k);
        for (int c = 0; c < 8; c++) { build(w0, w1, w2, w3, k, c); run(); printf(" %u", best[1]); mid[c] = best[2]; }
        if (w3 == 0) { int same = 1; for (int c = 1; c < 8; c++) same &= mid[c] == mid[0]; printf(" |"); for (int c = 0; c < (same ? 1 : 8); c++) printf(" %u", mid[c]); }
        printf("\n");
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/cold-w23: Done.\n");
    for (;;) VSync(0);
}
