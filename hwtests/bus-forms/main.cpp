/*
 * bus/bus-forms - 290 hand-written blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. Every form of DMA alone in the judge's frame: its end with nothing beside it, Timer 2 reads that it holds, one RAM load behind its start; and two channels started 0 to 7 words apart.
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> [STUCK: a channel never ended and was stopped; the row does not count]
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-forms --quiet=6000`.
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
static uint16_t best[16]; static int stuck;
__attribute__((noinline, aligned(16))) static void ceRun(const uint32_t* list, int count) {
    static uint16_t got[RUNS][9]; int top = 0, tn = 0;
    for (int r = 0; r < RUNS + 1; r++) {
        prep();
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        for (volatile int z = 0; z < (r & 31); z++) {}
        ce_call(code, go[0], go[1]);
        if (ch1 >= 0) { const uint32_t a = 0x1F801088u + 16 * ch1, b = ch2 >= 0 ? 0x1F801088u + 16 * ch2 : a; if ((r32(a) | r32(b)) & 0x01000000u) { w32(a, 0); w32(b, 0); stuck = 1; } }
        if (!r) continue;
        for (int i = 1; i < 8; i++) got[r - 1][i] = (uint16_t)(ce_out[i] - ce_out[0]); got[r - 1][8] = ch1 >= 0 ? (uint16_t)(ce_out[7] - ce_out[0]) : 0;
    }
    for (int r = 0; r < RUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < RUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][1] < got[top][1])) { tn = k; top = r; }
    }
    for (int i = 1; i < 9; i++) best[i] = got[top][i];
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < RUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
}
static void run() {
    static uint32_t list[128]; int c = 0;
    for (int i = 0; i < n >> 2; i++) { alias[4 * i] = R(31, 0, 0, 0x08); alias[4 * i + 1] = alias[4 * i + 2] = alias[4 * i + 3] = 0; if (cold[i]) list[c++] = (uint32_t)(alias + 4 * i); }
    ce_flush();
    ceRun(list, c);
}
static const char* const X[] = {
    "B001 6:8 W G - - -",
    "B002 6:8 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B003 6:8 W G T - - / W - T - - / W - T - - / W - T - -",
    "B004 6:8 W G lA - - / W - - T -",
    "B005 6:8 W G - - - / W lA u - T",
    "B006 6:16 W G - - -",
    "B007 6:16 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B008 6:16 W G T - - / W - T - - / W - T - - / W - T - -",
    "B009 6:16 W G lA - - / W - - T -",
    "B010 6:16 W G - - - / W lA u - T",
    "B011 6:32 W G - - -",
    "B012 6:32 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B013 6:32 W G T - - / W - T - - / W - T - - / W - T - -",
    "B014 6:32 W G lA - - / W - - T -",
    "B015 6:32 W G - - - / W lA u - T",
    "B016 6:63 W G - - -",
    "B017 6:63 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B018 6:63 W G T - - / W - T - - / W - T - - / W - T - -",
    "B019 6:63 W G lA - - / W - - T -",
    "B020 6:63 W G - - - / W lA u - T",
    "B021 6:100 W G - - -",
    "B022 6:100 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B023 6:100 W G T - - / W - T - - / W - T - - / W - T - -",
    "B024 6:100 W G lA - - / W - - T -",
    "B025 6:100 W G - - - / W lA u - T",
    "B026 6:200 W G - - -",
    "B027 6:200 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B028 6:200 W G T - - / W - T - - / W - T - - / W - T - -",
    "B029 6:200 W G lA - - / W - - T -",
    "B030 6:200 W G - - - / W lA u - T",
    "B031 2:4x1 W G - - -",
    "B032 2:4x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B033 2:4x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B034 2:4x1 W G lA - - / W - - T -",
    "B035 2:4x1 W G - - - / W lA u - T",
    "B036 2:8x1 W G - - -",
    "B037 2:8x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B038 2:8x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B039 2:8x1 W G lA - - / W - - T -",
    "B040 2:8x1 W G - - - / W lA u - T",
    "B041 2:16x1 W G - - -",
    "B042 2:16x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B043 2:16x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B044 2:16x1 W G lA - - / W - - T -",
    "B045 2:16x1 W G - - - / W lA u - T",
    "B046 2:4x6 W G - - -",
    "B047 2:4x6 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B048 2:4x6 W G T - - / W - T - - / W - T - - / W - T - -",
    "B049 2:4x6 W G lA - - / W - - T -",
    "B050 2:4x6 W G - - - / W lA u - T",
    "B051 2:8x3 W G - - -",
    "B052 2:8x3 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B053 2:8x3 W G T - - / W - T - - / W - T - - / W - T - -",
    "B054 2:8x3 W G lA - - / W - - T -",
    "B055 2:8x3 W G - - - / W lA u - T",
    "B056 2:16x2 W G - - -",
    "B057 2:16x2 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B058 2:16x2 W G T - - / W - T - - / W - T - - / W - T - -",
    "B059 2:16x2 W G lA - - / W - - T -",
    "B060 2:16x2 W G - - - / W lA u - T",
    "B061 2:16x4 W G - - -",
    "B062 2:16x4 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B063 2:16x4 W G T - - / W - T - - / W - T - - / W - T - -",
    "B064 2:16x4 W G lA - - / W - - T -",
    "B065 2:16x4 W G - - - / W lA u - T",
    "B066 2:16x6 W G - - -",
    "B067 2:16x6 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B068 2:16x6 W G T - - / W - T - - / W - T - - / W - T - -",
    "B069 2:16x6 W G lA - - / W - - T -",
    "B070 2:16x6 W G - - - / W lA u - T",
    "B071 2b:16 W G - - -",
    "B072 2b:16 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B073 2b:16 W G T - - / W - T - - / W - T - - / W - T - -",
    "B074 2b:16 W G lA - - / W - - T -",
    "B075 2b:16 W G - - - / W lA u - T",
    "B076 2b:40 W G - - -",
    "B077 2b:40 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B078 2b:40 W G T - - / W - T - - / W - T - - / W - T - -",
    "B079 2b:40 W G lA - - / W - - T -",
    "B080 2b:40 W G - - - / W lA u - T",
    "B081 2b:100 W G - - -",
    "B082 2b:100 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B083 2b:100 W G T - - / W - T - - / W - T - - / W - T - -",
    "B084 2b:100 W G lA - - / W - - T -",
    "B085 2b:100 W G - - - / W lA u - T",
    "B086 2b:200 W G - - -",
    "B087 2b:200 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B088 2b:200 W G T - - / W - T - - / W - T - - / W - T - -",
    "B089 2b:200 W G lA - - / W - - T -",
    "B090 2b:200 W G - - - / W lA u - T",
    "B091 2l:1x0 W G - - -",
    "B092 2l:1x0 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B093 2l:1x0 W G T - - / W - T - - / W - T - - / W - T - -",
    "B094 2l:1x0 W G lA - - / W - - T -",
    "B095 2l:1x0 W G - - - / W lA u - T",
    "B096 2l:1x1 W G - - -",
    "B097 2l:1x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B098 2l:1x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B099 2l:1x1 W G lA - - / W - - T -",
    "B100 2l:1x1 W G - - - / W lA u - T",
    "B101 2l:1x4 W G - - -",
    "B102 2l:1x4 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B103 2l:1x4 W G T - - / W - T - - / W - T - - / W - T - -",
    "B104 2l:1x4 W G lA - - / W - - T -",
    "B105 2l:1x4 W G - - - / W lA u - T",
    "B106 2l:1x12 W G - - -",
    "B107 2l:1x12 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B108 2l:1x12 W G T - - / W - T - - / W - T - - / W - T - -",
    "B109 2l:1x12 W G lA - - / W - - T -",
    "B110 2l:1x12 W G - - - / W lA u - T",
    "B111 2l:3x0 W G - - -",
    "B112 2l:3x0 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B113 2l:3x0 W G T - - / W - T - - / W - T - - / W - T - -",
    "B114 2l:3x0 W G lA - - / W - - T -",
    "B115 2l:3x0 W G - - - / W lA u - T",
    "B116 2l:3x4 W G - - -",
    "B117 2l:3x4 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B118 2l:3x4 W G T - - / W - T - - / W - T - - / W - T - -",
    "B119 2l:3x4 W G lA - - / W - - T -",
    "B120 2l:3x4 W G - - - / W lA u - T",
    "B121 2l:8x0 W G - - -",
    "B122 2l:8x0 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B123 2l:8x0 W G T - - / W - T - - / W - T - - / W - T - -",
    "B124 2l:8x0 W G lA - - / W - - T -",
    "B125 2l:8x0 W G - - - / W lA u - T",
    "B126 2l:8x4 W G - - -",
    "B127 2l:8x4 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B128 2l:8x4 W G T - - / W - T - - / W - T - - / W - T - -",
    "B129 2l:8x4 W G lA - - / W - - T -",
    "B130 2l:8x4 W G - - - / W lA u - T",
    "B131 2l:8x12 W G - - -",
    "B132 2l:8x12 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B133 2l:8x12 W G T - - / W - T - - / W - T - - / W - T - -",
    "B134 2l:8x12 W G lA - - / W - - T -",
    "B135 2l:8x12 W G - - - / W lA u - T",
    "B136 2c:0,0,16 W G - - -",
    "B137 2c:0,0,16 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B138 2c:0,0,16 W G T - - / W - T - - / W - T - - / W - T - -",
    "B139 2c:0,0,16 W G lA - - / W - - T -",
    "B140 2c:0,0,16 W G - - - / W lA u - T",
    "B141 2c:0,3,16 W G - - -",
    "B142 2c:0,3,16 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B143 2c:0,3,16 W G T - - / W - T - - / W - T - - / W - T - -",
    "B144 2c:0,3,16 W G lA - - / W - - T -",
    "B145 2c:0,3,16 W G - - - / W lA u - T",
    "B146 2c:1,0,16 W G - - -",
    "B147 2c:1,0,16 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B148 2c:1,0,16 W G T - - / W - T - - / W - T - - / W - T - -",
    "B149 2c:1,0,16 W G lA - - / W - - T -",
    "B150 2c:1,0,16 W G - - - / W lA u - T",
    "B151 2c:1,6,16 W G - - -",
    "B152 2c:1,6,16 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B153 2c:1,6,16 W G T - - / W - T - - / W - T - - / W - T - -",
    "B154 2c:1,6,16 W G lA - - / W - - T -",
    "B155 2c:1,6,16 W G - - - / W lA u - T",
    "B156 2c:2,2,32 W G - - -",
    "B157 2c:2,2,32 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B158 2c:2,2,32 W G T - - / W - T - - / W - T - - / W - T - -",
    "B159 2c:2,2,32 W G lA - - / W - - T -",
    "B160 2c:2,2,32 W G - - - / W lA u - T",
    "B161 2c:3,5,64 W G - - -",
    "B162 2c:3,5,64 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B163 2c:3,5,64 W G T - - / W - T - - / W - T - - / W - T - -",
    "B164 2c:3,5,64 W G lA - - / W - - T -",
    "B165 2c:3,5,64 W G - - - / W lA u - T",
    "B166 2c:4,0,64 W G - - -",
    "B167 2c:4,0,64 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B168 2c:4,0,64 W G T - - / W - T - - / W - T - - / W - T - -",
    "B169 2c:4,0,64 W G lA - - / W - - T -",
    "B170 2c:4,0,64 W G - - - / W lA u - T",
    "B171 2c:4,4,64 W G - - -",
    "B172 2c:4,4,64 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B173 2c:4,4,64 W G T - - / W - T - - / W - T - - / W - T - -",
    "B174 2c:4,4,64 W G lA - - / W - - T -",
    "B175 2c:4,4,64 W G - - - / W lA u - T",
    "B176 4:4x1 W G - - -",
    "B177 4:4x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B178 4:4x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B179 4:4x1 W G lA - - / W - - T -",
    "B180 4:4x1 W G - - - / W lA u - T",
    "B181 4:8x1 W G - - -",
    "B182 4:8x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B183 4:8x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B184 4:8x1 W G lA - - / W - - T -",
    "B185 4:8x1 W G - - - / W lA u - T",
    "B186 4:16x1 W G - - -",
    "B187 4:16x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B188 4:16x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B189 4:16x1 W G lA - - / W - - T -",
    "B190 4:16x1 W G - - - / W lA u - T",
    "B191 4:4x3 W G - - -",
    "B192 4:4x3 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B193 4:4x3 W G T - - / W - T - - / W - T - - / W - T - -",
    "B194 4:4x3 W G lA - - / W - - T -",
    "B195 4:4x3 W G - - - / W lA u - T",
    "B196 4:16x3 W G - - -",
    "B197 4:16x3 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B198 4:16x3 W G T - - / W - T - - / W - T - - / W - T - -",
    "B199 4:16x3 W G lA - - / W - - T -",
    "B200 4:16x3 W G - - - / W lA u - T",
    "B201 0:32x1 W G - - -",
    "B202 0:32x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B203 0:32x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B204 0:32x1 W G lA - - / W - - T -",
    "B205 0:32x1 W G - - - / W lA u - T",
    "B206 1:32x1 W G - - -",
    "B207 1:32x1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B208 1:32x1 W G T - - / W - T - - / W - T - - / W - T - -",
    "B209 1:32x1 W G lA - - / W - - T -",
    "B210 1:32x1 W G - - - / W lA u - T",
    "B211 0:32x1+1:32x1 W G H - -",
    "B212 0:32x1+1:32x1 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B213 0:32x1+1:32x1 W G - H -",
    "B214 0:32x1+1:32x1 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B215 0:32x1+1:32x1 W G - - - / W H - - -",
    "B216 0:32x1+1:32x1 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B217 0:32x1+1:32x1 W G - - - / W - - - - / W H - - -",
    "B218 0:32x1+1:32x1 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B219 1:32x1+0:32x1 W G H - -",
    "B220 1:32x1+0:32x1 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B221 1:32x1+0:32x1 W G - H -",
    "B222 1:32x1+0:32x1 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B223 1:32x1+0:32x1 W G - - - / W H - - -",
    "B224 1:32x1+0:32x1 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B225 1:32x1+0:32x1 W G - - - / W - - - - / W H - - -",
    "B226 1:32x1+0:32x1 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B227 2:16x2+0:32x1 W G H - -",
    "B228 2:16x2+0:32x1 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B229 2:16x2+0:32x1 W G - H -",
    "B230 2:16x2+0:32x1 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B231 2:16x2+0:32x1 W G - - - / W H - - -",
    "B232 2:16x2+0:32x1 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B233 2:16x2+0:32x1 W G - - - / W - - - - / W H - - -",
    "B234 2:16x2+0:32x1 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B235 2:16x2+1:32x1 W G H - -",
    "B236 2:16x2+1:32x1 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B237 2:16x2+1:32x1 W G - H -",
    "B238 2:16x2+1:32x1 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B239 2:16x2+1:32x1 W G - - - / W H - - -",
    "B240 2:16x2+1:32x1 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B241 2:16x2+1:32x1 W G - - - / W - - - - / W H - - -",
    "B242 2:16x2+1:32x1 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B243 2:16x2+4:16x1 W G H - -",
    "B244 2:16x2+4:16x1 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B245 2:16x2+4:16x1 W G - H -",
    "B246 2:16x2+4:16x1 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B247 2:16x2+4:16x1 W G - - - / W H - - -",
    "B248 2:16x2+4:16x1 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B249 2:16x2+4:16x1 W G - - - / W - - - - / W H - - -",
    "B250 2:16x2+4:16x1 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B251 2:16x4+4:16x2 W G H - -",
    "B252 2:16x4+4:16x2 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B253 2:16x4+4:16x2 W G - H -",
    "B254 2:16x4+4:16x2 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B255 2:16x4+4:16x2 W G - - - / W H - - -",
    "B256 2:16x4+4:16x2 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B257 2:16x4+4:16x2 W G - - - / W - - - - / W H - - -",
    "B258 2:16x4+4:16x2 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B259 4:16x2+6:16 W G H - -",
    "B260 4:16x2+6:16 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B261 4:16x2+6:16 W G - H -",
    "B262 4:16x2+6:16 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B263 4:16x2+6:16 W G - - - / W H - - -",
    "B264 4:16x2+6:16 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B265 4:16x2+6:16 W G - - - / W - - - - / W H - - -",
    "B266 4:16x2+6:16 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B267 4:16x2+6:63 W G H - -",
    "B268 4:16x2+6:63 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B269 4:16x2+6:63 W G - H -",
    "B270 4:16x2+6:63 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B271 4:16x2+6:63 W G - - - / W H - - -",
    "B272 4:16x2+6:63 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B273 4:16x2+6:63 W G - - - / W - - - - / W H - - -",
    "B274 4:16x2+6:63 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B275 2l:3x4+6:16 W G H - -",
    "B276 2l:3x4+6:16 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B277 2l:3x4+6:16 W G - H -",
    "B278 2l:3x4+6:16 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B279 2l:3x4+6:16 W G - - - / W H - - -",
    "B280 2l:3x4+6:16 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B281 2l:3x4+6:16 W G - - - / W - - - - / W H - - -",
    "B282 2l:3x4+6:16 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B283 2l:5x4+6:63 W G H - -",
    "B284 2l:5x4+6:63 W G H - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B285 2l:5x4+6:63 W G - H -",
    "B286 2l:5x4+6:63 W G - H - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B287 2l:5x4+6:63 W G - - - / W H - - -",
    "B288 2l:5x4+6:63 W G - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
    "B289 2l:5x4+6:63 W G - - - / W - - - - / W H - - -",
    "B290 2l:5x4+6:63 W G - - - / W - - - - / W H - - - / W T - - - / W T - - - / W T - - - / W T - - -",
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

int main() {
    printf("\nbus/bus-forms\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xE00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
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
    for (const char* const s : X) for (int c = 0; c < 2; c++) {
        const uint32_t h = block(s, c); stuck = 0; run();
        int t = 0; for (const char* p = s; *p; p++) t += *p == 'T';
        if (ch1 >= 0) printf("X %.4s c%d h%08x %d %d %d least %d %d %d |", s, c, (unsigned)h, best[2], best[1], best[8], best[9], best[10], best[11]);
        else printf("X %.4s c%d h%08x %d %d - least %d %d - |", s, c, (unsigned)h, best[2], best[1], best[9], best[10]); for (int i = 0; i < t && i < 4; i++) printf(" %d", best[3 + i]); printf(stuck ? " STUCK\n" : "\n");
    }
    ch1 = ch2 = -1; w32(0x1F801814u, 0x04000000u); w16(0x1F801DAAu, cnt); w16(0x1F801104u, m0); w32(0x1F801824u, 0x80000000u); w32(0x1F8010F0u, dpcr); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nbus/bus-forms: Done.\n");
    for (;;) VSync(0);
}
