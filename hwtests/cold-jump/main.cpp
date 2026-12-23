/*
 * cpu/cold-jump - taken jumps out of and into cold lines, one at a time. (2026-12-23, the cold-io session, AngryEmpath's project.)
 *
 * WHY. In a race in Ridge Racer a quarter of all cycles are cold code, and nearly half of that is in lines a taken jump leaves or enters (experiments/coldio/coldreach). hwtests/cold-branch has jumps from cold lines
 * back to cached code; nothing times the target's word, a target in the line still being filled, or a jr whose register was only just loaded, one event at a time.
 *
 * WHAT IT DOES. cold-w23c's harness: interrupts off, Timer 2 at the system clock, no disc, generated code; a cached line with the first Timer 2 read, a cached line of no-ops, the jump, the closing Timer 2 read c words behind the target's first; the most common of 160.
 *   F <beq|jr> <source><target> b<b> t<t> <slot>: a taken beq $0,$0 or a jr by a register set long before, at word b of a line that is C cold or W cached (b 3: its delay slot is word 0 of the next line, in the same state), to word t of a line further on, C or W. c = 0..4. slot: -- a no-op, lA a RAM load.
 *   S <next> b<b> d<d> <slot>: a taken beq at word b of a cold line to d words on (2 = right behind the delay slot): into the line still being filled or the next one, C or W. c = 0..3. slot: --, lA, sA a RAM store.
 *   R <state> w<w> k<k> <fill> <target>: lw t7 (which holds the target already: with k 0 the jr reads the old value) at word w, k no-ops, jr t7, a no-op; the code C or W (W: w 0 only). fill: -- or l6, another RAM load right behind the lw. target: W, C a line further on, nx the word behind the delay slot. c = 0..3.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js cold-jump --quiet=6000`.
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

#define BEQ(from, to) I(4, 0, 0, (uint32_t)((to) - (from) - 1))
static uint32_t W[64]; static uint8_t C[16];
static void put(int nl) { begin(); for (int l = 0; l < nl; l++) line(C[l], W[4 * l], W[4 * l + 1], W[4 * l + 2], W[4 * l + 3]); }
/* the block: line 0 t7 = the target, 1 the first read, 2 no-ops, 3.. the case, E the results, E + 1 the way back */
static void start(int tgt) { for (int i = 0; i < 64; i++) W[i] = 0; for (int i = 0; i < 16; i++) C[i] = 0; const uint32_t a = (uint32_t)(code + tgt); W[0] = I(LUI, 0, T7, a >> 16); W[1] = I(0x0D, T7, T7, a); W[4] = TM(V0); *(volatile uint32_t*)(ce_data + 0x200) = a; }
static void finish(int e) { W[4 * e] = I(SW, T9, V0, 0); W[4 * e + 1] = I(SW, T9, V1, 4); W[4 * e + 2] = I(SW, T9, V1, 8); W[4 * e + 4] = R(T8, 0, 0, 0x08); put(e + 2); run(); }
static void far(int jr, int src, int tgt, int b, int t, int slot, int c) {
    const int j = 12 + b, to = 24 + t; start(to);
    W[j] = jr ? R(T7, 0, 0, 0x08) : BEQ(j, to); W[j + 1] = slot ? LWA(T1, 1) : 0; W[to + c] = TM(V1);
    C[3] = src; C[4] = src && b == 3; C[6] = C[7] = tgt; finish(8);
}
static void shrt(int next, int b, int d, int slot, int c) {
    const int j = 12 + b, to = j + d; start(to);
    W[j] = BEQ(j, to); W[j + 1] = slot == 2 ? SWA(1) : slot ? LWA(T1, 1) : 0; W[to + c] = TM(V1);
    C[3] = 1; C[4] = next; finish(7);
}
static void reg(int st, int w, int k, int l6, int tgt, int c) {
    int p = 12 + w; const int j = p + 1 + l6 + k, to = tgt == 2 ? j + 2 : 28; start(to);
    W[p++] = I(LW, S0, T7, 0x200); if (l6) W[p++] = LWA(T6, 1); W[j] = R(T7, 0, 0, 0x08); W[to + c] = TM(V1);
    for (int l = 3; l < (tgt == 2 ? 7 : 6); l++) C[l] = st; if (tgt != 2) C[7] = C[8] = tgt; finish(9);
}

int main() {
    printf("\ncpu/cold-jump\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xE00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. Taken jumps out of and into cold lines; the most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    static const char* const SL[3] = { "--", "lA", "sA" }; static const char* const TG[3] = { "W", "C", "nx" };
    for (int jr = 0; jr < 2; jr++) for (int s = 1; s >= 0; s--) for (int t = 1; t >= 0; t--) for (int b = 0; b < 4; b++) for (int w = 0; w < 4; w++) for (int sl = 0; sl < 2; sl++) {
        printf("F %s %c%c b%d t%d %s", jr ? "jr" : "beq", s ? 'C' : 'W', t ? 'C' : 'W', b, w, SL[sl]); for (int c = 0; c < 5; c++) { far(jr, s, t, b, w, sl, c); printf(" %u", best[1]); } printf("\n");
    }
    for (int nx = 1; nx >= 0; nx--) for (int b = 0; b < 4; b++) for (int d = 2; d < 6; d++) for (int sl = 0; sl < 3; sl++) {
        printf("S %c b%d d%d %s", nx ? 'C' : 'W', b, d, SL[sl]); for (int c = 0; c < 4; c++) { shrt(nx, b, d, sl, c); printf(" %u", best[1]); } printf("\n");
    }
    for (int st = 0; st < 2; st++) for (int w = 0; w < (st ? 4 : 1); w++) for (int k = 0; k < 5; k++) for (int l6 = 0; l6 < 2; l6++) for (int t = 0; t < 3; t++) {
        printf("R %c w%d k%d %s %s", st ? 'C' : 'W', w, k, l6 ? "l6" : "--", TG[t]); for (int c = 0; c < 4; c++) { reg(st, w, k, l6, t, c); printf(" %u", best[1]); } printf("\n");
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/cold-jump: Done.\n");
    for (;;) VSync(0);
}
