/*
 * bus/bus-judgeb - 500 random blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-judge's blocks, every run steered to its own place of the refresh, all of them printed (Y rows: numbers @ the bytes that gave them).
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> @<Timer 2's low byte at the first reading of the run that is printed> [STUCK: a channel never ended and was stopped; the row does not count]
 *   CAL before / middle / behind: eight cold lines of no-ops without a DMA, each of 160 runs as <low byte>:<first closing read>. The refresh comes every 256 cycles and Timer 2 wraps at 65,536, so the byte stands still against it as long as the program runs; from one start to the next it does not.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-judgeb --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE 0x1F801124u
#define RUNS 160
enum { LUI = 0x0F, LW = 0x23, LHU = 0x25, SW = 0x2B, SH = 0x29, LWC2 = 0x32, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16, S1 = 17, S2 = 18, S3 = 19, S4 = 20, S5 = 21, S6 = 22, T8 = 24, T9 = 25 };
extern "C" { void ce_flush(void); void ce_call(void* code, uint32_t go1, uint32_t go2); void ce_cu2(void); extern uint32_t ce_out[8]; extern uint8_t ce_data[]; }
static uint32_t dsrc[256] __attribute__((aligned(1024))), dlist[256] __attribute__((aligned(1024))), dnode[256] __attribute__((aligned(1024)));   /* zeros a DMA reads (GP0 no-ops, sound, a table); where channel 6 writes */
static int ch1, ch2; static uint32_t madr[2], bcr[2], go[2];
/* the registers a block finds: s0 data A, s3 data B (another DRAM page), s1 the scratchpad, s2 1F801000h, s4 the BIOS, t9 the results; t8 the way back */
__asm__(".text\n.set push\n.set noreorder\n.set noat\n"
    ".global ce_flush\nce_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
    ".global ce_cu2\nce_cu2:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n"
    ".balign 16\n.global ce_call\nce_call:\n  addiu $sp, $sp, -40\n  sw $ra, 0($sp)\n  sw $s0, 4($sp)\n  sw $s1, 8($sp)\n  sw $s2, 12($sp)\n  sw $s3, 16($sp)\n  sw $s4, 20($sp)\n  sw $s5, 24($sp)\n  sw $s6, 28($sp)\n  move $s5, $a1\n  move $s6, $a2\n"
    "  lui $s0, %hi(ce_data)\n  addiu $s0, $s0, %lo(ce_data)\n  lui $s3, 1\n  addiu $s3, $s3, -32768\n  addu $s3, $s3, $s0\n  lui $s1, 0x1F80\n  lui $s2, 0x1F80\n  ori $s2, $s2, 0x1000\n  lui $s4, 0x9FC0\n  lui $t9, %hi(ce_out)\n  addiu $t9, $t9, %lo(ce_out)\n"
    "  li $t0, 24\n1:\n  bnez $t0, 1b\n  addiu $t0, $t0, -1\n  jalr $t8, $a0\n  nop\n"
    "  lw $ra, 0($sp)\n  lw $s0, 4($sp)\n  lw $s1, 8($sp)\n  lw $s2, 12($sp)\n  lw $s3, 16($sp)\n  lw $s4, 20($sp)\n  lw $s5, 24($sp)\n  lw $s6, 28($sp)\n  jr $ra\n  addiu $sp, $sp, 40\n.set pop\n"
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
    if (ch1 >= 0) {   /* the channels' end, polled in cached lines right behind the close: Timer 2 into t7 (its first reading is in v0 as well) */
        line(0, I(LUI, 0, T2, 0x100), I(0x09, 0, T3, 1000), I(LW, S2, T0, 0x088 + 16 * ch1), I(LW, S2, T1, 0x088 + 16 * (ch2 >= 0 ? ch2 : ch1)));   /* 1,000 turns at most: ceRun then stops the channel and marks the row */
        line(0, I(0x09, T3, T3, -1), R(T0, T1, T0, 0x25), I(0x04, T3, 0, 3), R(T0, T2, T0, 0x24)); line(0, I(0x05, T0, 0, -7), 0, TM(T7)); }
    line(1); line(0, I(SW, T9, V0, 0), I(SW, T9, V1, 4), I(SW, T9, A0, 8), I(SW, T9, A1, 12)); line(0, I(SW, T9, A2, 16), I(SW, T9, A3, 20), I(SW, T9, T6, 24), I(SW, T9, T7, 28)); line(0, R(T8, 0, 0, 0x08));
}
static void w32(uint32_t a, uint32_t v) { *(volatile uint32_t*)a = v; }
static uint32_t r32(uint32_t a) { return *(volatile uint32_t*)a; }
static void w16(uint32_t a, uint16_t v) { *(volatile uint16_t*)a = v; }
static uint32_t min_[32] __attribute__((aligned(16))), mpad[32] __attribute__((aligned(16))), mquant[32] __attribute__((aligned(16))), mscale[32] __attribute__((aligned(16))), mout[64] __attribute__((aligned(16)));
static void wait(uint32_t turns) { __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(turns)); }
/* before each run: every channel idle, then the channels' addresses, counts and devices */
__attribute__((noinline)) static void prep() {
    for (int k = 0; k < 2; k++) { const int c = k ? ch2 : ch1; if (c < 0) continue; const uint32_t d = 0x1F801080u + 16 * c;
        for (int z = 0; z < 100000 && (r32(d + 8) & 0x01000000u); z++) {}
        if (c == 0 && ch1 != 1 && ch2 != 1) { w32(0x1F801824u, 0x80000000u); wait(60); w32(0x1F801824u, 0x60000000u); w32(0x1F801820u, 0x40000001u); wait(200); }
        if (c == 1) {   /* a decode of 64 words, half of them in: 32 words wait for channel 1, and channel 0's 32 are padding */
            w32(0x1F801824u, 0x80000000u); wait(60); w32(0x1F801824u, 0x60000000u); w32(0x1F801820u, 0x20000000u | 64u); for (int i = 0; i < 32; i++) w32(0x1F801820u, min_[i]); for (int z = 0; z < 6000 && !(r32(0x1F801824u) & 0x08000000u); z++) {} wait(200); }   /* until its words wait (bit 27); bounded */
        if (c == 2) { for (int z = 0; z < 100000 && !(r32(0x1F801814u) & 0x04000000u); z++) {} }
        if (c == 4) { w16(0x1F801DA6u, 0x1000); }
        w32(d, madr[k]); w32(d + 4, bcr[k]); }
}
static int cal = 0, lowb; static uint16_t got[RUNS][9]; static uint8_t low[RUNS];
static uint16_t best[16]; static int stuck;
/* start a run at a chosen byte of Timer 2: read it, burn what is missing */
__attribute__((noinline, aligned(16))) static void steer(uint32_t target) {
    __asm__ volatile(".set push\n.set noreorder\n.set noat\n  lui $t0, 0x1F80\n  lhu $t1, 0x1120($t0)\n  nop\n  subu $t1, %0, $t1\n  andi $t1, $t1, 255\n  andi $t2, $t1, 1\n  beqz $t2, 1f\n  nop\n  nop\n1: srl $t1, $t1, 1\n2: bnez $t1, 2b\n  addiu $t1, $t1, -1\n.set pop" : : "r"(target) : "t0", "t1", "t2", "memory");
}
__attribute__((noinline, aligned(16))) static void ceRun(const uint32_t* list, int count) {
    int top = 0, tn = 0;
    for (int r = 0; r < RUNS + 1; r++) {
        prep();
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        steer((uint32_t)(r * 8 / 5));
        ce_call(code, go[0], go[1]);
        if (ch1 >= 0) { const uint32_t a = 0x1F801088u + 16 * ch1, b = ch2 >= 0 ? 0x1F801088u + 16 * ch2 : a; if ((r32(a) | r32(b)) & 0x01000000u) { w32(a, 0); w32(b, 0); stuck = 1; } }
        if (!r) continue;
        low[r - 1] = (uint8_t)ce_out[0];
        for (int i = 1; i < 8; i++) got[r - 1][i] = (uint16_t)(ce_out[i] - ce_out[0]); got[r - 1][8] = ch1 >= 0 ? (uint16_t)(ce_out[7] - ce_out[0]) : 0;
    }
    for (int r = 0; r < RUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < RUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][1] < got[top][1])) { tn = k; top = r; }
    }
    for (int i = 1; i < 9; i++) best[i] = got[top][i];
    lowb = low[top]; if (cal) { for (int r = 0; r < RUNS; r++) printf(" %d:%d", low[r], got[r][2]); printf("\n"); }
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < RUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
}
/* the calibration's own copy: every run steered */
__attribute__((noinline, aligned(16))) static void calRun(const uint32_t* list, int count) {
    int top = 0, tn = 0;
    for (int r = 0; r < RUNS + 1; r++) {
        prep();
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        steer((uint32_t)(r * 8 / 5));
        ce_call(code, go[0], go[1]);
        if (ch1 >= 0) { const uint32_t a = 0x1F801088u + 16 * ch1, b = ch2 >= 0 ? 0x1F801088u + 16 * ch2 : a; if ((r32(a) | r32(b)) & 0x01000000u) { w32(a, 0); w32(b, 0); stuck = 1; } }
        if (!r) continue;
        low[r - 1] = (uint8_t)ce_out[0];
        for (int i = 1; i < 8; i++) got[r - 1][i] = (uint16_t)(ce_out[i] - ce_out[0]); got[r - 1][8] = ch1 >= 0 ? (uint16_t)(ce_out[7] - ce_out[0]) : 0;
    }
    for (int r = 0; r < RUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < RUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][1] < got[top][1])) { tn = k; top = r; }
    }
    for (int i = 1; i < 9; i++) best[i] = got[top][i];
    lowb = low[top]; if (cal) { for (int r = 0; r < RUNS; r++) printf(" %d:%d", low[r], got[r][2]); printf("\n"); }
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < RUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
}
static void run() {
    static uint32_t list[128]; int c = 0;
    for (int i = 0; i < n >> 2; i++) { alias[4 * i] = R(31, 0, 0, 0x08); alias[4 * i + 1] = alias[4 * i + 2] = alias[4 * i + 3] = 0; if (cold[i]) list[c++] = (uint32_t)(alias + 4 * i); }
    ce_flush();
    if (cal) calRun(list, c); else ceRun(list, c);
}
static const char* const X[] = {
    "B126 - C sA - t lA / W sG lG - sA / W lS - - lA / W lA - lR b / C - - - lA / W - lA lA lA",
    "B127 2l:4x4+6:63 C - G - H / C sB lA lG - / W - lA sA sA / W - - sB lA",
    "B128 2:16x3+1:32x1 C b G H - / C - - b - / C sP - sA lA / C - lS lD lA / W T lA - u / C lB lA lA - / C lB - lP lB / C lA sA u lA",
    "B129 2l:3x4+6:63 W lA - G sB / W H - lA - / C lA sB - lG / W u sB u - / C lS lA b lA / W t lA - u / W sB lA lB lA / C lP lA lA -",
    "B130 1:32x1+0:32x1 C lA sA G sB / C H b lG - / C - lA T b / C sA b lA lB / W sA lB sA lB / W b lS t - / W I sB - sB / W - - lB lA",
    "B131 0:32x1+1:32x1 C G lB H - / C - - b - / C - sA lA - / C b lB lA lA / W - lB - sA",
    "B132 1:32x1+0:32x1 C G lA sA - / C lB H sB lB / W lG - lG -",
    "B133 2:16x5 C G sA lA lA / W T sA - sS / W - - T lA / W - - lB lA / C - - lA sA / W sA lS - lB / C b u b - / W u sA - t",
    "B134 2:16x4+1:32x1 W lB lA G H / W - - u lA / W lA lA - lA",
    "B135 1:32x1 C lA - lA t / C G - lA lB / W - lB - lS",
    "B136 0:32x1+1:32x1 C G lA u H / C sA lC - lC / W - b sA sB / C sA sA T u / C T - sA lA / W sA u sB - / W - - lC - / W lS - lA sG",
    "B137 2:8x6 W - - G - / C lB - lA sA / C lA u u sA",
    "B138 6:100 W - sA lR G / W - sS t lA / W b sA lA lA / W lA b sA - / W - lG sA - / C lA lR t sB",
    "B139 2b:200 C I - sA sA / W G lA - u / W lA u sP sB / W - - sA T",
    "B140 2l:7x9 W - - lG G / W - - u - / W lD - sA sD / C lA - T - / C lA sB - lA / W - u lB - / C u - - lA / C - lA t u",
    "B141 1:32x1 C lB lB G b / C lS - - lB / W sA lB sA sA / C sA lA - -",
    "B142 2:16x4+1:32x1 C lA sA lG G / C - - - lB / W lA H sP -",
    "B143 2:16x3 W sP - lA - / C G lS sB b / W u u t -",
    "B144 1:32x1 W sA lA G u / W - - sS - / W lA sG sP sA / C lB sA lD sA",
    "B145 2:8x5 W lR - G sA / W sP sP lA - / C sB u lB lB / W lA lA b - / W - - lB sB / W lB - b lC / W - lG T lS",
    "B146 - C b lB - lB / C u lA lB u / W u sS - - / W sA - u u",
    "B147 4:16x3 C lA G - T / W lG - lA - / W u sB - lA / C lG sA - lA / W b - u lA",
    "B148 0:32x1 W lA G sA b / C - lG lC u / W lS T lP - / C lA - u t",
    "B149 2l:4x4 W lG G lG - / W lA - - lP / W u lB sA lA / W - sA lA - / W lS - - lA / W lA - lS - / W - sA lG lB",
    "B150 - W lA - lB sA / C lB b sA - / C lA T - sA",
    "B151 0:32x1+1:32x1 W sA t G - / C sB - H sA / W lC b - - / W sG lA u -",
    "B152 0:32x1+1:32x1 W sB lA G lA / C H - - lA / C lB lA - lA / C lA - - - / C - sA - -",
    "B153 0:32x1+1:32x1 W sA sA G T / W T - lB - / W H lC lB b / C lA lA lA I / W - sB lA - / W u u - lA",
    "B154 2b:40 W lA sA lA lA / W G lA lA sA / C lG - sD lA / C sA - - sA",
    "B155 2:16x4+4:16x2 C lA u - G / C lA - H - / W - u u -",
    "B156 - C - sG - lA / C - lB sA - / W sA lS - sA",
    "B157 2:4x2 C lG - - G / C - b - u / W t - sB sB / C - u lD lG",
    "B158 2l:3x4+6:16 W G sD H lA / C sA lA T lB / W - lB lB b / W t lG sB lA / C - lA lA u",
    "B159 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG / W - - sA sB / C lG sA lB sA",
    "B160 - C b - - sB / W - lA u u / C - sD lA sA / W sA sA - -",
    "B161 2:16x3 C sD b sA - / W G sA lA - / W t - lA lA / W lS sA lA sB / W lB t lB t / W - lP - - / W - lA sA lB",
    "B162 2l:2x4+6:16 W - - - lA / W G lA T - / C lG lA H -",
    "B163 6:16 W - lA b G / C - - lA T / C sB - u sA / W lA sS - lA / C - - - sA / W lA T b - / W I u T -",
    "B164 1:32x1 C lG lA G lA / W - - T - / W lA lG - lA",
    "B165 0:32x1+1:32x1 C lA G lA H / W sG - lA lP / C lA - sA u / W lA sS - sS / W lA b lA lG / W - lA lA lB / W lA sG lS -",
    "B166 4:16x2+6:63 C lA sA - - / C G sP I - / C T - H -",
    "B167 0:32x1+1:32x1 W b lG G lA / C lA - lS t / C H - lA lA",
    "B168 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA lS / W - lB u - / W - - - - / W u - lA sA",
    "B169 2:16x3+1:32x1 C t sA lA lA / W G lA H sS / W u b sB -",
    "B170 0:32x1+1:32x1 C lB - b G / W lB - u lS / W H - lA - / W T sB - lA / W t - - T / W lS sB u u / C lA - - -",
    "B171 4:16x2 C G lG lA lB / W lB - b T / W u sA - sA",
    "B172 2c:3,6,32 C lA lA G u / C lA b t lA / W - sB - lD / W lR u sS lA / C - u - lA",
    "B173 2l:3x4+6:16 W - lA sS G / W - lS H - / C u lA - T / W - - u lA / W sA b - lA / C - lA lP - / C - lA u sA",
    "B174 2:4x1 W G lA b lA / W sA t sB - / W I lA T -",
    "B175 0:32x1+1:32x1 W G lA - lG / C T - H b / W - sG - sA / W lS sA sB sP",
    "B176 2:4x2 W lA G lB u / W - u sA - / C b - lS sB / W - u sD - / C - sA lA lS",
    "B177 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t / W u sA b lS / W sA - I -",
    "B178 4:4x1 W - lB G lG / W lA lB lC sB / W u lA b - / W sA sS sB t / W lA - - - / W - b lA lR",
    "B179 2l:5x12 W lA - G sP / W - lA T lA / C lA - sA lA / W b - sB sA / C b - - u / W - sA sA - / C lA sA - - / W sA lA lS -",
    "B180 2:16x3+0:32x1 C G sA lA lA / C H - sA lB / C lA u lG lA / W lB - sP sB / W - lA u - / W - sP u lB / W u T - u / W lD lA - -",
    "B181 2l:3x4 C sA lA b G / C u lB - lB / C lA sA t - / C - lA lA - / W sA sA - u / C - lA sA - / W lB lC I lP",
    "B182 2:8x4 C lA - - G / W - - lA lG / C - T - lA / W u sA sA lA / W sA lA sB lA",
    "B183 2:16x4 C - sA - - / W G b lA - / W lG - lB lA / W - sB t u",
    "B184 2l:2x0 C G - T lA / W sA u lS lP / W lB - - lB / W - sB lA b / W lG T lA T / W u T lA sA / C - u - lB / C - I lA lA",
    "B185 2l:8x1 W G lA b - / W - lA lA sP / C u - lA - / C lG - lS T",
    "B186 0:32x1 W G lA b - / C b - - lA / C lA sA lB u / C lA - u lB / C sB sA sB sA / W sA lA - lB / W u - sS lB / W t lD - -",
    "B187 2l:2x0 W - t G lA / W lB lB lP lG / W b - u lB / C t lA lG - / C sA b - sD / W lS t - - / W lB - - lA / W - - u lA",
    "B188 2l:4x0 C lB sD G sB / C lB - I u / C lA u - lA / W - b - lA / C - - - - / C lR - - lA",
    "B189 2:16x4+1:32x1 C - lA b sA / C G T sA H / C lA sP u lS / W lB sA T sB",
    "B190 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA T lA - / C sA lG T lA",
    "B191 2b:200 W sP G T - / W sD lA - lA / W lB T b - / W b - - lD / C - u sB - / C - sA lB u",
    "B192 - C lA lA lA lB / W - sA sB - / W lB lA lA sB",
    "B193 - W - sA lA - / C sA u u - / W lS - u - / W b lA - lB / C - lA - - / W lA - - sA / C lA lG lB - / C - lA - lS",
    "B194 2l:2x1 C lA G lA - / W lA lA lA lA / C u - lA sB",
    "B195 0:32x1 W - lA u lA / W G lA - - / W - - lC sA / W - lA sB lB / C u u - - / W - T u b / C sA lG lG sS",
    "B196 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA lA lG / C u sA - lA / C T - - -",
    "B197 - W b - sA - / W - - I sA / W lB - - - / C lA - - sA",
    "B198 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA / W - - b sP / W lA u lP lA",
    "B199 4:16x2+6:63 W sA lA T - / W G H - - / W - sB b lA / C u sA sB lB / W lB - sB u / W lA lA T sP / W - - lB u",
    "B200 2l:3x1 C I G lB sA / W sA lB lB - / W - - lA b / W sA t sA lB / W sA sB - lA / W T lA sA lA / W u lA sA lA / W - lB - lR",
    "B201 2:8x3 C - lC lR sB / W G lB - sB / C b lD sB - / C lG - - - / C sA lB - lA",
    "B202 0:32x1 C - G lS sA / C sB - lA lA / C - - - -",
    "B203 1:32x1+0:32x1 C - lB - G / C - lA lS H / W lA sA lS lS / W sG - - - / W sB b - lB",
    "B204 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA / W sB b - u / W sB lA - lA",
    "B205 2b:100 C lA T u u / C G b u u / C lA b t sA / C - sA sD lA / W u sA u lA / W - b - u",
    "B206 2c:2,0,32 C lA T - lA / C G - T lG / W - lA sA sA",
    "B207 2:4x2 W b - lA sA / W G sA lS sA / W lA - sA sA / C sB - lB - / W sS - lA sP / W T t lS sA / W lG - lB - / C u lS - lB",
    "B208 2:16x2+0:32x1 W b sB G lB / W lB lA H lB / C - lG lA lG / C u - lA -",
    "B209 0:32x1+1:32x1 W - G lA H / C - lC lR b / W sA t - lC / W - u sA -",
    "B210 1:32x1+0:32x1 C sS G H sB / C lD T lG b / W u lB u - / W - - sA - / C - sB lA lB",
    "B211 0:32x1+1:32x1 W lA - G u / W H lB lA lA / W T lA sA u / W sA b u - / C - lB - lG / W lB lA - T / C I lA u lA / W - T u u",
    "B212 2b:40 C lC sA lS lA / C G lA lA - / W - lA lA lA / C lA - T - / W - - - - / W lA b - sB / W b lA lG -",
    "B213 2:16x3+0:32x1 W lA lA G H / W sA lA lA - / C lC lA lA lA / W lG - sA - / W sB lB - lA / W - t I sS",
    "B214 4:8x2 W lA G - - / W t lA lA - / W u - - sA / C sB - u - / W sA lB - - / C - - u lA",
    "B215 - C sB - - - / W sA lA lA - / W lA u b - / W b - - sA",
    "B216 4:4x1 C - lA - G / C b sG sA - / C lR sA b - / W sA sA - - / W u lA b sA / W - lB sA - / C sA - u sS",
    "B217 2l:3x12 W - G lA lB / W sA lB - lB / C u lC lA -",
    "B218 2c:3,0,64 W G - sB lA / C lC lA sA lD / W u sA lS lA / W lA lB - lS / W T sB - -",
    "B219 2:4x4 W lB G u b / C - b - - / W - lS lR - / W sS u - -",
    "B220 1:32x1 W sB - lA G / C - T lB lA / W lA lB - sA",
    "B221 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA / C - sA lA lG / C - sA lA T",
    "B222 4:4x2 C lB G lA sA / W b sA - lD / W T - sA sB / W - - t -",
    "B223 2l:5x12 W lA u G - / W sA lS sS t / W lA lB - b / C lC sB - u",
    "B224 2:16x3 W lB G lG lC / W - T lG sD / C - - - - / W - lA u - / W b lA lB u",
    "B225 - W - lA - - / W lA T lS u / C sA - - lB / C - - sA lA",
    "B226 1:32x1 C G lB lB lP / W lB lA lB sA / W - lS lA sA / W lA lD lA - / C - sA sA - / W u - - u",
    "B227 0:32x1+1:32x1 C G - - sP / W T lA H b / W - lA sA - / C - - lG lA / W T b - sA",
    "B228 - C lB T sA sB / C lA sD lA lA / C - sA sB T / W - lA - lA",
    "B229 2:16x2+0:32x1 W lA b T - / W G - lS sA / C H - lB sB / W lA lP sB sB",
    "B230 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB - / W - T T lA / C - sA lB lA",
    "B231 1:32x1 C G - - lA / C u lA lA lG / W lB - sA sA",
    "B232 4:4x3 W - lB - G / W - T - lB / W lB - - u",
    "B233 2:16x3 W b - T - / C G lA lA T / W lA u sB u / W lG lB - lS",
    "B234 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - lA / C - - u b / W sA sD - lR",
    "B235 6:100 C sB - G sP / W - lP u u / C lA b - u / W sB lB lA - / W lC sA u sB / W lA sA - - / W - lB lB -",
    "B236 2:16x6 C lB lA G lA / W lA u t lA / C lA lB - u / W lA b - - / W lA - b lA / C - - - - / C u lA T sS",
    "B237 2l:1x0 C - b - G / W - - sA lS / C b sA sP lA",
    "B238 2:8x6 W lA sS lA lB / W G sB T I / W T - lA lR",
    "B239 - W sA lP lA b / C lB sP lB sA / W u - lA lD / W lB b lB b / W - - lA - / W lA lB - - / W - lA u lB",
    "B240 - W lB - lA u / C lA lB lA lA / C - - sA lB / C lA - lB lP",
    "B241 2:16x3+0:32x1 W - lA G H / C - - - sA / C lB lD u lD / C sB sA sA b / W sA T - - / C u sA lA - / W - b lA - / C - sA lA lA",
    "B242 1:32x1+0:32x1 C - G sA - / C lR - b H / W lG u sB lA / W lA sG lS sB",
    "B243 2:16x3+4:16x2 W lR - u G / C lG b - - / W sB H lA lA / C lR T sA - / W u - lB - / W b lS - sA",
    "B244 2l:6x1 C lA G - sD / W lA - sA sA / C - - lA b / W lA - - - / C lA - - - / W lA u - -",
    "B245 2:16x3+0:32x1 C lA G u - / W lA - lA H / C lA lS lB t / W T - - -",
    "B246 - C - lG lA sA / W lG b - - / C sD - b - / C u - lA lA",
    "B247 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA lA b lB / C T lA lA -",
    "B248 1:32x1+0:32x1 W sA lG u sG / W G u sA T / W u u H lB",
    "B249 2:16x3 W - - - G / W b lA u - / W - lB lB - / C - u lA lA / C u u lP sA / W b lA lA T / C - lB b u / W - - - lA",
    "B250 4:8x2 W b G - lA / C - u - - / W - u T sA / C lA t u T / C - lA sB lR / C - sP - lA / W - b - -",
};
static int num(const char*& s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }
/* the DMA of a block: - | 6:<words> | 2:<size>x<blocks> | 2b:<words> a burst | 2c:<d>,<w>,<words> chopped, windows 2^d words and 2^w cycles | 4:<size>x<blocks> | 0:32x1 a luma table; two with + */
static const char* channels(const char* s) {
    ch1 = ch2 = -1; go[0] = go[1] = 0; int k = 0; int two1 = 0; for (const char* p = s; *p && *p != ' '; p++) if (p[0] == '1' && p[1] == ':' && (p == s || p[-1] == '+')) two1 = 1;
    while (*s && *s != ' ') {
        if (*s == '-' || *s == '+') { s++; continue; }
        const int c = *s++ - '0'; const char m = *s == ':' ? 0 : *s++; s++; uint32_t a = num(s), b = 0, d = 0; if (*s == 'x' || *s == ',') { s++; b = num(s); } if (*s == ',') { s++; d = num(s); }
        madr[k] = (c == 6 ? (uint32_t)(dlist + a - 1) : c == 1 ? (uint32_t)mout : c == 0 ? (uint32_t)(two1 ? mpad : mquant) : m == 'l' ? (uint32_t)dnode : (uint32_t)dsrc) & 0x1FFFFFu;
        if (m == 'l') for (uint32_t i = 0; i < a; i++) { dnode[i * (b + 1)] = (b << 24) | (i + 1 < a ? (uint32_t)(dnode + (i + 1) * (b + 1)) & 0xFFFFFFu : 0xFFFFFFu); for (uint32_t j = 1; j <= b; j++) dnode[i * (b + 1) + j] = 0; }
        if (c == 6) { bcr[k] = a; go[k] = 0x11000002u; } else if (m == 'b') { bcr[k] = a; go[k] = 0x11000001u; } else if (m == 'c') { bcr[k] = d; go[k] = 0x11000101u | (a << 16) | (b << 20); } else if (m == 'l') { bcr[k] = 0; go[k] = 0x01000401u; } else { bcr[k] = (b << 16) | a; go[k] = c == 1 ? 0x01000200u : 0x01000201u; }
        if (k) ch2 = c; else ch1 = c;
        k++;
    }
    return s;
}
static uint32_t block(const char* s, int c) {   /* the words of one shape, the frame round it; returns the checksum */
    static const int VR[4] = { A1, A2, A3, T6 };
    int ld = 0, st = 0, tn = 0, last = T0; uint32_t w[4]; int k = 0, co = -1;
    begin(); line(1); line(1); line(1); for (int i = 0; i < 7; i++) line(0); line(0, TM(T7), 0, MV(V0, T7));
    while (*s && *s != ' ') s++;
    s++; s = channels(s);
    for (;;) {
        while (*s == ' ') s++;
        const char a = *s, b = a ? s[1] : 0;
        if (!a || a == '/') { while (k < 4) w[k++] = 0; line(co, w[0], w[1], w[2], w[3]); k = 0; co = -1; if (!a) break; s++; continue; }
        if (co < 0) { co = a == 'C'; s++; continue; }
        uint32_t x = 0;
        if (a == 'l') { last = T0 + ld % 6; x = b == 'S' ? I(LW, S1, last, 0x20) : b == 'G' ? I(LW, S2, last, 0x814) : b == 'P' ? I(LHU, S2, last, 0xDAE) : b == 'C' ? I(0x24, S2, last, 0x800) : b == 'R' ? I(LW, S4, last, 0x100 + 4 * ld) : b == 'D' ? I(LW, S2, last, 0x090) : I(LW, b == 'A' ? S0 : S3, last, 0x80 + 4 * ld); ld++; }
        else if (a == 'I') { last = T0 + ld++ % 6; x = I(LHU, S2, last, 0x070); }
        else if (a == 'T') { if (tn < 4) last = VR[tn]; else last = T0 + ld++ % 6; tn++; x = TM(last); }
        else if (a == 's') { x = b == 'S' ? I(SW, S1, 0, 0x20) : b == 'G' ? I(SW, S2, 0, 0x810) : b == 'P' ? I(SH, S2, 0, 0xD70) : b == 'D' ? I(SW, S2, 0, 0x090) : I(SW, b == 'A' ? S0 : S3, 0, 0x40 + 4 * st++); }
        else if (a == 'u') x = R(last, last, 1, 0x25);
        else if (a == 't') x = I(SH, S2, 0, 0x108);
        else if (a == 'b') x = I(0x04, 0, 0, 1);
        else if (a == 'G') x = I(SW, S2, S5, 0x088 + 16 * ch1);
        else if (a == 'H') x = I(SW, S2, S6, 0x088 + 16 * ch2);
        w[k++] = x; s += b && b != ' ' ? 2 : 1;
    }
    finish(c);
    uint32_t h = 0x811C9DC5u; for (int i = 0; i < n; i++) h = (h ^ code[i]) * 0x01000193u; for (int i = 0; i < n >> 2; i++) h = (h ^ cold[i]) * 0x01000193u;
    return h;
}

/* eight cold lines of no-ops, no DMA: which first closes come at which low byte of Timer 2 says where the refresh stands against it */
static void calibrate(const char* when) {
    cal = 1; block("CAL0 - C - - - - / C - - - - / C - - - - / C - - - - / C - - - - / C - - - - / C - - - - / C - - - -", 0); printf("CAL %s", when); run(); cal = 0;
}

int main() {
    printf("\nbus/bus-judgeb\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a <= 0xC00 && b >= 0x600 && b < 0xF40) break; }
    if (off >= 0x1000) { printf("NO PLACE FOR THE BLOCK\n"); return 1; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. The most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    for (int i = 0; i < 256; i++) dsrc[i] = 0;
    for (int i = 0; i < 32; i++) { mpad[i] = 0xFE00FE00u; mquant[i] = 0x10101010u; }
    for (int b = 0; b < 4; b++) for (int h = 0; h < 16; h++) ((uint16_t*)min_)[b * 16 + h] = h == 0 ? 0x0400 | (b * 37 + 11) : h == 15 ? 0xFE00 : (uint16_t)(((h & 1) << 10) | ((h * 3 + b) & 0x1F));
    for (int i = 0; i < 64; i++) ((int16_t*)mscale)[i] = (int16_t)(i == 0 ? 0x5A82 : (i % 9 == 0 ? 0x4000 : 0));
    const uint32_t dpcr = r32(0x1F8010F0u); const uint16_t cnt = *(volatile uint16_t*)0x1F801DAAu, m0 = *(volatile uint16_t*)0x1F801104u;
    w32(0x1F8010F0u, dpcr | 0x08888888u); w32(0x1F801814u, 0x04000002u);
    w32(0x1F801824u, 0x80000000u); wait(60); w32(0x1F801824u, 0x60000000u); w32(0x1F801820u, 0x40000001u); for (int i = 0; i < 32; i++) { wait(20); w32(0x1F801820u, mquant[i]); } w32(0x1F801820u, 0x60000000u); for (int i = 0; i < 32; i++) { wait(20); w32(0x1F801820u, mscale[i]); } wait(400);
    w16(0x1F801DACu, 4); w16(0x1F801DAAu, (cnt & ~0x30) | 0x20); w16(0x1F801104u, 0);
    int nth = 0; const int half = (int)(sizeof(X) / sizeof(X[0]));   /* rows in the middle */
    for (const char* const s : X) for (int c = 0; c < 2; c++) {
        if (nth == 0 || nth == half) calibrate(nth ? "middle" : "before"); nth++;
        const uint32_t h = block(s, c); stuck = 0; run();
        int t = 0; for (const char* p = s; *p; p++) t += *p == 'T';
        printf("Y %.4s c%d h%08x least %d %d %d", s, c, (unsigned)h, best[9], best[10], ch1 >= 0 ? best[11] : -1); const int nt = t < 4 ? t : 4; static uint8_t done[RUNS]; for (int r = 0; r < RUNS; r++) done[r] = 0;
        for (int r = 0; r < RUNS; r++) { if (done[r]) continue; printf(" | %d %d ", got[r][2], got[r][1]); if (ch1 >= 0) printf("%d", got[r][8]); else printf("-"); for (int i = 0; i < nt; i++) printf(" %d", got[r][3 + i]); printf(" @");
            for (int q = r; q < RUNS; q++) { if (done[q]) continue; int same = got[q][2] == got[r][2] && got[q][1] == got[r][1] && (ch1 < 0 || got[q][8] == got[r][8]); for (int i = 0; i < nt; i++) same = same && got[q][3 + i] == got[r][3 + i]; if (same) { done[q] = 1; printf("%02x", low[q]); } } }
        printf(stuck ? " STUCK\n" : "\n");
    }
    calibrate("behind");
    ch1 = ch2 = -1; w32(0x1F801814u, 0x04000000u); w16(0x1F801DAAu, cnt); w16(0x1F801104u, m0); w32(0x1F801824u, 0x80000000u); w32(0x1F8010F0u, dpcr); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nbus/bus-judgeb: Done.\n");
    for (;;) VSync(0);
}
