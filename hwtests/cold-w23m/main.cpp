/*
 * cpu/cold-w23m - cold-w23's two on-die reads at words 2 and 3 of a cold line, with stores to the MDEC in front of them and behind. (2026-12-23, the cold-io session, AngryEmpath's project.)
 *
 * WHY. Fuzz batch 7701 case 6 and ladder case 900013-508: MDEC reads side by side in a cold line among stores to the MDEC, where the core is too slow, and slower still with a rule (v0.377.548) that hwtests/cold-w23 and rdup find right without the MDEC.
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock, no disc, generated code, the MDEC reset before every cell and its data-out empty. Every store writes 0 to 1F801820h: command 0, no function. Timer 2; a cached line; a cold line that ends on
 *   F stores (0, 1, 4); the cold line w0 w1 w2 w3; a cold line that begins with B stores (0, 2, 4); two cold lines with the closing Timer 2 read at word c (0..7); the most common of 160.
 *   w0: -- a no-op, MS (lw 1F801824h), MD (lw 1F801820h). w1: --, sM (a store as above), MD. w2: MS, MD, IS (lhu I_STAT). w3: MS, MD, T2.
 *   A line: M F w0 w1 w2 w3 B, the eight closes, less the first Timer 2 read; behind | the read at word 3 when it is Timer 2.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js cold-w23m --quiet=6000`.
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

#define SM I(SW, S2, 0, 0x820)
static const int NF[3] = { 0, 1, 4 }, NB[3] = { 0, 2, 4 };
static const char* const N0[3] = { "--", "MS", "MD" };
static const char* const N1[3] = { "--", "sM", "MD" };
static const char* const N2[3] = { "MS", "MD", "IS" };
static const char* const N3[3] = { "MS", "MD", "T2" };
static void build(int f, int w0, int w1, int w2, int w3, int b, int c) {
    const uint32_t A[3] = { 0, I(LW, S2, T3, 0x824), I(LW, S2, T3, 0x820) }, B[3] = { 0, SM, I(LW, S2, T0, 0x820) }, C[3] = { I(LW, S2, T1, 0x824), I(LW, S2, T1, 0x820), I(LHU, S2, T1, 0x70) }, D[3] = { I(LW, S2, T2, 0x824), I(LW, S2, T2, 0x820), TM(A0) };
    begin();
    line(0); line(0, TM(V0), 0, MV(A0, V0)); line(0);
    line(1, f > 3 ? SM : 0, f > 2 ? SM : 0, f > 1 ? SM : 0, f > 0 ? SM : 0);
    line(1, A[w0], B[w1], C[w2], D[w3]);
    line(1, b > 0 ? SM : 0, b > 1 ? SM : 0, b > 2 ? SM : 0, b > 3 ? SM : 0);
    for (int l = 0; l < 2; l++) { uint32_t w[4] = { 0, 0, 0, 0 }; if (c >> 2 == l) w[c & 3] = TM(V1); line(1, w[0], w[1], w[2], w[3]); }
    line(1); line(0, I(SW, T9, V0, 0), I(SW, T9, V1, 4), I(SW, T9, A0, 8)); line(0, R(T8, 0, 0, 0x08));
}

int main() {
    printf("\ncpu/cold-w23m\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xE00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. Two reads at words 2 and 3 of a cold line, MDEC stores around them; the most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    for (int w3 = 0; w3 < 3; w3++) for (int w2 = 0; w2 < 3; w2++) for (int w1 = 0; w1 < 3; w1++) for (int w0 = 0; w0 < 3; w0++) for (int f = 0; f < 3; f++) for (int b = 0; b < 3; b++) {
        uint16_t mid[8];
        printf("M %d %s %s %s %s %d", NF[f], N0[w0], N1[w1], N2[w2], N3[w3], NB[b]);
        for (int c = 0; c < 8; c++) { write32(0x1F801824u, 0x80000000u); build(NF[f], w0, w1, w2, w3, NB[b], c); run(); printf(" %u", best[1]); mid[c] = best[2]; }
        if (w3 == 2) { int same = 1; for (int c = 1; c < 8; c++) same &= mid[c] == mid[0]; printf(" |"); for (int c = 0; c < (same ? 1 : 8); c++) printf(" %u", mid[c]); }
        printf("\n");
    }
    write32(0x1F801824u, 0x80000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/cold-w23m: Done.\n");
    for (;;) VSync(0);
}
