/*
 * cpu/warm-blocks - 480 random blocks of cached code: loads and stores to three RAM rows, on-die registers, the SPU, the multiplier, the GTE and its register moves, taken jumps. (2026-12-24, the cold-io session, AngryEmpath's project.)
 *
 * WHY. One small timing model has nearly every number of the grids that hold two instructions at a time (pair-warm, pair-dep, pair-ext) - but it was made from them. Can it time cached code at all? Blocks nobody chose, with everything mixed, and its answers written down before a console ran them.
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock, no disc, every line in the cache. Seven no-ops, Timer 2, three register instructions, the block (5 to 14 instructions), c no-ops (0 or 2), Timer 2, seven no-ops, Timer 2; the most common of 160 runs, less the first read.
 *   blocks.inc holds the instruction words (experiments/coldio/warmdraw/gen.js; shapes.txt there names them).
 *   A line: Y <block> c<c> h<checksum of the words run> <first closing read> <second> | <the block's own Timer 2 reads, four at most>
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js warm-blocks --quiet=6000`.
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

static uint32_t pool[2 * 1024] __attribute__((aligned(4096)));
static uint32_t* code; static int n;
static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t im) { return (op << 26) | (rs << 21) | (rt << 16) | (im & 0xFFFF); }
static uint32_t R(uint32_t rs, uint32_t rt, uint32_t rd, uint32_t f) { return (rs << 21) | (rt << 16) | (rd << 11) | f; }
static uint32_t TM(uint32_t rt) { return I(LHU, S2, rt, 0x120); }
static void w(uint32_t x) { code[n++] = x; }
static void nops(int k) { while (k--) w(0); }
static uint16_t best[8];
__attribute__((noinline, aligned(16))) static void ceRun() {
    static uint16_t got[RUNS][8]; int top = 0, tn = 0;
    for (int r = 0; r < RUNS + 2; r++) {   /* two runs bring the lines in */
        for (volatile int z = 0; z < (r & 31); z++) {}
        ce_call(code);
        if (r < 2) continue;
        for (int i = 1; i < 8; i++) got[r - 2][i] = (uint16_t)(ce_out[i] - ce_out[0]);
    }
    for (int r = 0; r < RUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < RUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][2] < got[top][2])) { tn = k; top = r; }
    }
    for (int i = 1; i < 8; i++) best[i] = got[top][i];
}
struct Block { uint8_t len, t; uint32_t x[14]; };
static const Block B[] = {
#include "blocks.inc"
};
static uint32_t build(const Block& b, int c) {
    n = 0; nops(7); w(TM(T7)); w(0); w(R(T7, 0, V0, 0x21)); w(0); for (int i = 0; i < b.len; i++) w(b.x[i]); nops(c); w(TM(A0)); nops(7); w(TM(V1)); nops(4);
    static const uint8_t rg[8] = { V0, V1, A0, A1, A2, A3, T6, T7 }; for (int i = 0; i < 8; i++) w(I(SW, T9, rg[i], 4 * i)); w(R(T8, 0, 0, 0x08)); w(0);
    uint32_t h = 0x811C9DC5u; for (int i = 0; i < n; i++) h = (h ^ code[i]) * 0x01000193u;
    return h;
}

int main() {
    printf("\ncpu/warm-blocks\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x200 && a < 0xE00 && b >= 0x200 && b < 0xF40) break; }   /* the block's 200h bytes of cache away from what calls it */
    code = pool + off / 4;
    printf("caller at %03x and %03x, block at %03x. The most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    int id = 0; for (const Block& b : B) { id++; for (int c = 0; c < 4; c += 2) {
        const uint32_t h = build(b, c); ce_flush(); ceRun();
        printf("Y %03d c%d h%08x %d %d |", id, c, (unsigned)h, best[2], best[1]); for (int i = 0; i < b.t && i < 4; i++) printf(" %d", best[3 + i]); printf("\n");
    } }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/warm-blocks: Done.\n");
    for (;;) VSync(0);
}
