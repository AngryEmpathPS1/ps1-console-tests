/*
 * cpu/cold-entry - does the same cold code cost the same whatever ran before it, and what does a load behind a load cost at a line's end? (2026-12-23, the cold-io session, AngryEmpath's project.)
 *
 * WHY. The read-through of src/psx.js (experiments/readthrough/SUMMARY.md, groups 2, 6, 7) found rules that do what no test has the case for: a run of cold lines keeps fields of the run before it, a scratchpad store switches a hold off for the
 * rest of the run, a load pair whose first value is read at once charges a cycle to whichever fill comes next, a wait's forecast lacks that cycle. Ridge Racer reaches them thousands of times in 30 frames.
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock, no disc, generated code. Every block runs once to be cached, then the lines that shall be cold are replaced (a jr ra each, 4 KB further on), then it runs; the most common of 160 results, each run started later
 * against the DRAM refresh. Times are less the block's own first Timer 2 read.
 *   H <shape>: three cold lines of history, eight cached lines, the shape's cached lines, cold lines. A column per history, what its last line holds: nop, four sw A, four sw B, lw A, lw B, an on-die store, a second read at word 3, lw and a write of it, a scratchpad store.
 *      c0: closing reads in two cold lines (they wait for the bus). c1: one cold line and the closing reads in cached ones (they wait for the CPU alone).
 *      One number per history everywhere = nothing is carried over.
 *   S <store> <loads>: a store at word 1 of a cold line, K cold lines of no-ops (0 1 2 3 4 5), four lines that end on a load (or two), the close.
 *   U <reader> w<w>: load P, load Q, reader, for 1 2 3 lines; behind them nothing / a use of Q. RR = Ridge Racer's own words at 80046220h.
 *   J <reader> w<w>: lw ra; lw; reader ... to a line that is cold / cached / one or three cached and then cold.
 *   T <kind> <registers>: a read at word 3 of six cold lines, the values taken in the line after (Timer 2) and the close.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js cold-entry --quiet=6000`.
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
#define SWA(k) I(SW, S0, 0, 0x40 + 4 * (k))
#define SWB(k) I(SW, S3, 0, 0x40 + 4 * (k))
#define LWA(rt, k) I(LW, S0, rt, 0x80 + 4 * (k))
#define LWB(rt, k) I(LW, S3, rt, 0x80 + 4 * (k))
#define OR(rd, rs) R(rs, rs, rd, 0x25)

static void history(int h) {
    line(1); if (h == 6) line(1, 0, 0, 0, TM(T7)); else line(1);
    switch (h) {
        case 0: line(1); break;
        case 1: line(1, SWA(4), SWA(5), SWA(6), SWA(7)); break;
        case 2: line(1, SWB(4), SWB(5), SWB(6), SWB(7)); break;
        case 3: line(1, 0, LWA(T7, 4)); break;
        case 4: line(1, 0, LWB(T7, 4)); break;
        case 5: line(1, 0, I(SH, S2, 0, 0x108)); break;
        case 6: line(1, 0, 0, 0, TM(T7)); break;
        case 7: line(1, 0, LWA(T7, 4), OR(T7, T1), 0); break;
        case 8: line(1, 0, I(SW, S1, 0, 0x20)); break;
    }
    for (int i = 0; i < 7; i++) line(0);
    line(0, TM(T7), 0, MV(V0, T7));   /* into the history's own register: a read of another one in between would end the run of reads into t7 */
}
enum { SHAPES = 20 };
static const uint8_t KEEP[SHAPES] = { 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };   /* the others printed one number under every rule tried (2026-12-23) */
static const char* const SN[SHAPES] = { "sA,sA|sA", "sB,sA|sA", "sA,lA|--", "lA,lA|--", "lB,lA|--", "--,T2|--", "T2,T2|--", "lA,--,sA", "lA,sA,us", "4s|----", "4s|---l", "4s|---s", "4s|---T", "1s|---s", "sA,sA,T2", "sB,sA,T2", "lA,lA,T2", "--,lA,T7", "--,sA,T7", "lA,lA,lA" };
static void shape(int s) {

    if (s >= 9 && s <= 12) line(0, SWA(0), SWB(0), SWA(1), SWB(1)); else if (s == 13) line(0, 0, 0, 0, SWA(0));
    switch (s) {
        case 0: line(0, SWA(0), 0, 0, SWA(1)); line(1, SWA(2)); break;
        case 1: line(0, SWB(0), 0, 0, SWA(1)); line(1, SWA(2)); break;
        case 2: line(0, SWA(0), 0, 0, LWA(T0, 0)); break;
        case 3: line(0, 0, LWA(T0, 0), 0, LWA(T1, 1)); break;
        case 4: line(0, 0, LWB(T0, 0), 0, LWA(T1, 1)); break;
        case 5: line(0, 0, 0, 0, TM(A1)); break;
        case 6: line(0, 0, 0, TM(A1), TM(A2)); break;
        case 7: line(0, LWA(T0, 0), 0, 0, SWA(1)); break;
        case 8: line(0, 0, LWA(T0, 0), SWA(1), OR(T1, T0)); break;
        case 9: line(0); break;
        case 10: line(0, 0, 0, 0, LWA(T0, 0)); break;
        case 11: case 13: line(0, 0, 0, 0, SWA(2)); break;
        case 12: line(0, 0, 0, 0, TM(A1)); break;
        case 14: line(0, 0, SWA(0), SWA(1), TM(A1)); break;
        case 15: line(0, 0, SWB(0), SWA(1), TM(A1)); break;
        case 16: line(0, 0, LWA(T0, 0), LWA(T1, 1), TM(A1)); break;
        case 17: line(0, 0, 0, LWA(T0, 0), TM(T7)); break;
        case 18: line(0, 0, 0, SWA(0), TM(T7)); break;
        case 19: line(0, 0, LWA(T0, 0), LWA(T1, 1), LWA(T2, 2)); break;
    }
}

int main() {
    printf("\ncpu/cold-entry\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xE00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. Cold code after different code; the most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    for (int s = 0; s < SHAPES; s++) for (int c = 0; c < 2; c++) {
        if (!KEEP[s]) continue;
        printf("H %s c%d", SN[s], c);
        for (int h = 0; h < 9; h++) {
            begin(); history(h); shape(s); finish(c); run();
            if (s == 5 || s == 12 || (s >= 14 && s <= 16)) printf(" %d/%d/%d", best[3], best[2], best[1]); else if (s == 6) printf(" %d,%d/%d/%d", best[3], best[4], best[2], best[1]); else printf(" %d/%d", best[2], best[1]);
        }
        printf("\n");
    }
    static const int KS[6] = { 0, 1, 2, 3, 4, 5 }; static const char* const XN[3] = { "none", "spad", "ram " };
    for (int l = 0; l < 1; l++) for (int x = 0; x < 2; x++) {
        printf("S %s %s", XN[x], l ? "2" : "1");
        for (int k = 0; k < 6; k++) {
            begin(); line(0, TM(V0)); line(1); line(1, 0, x == 0 ? 0 : x == 1 ? I(SW, S1, 0, 0x20) : SWB(0));
            for (int i = 0; i < KS[k]; i++) line(1);
            for (int i = 0; i < 4; i++) line(1, 0, 0, l ? LWA(T0 + 2 * i, 2 * i) : 0, LWA(T1 + 2 * i, 2 * i + 1));
            finish(0); run(); printf(" %d/%d", best[2], best[1]);
        }
        printf("\n");
    }
    static const char* const UN[6] = { "nop ", "or P", "mtcP", "sw P", "or Q", "RR  " };
    for (int u = 0; u < 6; u++) for (int w = 0; w < 2; w++) {
        if (u == 5 ? w : !w || u > 2) continue;
        printf("U %s w%d", UN[u], u == 5 ? 1 : w);
        for (int g = 0; g < 2; g++) for (int k = 1; k <= 3; k++) {
            begin(); line(0, TM(V0)); line(1);
            for (int i = 0; i < k; i++) {
                if (u == 5) { line(1, I(LWC2, S0, 4, 0x8C + 16 * i), LWA(T4, 4 * i), LWA(T5, 4 * i + 1), MTC2(T4, 5)); continue; }
                const uint32_t rd = u == 0 ? 0 : u == 1 ? OR(T6, T4) : u == 2 ? MTC2(T4, 5) : u == 3 ? I(SW, S0, T4, 0x40) : OR(T6, T5);
                if (w == 0) line(1, LWA(T4, 2 * i), LWA(T5, 2 * i + 1), rd, 0); else line(1, 0, LWA(T4, 2 * i), LWA(T5, 2 * i + 1), rd);
            }
            if (u == 5) line(1, 0x000C6402u, 0x000D7400u, 0x018E6025u, 0x000D6C02u); else if (g) line(1, 0, OR(T6, T5));
            if (u == 5 && g) line(1, I(0x3A, S0, 4, 0x40), I(0x3A, S0, 5, 0x44), SWA(2), SWA(3));   /* swc2, swc2, two stores, as there */
            finish(1); run(); printf(" %d/%d", best[2], best[1]);
        }
        printf("\n");
    }
    static const char* const JN[3] = { "jr      ", "nop jr  ", "or jr   " }; static const char* const TN[4] = { "cold", "warm", "w1 c", "w3 c" };
    uint32_t* const slot = (uint32_t*)(ce_data + 0xC0);
    for (int j = 0; j < 2; j++) for (int w = 0; w < 1; w++) {
        printf("J %sw%d", JN[j], w);
        for (int t = 0; t < 4; t++) {
            begin(); line(0, TM(V0)); line(1);
            uint32_t q[8] = { 0, 0, 0, 0, 0, 0, 0, 0 }; int m = w;
            q[m++] = LWA(T7, 16); q[m++] = LWA(T6, 17); if (j == 1) q[m++] = 0; else if (j == 2) q[m++] = OR(T5, T7);
            if (j == 2) q[m++] = 0;
            q[m++] = R(T7, 0, 0, 0x08); q[m++] = 0;
            line(1, q[0], q[1], q[2], q[3]); line(1, q[4], q[5], q[6], q[7]); line(0);
            *slot = (uint32_t)(code + n);
            if (t == 1) for (int i = 0; i < 2; i++) line(0); else if (t >= 2) for (int i = 0; i < (t == 2 ? 1 : 3); i++) line(0);
            const int first = n >> 2; finish(0); if (t == 1) cold[first] = cold[first + 1] = 0;
            run(); printf(" %d/%d", best[2], best[1]);
        }
        printf("\n");
    }
    static const char* const KN[4] = { "T2 ", "IST", "SPU", "ROM" }; static const char* const GN[4] = { "same", "alt ", "lw= ", "lw# " };
    for (int k = 0; k < 4; k += 3) for (int g = 0; g < 2; g++) {
        begin(); line(0, TM(V0)); line(1);
        static const int VR[5] = { A1, A2, A3, T6, T7 };
        int prev = 0;
        for (int i = 0; i < 6; i++) {
            const int rt = g == 1 && (i & 1) ? T1 : T0;
            line(1, 0, i && i < 6 ? MV(VR[i - 1], prev) : 0, g >= 2 ? LWA(g == 2 ? T0 : T2, i) : 0, k == 0 ? TM(rt) : k == 1 ? I(LHU, S2, rt, 0x070) : k == 2 ? I(LHU, S2, rt, 0xDAE) : I(LW, S4, rt, 0x100 + 4 * i));
            prev = rt;
        }
        finish(0); run();
        printf("T %s %s %d/%d", KN[k], GN[g], best[2], best[1]); if (k == 0) for (int i = 3; i < 8; i++) printf(" %d", best[i]);
        printf("\n");
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/cold-entry: Done.\n");
    for (;;) VSync(0);
}
