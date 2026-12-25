/*
 * cpu/cold-save - stores to RAM in a row, as a function saves its registers. (2026-12-23, the cold-io session, AngryEmpath's project.)
 *
 * WHY. 200 blocks drawn from games' cold code (experiments/coldio/real/RESULT.md): the merged timing model's misses are nearly all blocks with RAM stores, and from four in a row on it is worse than the emulator's core.
 *
 * WHAT IT DOES. cold-entry's harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, two closing reads; the most common of 160 runs, less the first read.
 *   The block: n = 1..9 stores from word w of its first line, g no-ops behind each, no-ops to the end of the line; every line of it cold (C) or cached (W).
 *   Where they go: up = the next word each time, dn = the word before, al = two DRAM pages in turn, pg = another 1 KB page each time.
 *   S <where> <C|W> g<g> w<w> c<close> h<checksum of the words and cold flags>  <first closing read>/<second> for n = 1..9
 *   U <where> <C|W> <tail> w<w> c<close> h<checksum> ... for n = 1..6: straight behind the last store lA (lw of the first page), lB (lw of the other page) or IS (lhu I_STAT)
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js cold-save --quiet=6000 --frames=6000`.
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
static uint32_t MTC2(uint32_t rt, uint32_t rd) { return (0x12u << 26) | (4u << 21) | (rt << 16) | (rd << 11); }
static uint32_t MV(uint32_t rd, uint32_t rs) { return R(rs, 0, rd, 0x21); }
static uint32_t TM(uint32_t rt) { return I(LHU, S2, rt, 0x120); }
static void line(int c, uint32_t a = 0, uint32_t b = 0, uint32_t d = 0, uint32_t e = 0) { cold[n >> 2] = c; code[n++] = a; code[n++] = b; code[n++] = d; code[n++] = e; }
static void word(int at, uint32_t x) { code[at] = x; }
static void begin() { n = 0; for (int i = 0; i < 128; i++) cold[i] = 0; }
/* two closing reads: c 0 in two cold lines, c 1 in cached lines behind one cold; then the results go out */
static void finish(int c) {
    if (c == 0) { line(1, 0, TM(A0)); line(1, 0, TM(V1)); }
    else { line(1); line(0); line(0, 0, 0, 0, TM(A0)); line(0, 0, 0, 0, TM(V1)); }
    line(1); line(0, I(SW, T9, V0, 0), I(SW, T9, V1, 4), I(SW, T9, A0, 8), I(SW, T9, A1, 12)); line(0, I(SW, T9, A2, 16), I(SW, T9, A3, 20), I(SW, T9, T6, 24), I(SW, T9, T7, 28)); line(0, R(T8, 0, 0, 0x08));
}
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
static uint32_t hash(uint32_t h) { for (int i = 0; i < n; i++) h = (h ^ code[i]) * 0x01000193u; for (int i = 0; i < n >> 2; i++) h = (h ^ cold[i]) * 0x01000193u; return h; }
static uint32_t store(int p, int i) {
    switch (p) {
        case 0: return I(SW, S0, 0, 0x40 + 4 * i);
        case 1: return I(SW, S0, 0, 0x70 - 4 * i);
        case 2: return I(SW, i & 1 ? S3 : S0, 0, 0x40 + 4 * i);
    }
    return I(SW, S0, 0, 0x40 + 0x400 * i);
}
static uint32_t body[64];
/* the block of n stores; tail 0 none, else the word behind the last store */
static void make(int p, int cc, int g, int w, int num, uint32_t tail, int c) {
    int k = 0; for (int i = 0; i < 64; i++) body[i] = 0;
    for (int i = 0; i < num; i++) { body[w + k] = store(p, i); k += 1 + g; }
    if (tail) { body[w + k] = tail; k++; }
    int last = tail ? w + k - 1 : w + k - 1 - g;
    begin(); line(1); line(1); line(1); for (int i = 0; i < 7; i++) line(0); line(0, TM(T7), 0, MV(V0, T7));
    for (int i = 0; i <= last; i += 4) line(cc, body[i], body[i + 1], body[i + 2], body[i + 3]);
    finish(c);
}
int main() {
    printf("\ncpu/cold-save\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xE00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. the most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    static const char* const PN[4] = { "up", "dn", "al", "pg" }; static const char* const TN[3] = { "lA", "lB", "IS" };
    for (int p = 0; p < 4; p++) for (int cc = 1; cc >= 0; cc--) for (int g = 0; g < 3; g++) for (int w = 0; w < 4; w++) for (int c = 0; c < 2; c++) {
        uint32_t h = 0x811C9DC5u; static uint16_t v[9][2];
        for (int k = 1; k <= 9; k++) { make(p, cc, g, w, k, 0, c); h = hash(h); run(); v[k - 1][0] = best[2]; v[k - 1][1] = best[1]; }
        printf("S %s %c g%d w%d c%d h%08x ", PN[p], cc ? 'C' : 'W', g, w, c, h); for (int k = 0; k < 9; k++) printf(" %d/%d", v[k][0], v[k][1]); printf("\n");
    }
    for (int p = 0; p < 3; p += 2) for (int cc = 1; cc >= 0; cc--) for (int t = 0; t < 3; t++) for (int w = 0; w < 4; w++) for (int c = 0; c < 2; c++) {
        uint32_t h = 0x811C9DC5u; static uint16_t v[6][2]; const uint32_t tw = t == 0 ? I(LW, S0, T0, 0x80) : t == 1 ? I(LW, S3, T0, 0x80) : I(LHU, S2, T0, 0x070);
        for (int k = 1; k <= 6; k++) { make(p, cc, 0, w, k, tw, c); h = hash(h); run(); v[k - 1][0] = best[2]; v[k - 1][1] = best[1]; }
        printf("U %s %c %s w%d c%d h%08x ", PN[p], cc ? 'C' : 'W', TN[t], w, c, h); for (int k = 0; k < 6; k++) printf(" %d/%d", v[k][0], v[k][1]); printf("\n");
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/cold-save: Done.\n");
    for (;;) VSync(0);
}
