/*
 * bus/bus-cuttwo - dense code beside two channels, the GPU or a list with the MDEC or an OTC, cut off behind every word (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. The first ladders (bus-cutlist, bus-cutmdec) gave four rules in a day: a block cut behind each word shows the word at which console and rules part (experiments/bus-model/v6).
 * WHAT. bus/bus-cuttwo' harness and output, other blocks: 341 cuts of 29 blocks of judge day's and bus-true's that the rules still get wrong (experiments/clockmap/dmaerr/mkcut2.js). The words are as in hwtests/bus-blocks/main.cpp.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-cuttwo --quiet=6000`.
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
static uint32_t min_[32] __attribute__((aligned(128))), mpad[32] __attribute__((aligned(128))), mquant[32] __attribute__((aligned(128))), mscale[32] __attribute__((aligned(128))), mout[64] __attribute__((aligned(256)));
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
        for (volatile int z = 0; z < (r & 31); z++) {}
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
    lowb = low[top];
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < RUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
}
/* the calibration's own loop: every byte of Timer 2 once. A run whose steering meets the refresh lands some cycles late, so a byte still missing is tried again from 1 to 12 cycles before it */
static uint32_t nextByte(int r, const uint8_t* have) { static int m, back; if (r <= 256) { m = 0; back = 1; return r; } while (m < 256 && (have[m] || back > 12)) { m++; back = 1; } return m == 256 ? 0x1000u : (uint32_t)(m - back++) & 255u; }
__attribute__((noinline, aligned(16))) static void calRun(const uint32_t* list, int count) {
    static uint16_t first[256]; static uint8_t have[256]; for (int b = 0; b < 256; b++) have[b] = 0;
    for (int r = 0; ; r++) {
        const uint32_t t = nextByte(r, have); if (t == 0x1000u) break;
        prep(); if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }
        steer(t); ce_call(code, go[0], go[1]); if (!r) continue;
        const int b = (uint8_t)ce_out[0]; if (!have[b]) { have[b] = 1; first[b] = (uint16_t)(ce_out[2] - ce_out[0]); }
    }
    for (int b = 0; b < 256; b++) if (have[b]) printf(" %d:%d", b, first[b]);
    printf("\n");
}
static void run() {
    static uint32_t list[128]; int c = 0;
    for (int i = 0; i < n >> 2; i++) { alias[4 * i] = R(31, 0, 0, 0x08); alias[4 * i + 1] = alias[4 * i + 2] = alias[4 * i + 3] = 0; if (cold[i]) list[c++] = (uint32_t)(alias + 4 * i); }
    ce_flush();
    if (cal) calRun(list, c); else ceRun(list, c);
}
static const char* const X[] = {
    "B001 2l:4x4+6:63 C T T - - / W G sA H -",
    "B002 2l:4x4+6:63 C T T - - / W G sA H b",
    "B003 2l:4x4+6:63 C T T - - / W G sA H b / W - u - -",
    "B004 2l:4x4+6:63 C T T - - / W G sA H b / W - u u -",
    "B005 2l:4x4+6:63 C T T - - / W G sA H b / W - u u u",
    "B006 2:16x2+1:32x1 W sA T - G / W - H - -",
    "B007 2:16x2+1:32x1 W sA T - G / W - H lA -",
    "B008 2:16x2+1:32x1 W sA T - G / W - H lA lA",
    "B009 2:16x2+1:32x1 W sA T - G / W - H lA lA / W T - - -",
    "B010 2:16x2+1:32x1 W sA T - G / W - H lA lA / W T u - -",
    "B011 2:16x2+1:32x1 W sA T - G / W - H lA lA / W T u lA -",
    "B012 2:16x3+1:32x1 W - lA lB G / C u - H -",
    "B013 2:16x3+1:32x1 W - lA lB G / C u - H lA",
    "B014 2:16x3+1:32x1 W - lA lB G / C u - H lA / W b - - -",
    "B015 2:16x3+1:32x1 W - lA lB G / C u - H lA / W b lA - -",
    "B016 2:16x3+1:32x1 W - lA lB G / C u - H lA / W b lA - lA",
    "B017 2:16x3+1:32x1 W sA G sA - / W lB H - -",
    "B018 2:16x3+1:32x1 W sA G sA - / W lB H u -",
    "B019 2:16x3+1:32x1 W sA G sA - / W lB H u - / W b - - -",
    "B020 2:16x3+1:32x1 W sA G sA - / W lB H u - / W b lA - -",
    "B021 2:16x3+1:32x1 W sA G sA - / W lB H u - / W b lA u -",
    "B022 2:16x3+1:32x1 W sA G sA - / W lB H u - / W b lA u lR",
    "B023 2l:2x4+6:16 C - - - b / W G lA sA H",
    "B024 2l:2x4+6:16 C - - - b / W G lA sA H / C lG - - -",
    "B025 2l:2x4+6:16 C - - - b / W G lA sA H / C lG lB - -",
    "B026 2l:2x4+6:16 C - - - b / W G lA sA H / C lG lB T -",
    "B027 2l:2x4+6:16 C - - - b / W G lA sA H / C lG lB T - / W lS - - -",
    "B028 2:16x3+1:32x1 C lA - lA lB / W G sB - u / W T - H -",
    "B029 2:16x3+1:32x1 C lA - lA lB / W G sB - u / W T - H - / W lA - - -",
    "B030 2:16x3+1:32x1 C lA - lA lB / W G sB - u / W T - H - / W lA u - -",
    "B031 2:16x3+1:32x1 C lA - lA lB / W G sB - u / W T - H - / W lA u u -",
    "B032 2:16x4+0:32x1 C sA G - lA / W - u b H",
    "B033 2:16x4+0:32x1 C sA G - lA / W - u b H / C lA - - -",
    "B034 2:16x4+0:32x1 C sA G - lA / W - u b H / C lA lG - -",
    "B035 2:16x4+0:32x1 C sA G - lA / W - u b H / C lA lG b -",
    "B036 2:16x4+0:32x1 C sA G - lA / W - u b H / C lA lG b lA",
    "B037 2:16x4+0:32x1 C sA G - lA / W - u b H / C lA lG b lA / C b - - -",
    "B038 2:16x4+0:32x1 C sA G - lA / W - u b H / C lA lG b lA / C b - lA -",
    "B039 2:16x4+0:32x1 C sA G - lA / W - u b H / C lA lG b lA / C b - lA t",
    "B040 2l:4x4+6:16 C lG - lP G / W H - - -",
    "B041 2l:4x4+6:16 C lG - lP G / W H lA - -",
    "B042 2l:4x4+6:16 C lG - lP G / W H lA - - / W lA - - -",
    "B043 2l:4x4+6:16 C lG - lP G / W H lA - - / W lA lA - -",
    "B044 2l:4x4+6:16 C lG - lP G / W H lA - - / W lA lA - lA",
    "B045 2l:4x4+6:16 C lG - lP G / W H lA - - / W lA lA - lA / C lC - - -",
    "B046 2l:4x4+6:16 C lG - lP G / W H lA - - / W lA lA - lA / C lC - lB -",
    "B047 2l:4x4+6:16 C lG - lP G / W H lA - - / W lA lA - lA / C lC - lB u",
    "B048 2:16x4+1:32x1 W sP G t sA / C H - - -",
    "B049 2:16x4+1:32x1 W sP G t sA / C H - lA -",
    "B050 2:16x4+1:32x1 W sP G t sA / C H - lA - / W - sA - -",
    "B051 2:16x4+1:32x1 W sP G t sA / C H - lA - / W - sA sB -",
    "B052 2:16x4+1:32x1 W sP G t sA / C H - lA - / W - sA sB - / W lA - - -",
    "B053 2:16x4+1:32x1 W sP G t sA / C H - lA - / W - sA sB - / W lA - lC -",
    "B054 2:16x4+1:32x1 C T G lA H",
    "B055 2:16x4+1:32x1 C T G lA H / C - - sA -",
    "B056 2:16x4+1:32x1 C T G lA H / C - - sA sA",
    "B057 2:16x4+1:32x1 C T G lA H / C - - sA sA / W b - - -",
    "B058 2:16x4+1:32x1 C T G lA H / C - - sA sA / W b u - -",
    "B059 2:16x4+1:32x1 C T G lA H / C - - sA sA / W b u t -",
    "B060 2:16x4+1:32x1 C T G lA H / C - - sA sA / W b u t - / W lA - - -",
    "B061 2:16x4+1:32x1 C T G lA H / C - - sA sA / W b u t - / W lA - t -",
    "B062 2:16x4+1:32x1 C T G lA H / C - - sA sA / W b u t - / W lA - t - / C lA - - -",
    "B063 2l:3x4+6:63 W G lB b H",
    "B064 2l:3x4+6:63 W G lB b H / W t - - -",
    "B065 2l:3x4+6:63 W G lB b H / W t lA - -",
    "B066 2l:3x4+6:63 W G lB b H / W t lA lB -",
    "B067 2l:3x4+6:63 W G lB b H / W t lA lB - / W sB - - -",
    "B068 2l:3x4+6:63 W G lB b H / W t lA lB - / W sB u - -",
    "B069 2l:3x4+6:63 W G lB b H / W t lA lB - / W sB u - - / C - lP - -",
    "B070 2l:3x4+6:63 W G lB b H / W t lA lB - / W sB u - - / C - lP lA -",
    "B071 2l:3x4+6:63 W G lB b H / W t lA lB - / W sB u - - / C - lP lA sA",
    "B072 2l:3x4+6:63 W G lB b H / W t lA lB - / W sB u - - / C - lP lA sA / C - - u -",
    "B073 2l:3x4+6:63 W G lB b H / W t lA lB - / W sB u - - / C - lP lA sA / C - - u lP",
    "B074 2:16x3+0:32x1 W lA lC G u / W u b - H",
    "B075 2:16x3+0:32x1 W lA lC G u / W u b - H / C - sA - -",
    "B076 2:16x3+0:32x1 W lA lC G u / W u b - H / C - sA - lP",
    "B077 2:16x3+0:32x1 W lA lC G u / W u b - H / C - sA - lP / W T - - -",
    "B078 2:16x3+0:32x1 W lA lC G u / W u b - H / C - sA - lP / W T lA - -",
    "B079 2:16x3+0:32x1 W lA lC G u / W u b - H / C - sA - lP / W T lA - - / W T - - -",
    "B080 2:16x3+0:32x1 W lA lC G u / W u b - H / C - sA - lP / W T lA - - / W T - lS -",
    "B081 2:16x3+0:32x1 W lA lC G u / W u b - H / C - sA - lP / W T lA - - / W T - lS lA",
    "B082 2l:3x4+6:16 W G lA lS H",
    "B083 2l:3x4+6:16 W G lA lS H / W sB - - -",
    "B084 2l:3x4+6:16 W G lA lS H / W sB - u -",
    "B085 2l:3x4+6:16 W G lA lS H / W sB - u lA",
    "B086 2l:3x4+6:16 W G lA lS H / W sB - u lA / C - - lD -",
    "B087 2l:3x4+6:16 W G lA lS H / W sB - u lA / C - - lD sS",
    "B088 2l:3x4+6:16 W G lA lS H / W sB - u lA / C - - lD sS / W sD - - -",
    "B089 2l:3x4+6:16 W G lA lS H / W sB - u lA / C - - lD sS / W sD - lB -",
    "B090 2l:3x4+6:16 W G lA lS H / W sB - u lA / C - - lD sS / W sD - lB - / C sB - - -",
    "B091 2l:3x4+6:16 W G lA lS H / W sB - u lA / C - - lD sS / W sD - lB - / C sB T - -",
    "B092 2:16x2+1:32x1 C sB - b G / W lB - lA H",
    "B093 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T - -",
    "B094 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB -",
    "B095 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB - / W - T - -",
    "B096 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB - / W - T T -",
    "B097 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB - / W - T T lA",
    "B098 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB - / W - T T lA / C - sA - -",
    "B099 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB - / W - T T lA / C - sA lB -",
    "B100 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB - / W - T T lA / C - sA lB lA",
    "B101 2:16x4+0:32x1 C b G sP - / C sB lB H -",
    "B102 2:16x4+0:32x1 C b G sP - / C sB lB H lA",
    "B103 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - - -",
    "B104 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b -",
    "B105 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t",
    "B106 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA - - -",
    "B107 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA T - -",
    "B108 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA T lA -",
    "B109 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA T lA - / C sA - - -",
    "B110 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA T lA - / C sA lG - -",
    "B111 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA T lA - / C sA lG T -",
    "B112 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA T lA - / C sA lG T lA",
    "B113 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H - -",
    "B114 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA -",
    "B115 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP",
    "B116 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP / C b - - -",
    "B117 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP / C b lB - -",
    "B118 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP / C b lB lS -",
    "B119 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP / C b lB lS lB",
    "B120 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP / C b lB lS lB / C lA - - -",
    "B121 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP / C b lB lS lB / C lA b - -",
    "B122 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP / C b lB lS lB / C lA b lS -",
    "B123 2:16x3+1:32x1 C lA G H -",
    "B124 2:16x3+1:32x1 C lA G H - / C I - - -",
    "B125 2:16x3+1:32x1 C lA G H - / C I sB - -",
    "B126 2:16x3+1:32x1 C lA G H - / C I sB - lA",
    "B127 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - -",
    "B128 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u",
    "B129 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB - - -",
    "B130 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - -",
    "B131 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA",
    "B132 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA / W - - b -",
    "B133 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA / W - - b sP",
    "B134 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA / W - - b sP / W lA - - -",
    "B135 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA / W - - b sP / W lA u - -",
    "B136 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA / W - - b sP / W lA u lP -",
    "B137 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA / W - - b sP / W lA u lP lA",
    "B138 2l:5x4+6:16 W lP sB G I / C lA sA H -",
    "B139 2l:5x4+6:16 W lP sB G I / C lA sA H T",
    "B140 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP -",
    "B141 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG",
    "B142 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T - - -",
    "B143 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR - -",
    "B144 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b -",
    "B145 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b - / W b - - -",
    "B146 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b - / W b sA - -",
    "B147 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b - / W b sA - sA",
    "B148 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b - / W b sA - sA / W u - - -",
    "B149 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b - / W b sA - sA / W u lA - -",
    "B150 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b - / W b sA - sA / W u lA sB -",
    "B151 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b - / W b sA - sA / W u lA sB sA",
    "B152 2:16x4+0:32x1 C sB lA sA G / W H - - -",
    "B153 2:16x4+0:32x1 C sB lA sA G / W H sA - -",
    "B154 2:16x4+0:32x1 C sB lA sA G / W H sA lA -",
    "B155 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - -",
    "B156 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA",
    "B157 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA - - -",
    "B158 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - -",
    "B159 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - - / C lA - - -",
    "B160 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - - / C lA lA - -",
    "B161 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - - / C lA lA sA -",
    "B162 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - - / C lA lA sA lA",
    "B163 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - - / C lA lA sA lA / W t - - -",
    "B164 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - - / C lA lA sA lA / W t t - -",
    "B165 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - - / C lA lA sA lA / W t t sA -",
    "B166 2:16x2+0:32x1 W - lD - G / W lB sA H -",
    "B167 2:16x2+0:32x1 W - lD - G / W lB sA H t",
    "B168 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - -",
    "B169 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b",
    "B170 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b / C - - - sB",
    "B171 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b / C - - - sB / C - sB - -",
    "B172 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b / C - - - sB / C - sB - lA",
    "B173 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b / C - - - sB / C - sB - lA / W u - - -",
    "B174 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b / C - - - sB / C - sB - lA / W u - b -",
    "B175 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b / C - - - sB / C - sB - lA / W u - b - / W - lS - -",
    "B176 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b / C - - - sB / C - sB - lA / W u - b - / W - lS - lA",
    "B177 2:16x2+1:32x1 W sA G H -",
    "B178 2:16x2+1:32x1 W sA G H sA",
    "B179 2:16x2+1:32x1 W sA G H sA / C lA - - -",
    "B180 2:16x2+1:32x1 W sA G H sA / C lA - u -",
    "B181 2:16x2+1:32x1 W sA G H sA / C lA - u lA",
    "B182 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA - - -",
    "B183 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - -",
    "B184 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG",
    "B185 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD -",
    "B186 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD - / C u - - -",
    "B187 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD - / C u b - -",
    "B188 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD - / C u b u -",
    "B189 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD - / C u b u lR",
    "B190 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD - / C u b u lR / W - - - - / W - u - -",
    "B191 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD - / C u b u lR / W - - - - / W - u lA -",
    "B192 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD - / C u b u lR / W - - - - / W - u lA T",
    "B193 2:16x2+0:32x1 W T lA G - / C b H - -",
    "B194 2:16x2+0:32x1 W T lA G - / C b H lS -",
    "B195 2:16x2+0:32x1 W T lA G - / C b H lS sS",
    "B196 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA - -",
    "B197 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA -",
    "B198 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA",
    "B199 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b - - -",
    "B200 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u - -",
    "B201 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u -",
    "B202 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA -",
    "B203 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA lA",
    "B204 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA lA / C b - - -",
    "B205 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA lA / C b - b -",
    "B206 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA lA / C b - b t",
    "B207 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA lA / C b - b t / C sA - - -",
    "B208 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA lA / C b - b t / C sA sB - -",
    "B209 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA lA / C b - b t / C sA sB lA -",
    "B210 2:16x3+1:32x1 W sB t b G / W sB lB H -",
    "B211 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - - -",
    "B212 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA -",
    "B213 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T - - -",
    "B214 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u - -",
    "B215 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB -",
    "B216 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB",
    "B217 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA - - -",
    "B218 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA - -",
    "B219 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T -",
    "B220 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T T",
    "B221 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T T / W b - - -",
    "B222 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T T / W b - lA -",
    "B223 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T T / W b - lA lA",
    "B224 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T T / W b - lA lA / W - b - -",
    "B225 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T T / W b - lA lA / W - b lA -",
    "B226 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T T / W b - lA lA / W - b lA T",
    "B227 2:16x4+1:32x1 W G - lA H",
    "B228 2:16x4+1:32x1 W G - lA H / W lP - - -",
    "B229 2:16x4+1:32x1 W G - lA H / W lP - lA -",
    "B230 2:16x4+1:32x1 W G - lA H / W lP - lA I",
    "B231 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB - - -",
    "B232 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - -",
    "B233 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u",
    "B234 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA - - -",
    "B235 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC - -",
    "B236 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP -",
    "B237 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB",
    "B238 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - - -",
    "B239 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - t -",
    "B240 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - t - / C b - - -",
    "B241 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - t - / C b u - -",
    "B242 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - t - / C b u - b",
    "B243 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - t - / C b u - b / W - sA - -",
    "B244 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - t - / C b u - b / W - sA t -",
    "B245 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - t - / C b u - b / W - sA t u",
    "B246 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H -",
    "B247 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u",
    "B248 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA - - -",
    "B249 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR - -",
    "B250 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS -",
    "B251 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u",
    "B252 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS - - -",
    "B253 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA - -",
    "B254 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA -",
    "B255 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA",
    "B256 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA",
    "B257 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA / W b - - -",
    "B258 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA / W b lA - -",
    "B259 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA / W b lA u -",
    "B260 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA / W b lA u sA",
    "B261 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA / W b lA u sA / W sA - - -",
    "B262 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA / W b lA u sA / W sA lA - -",
    "B263 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA / W b lA u sA / W sA lA - lA",
    "B264 2l:5x4+6:16 C sA G - lA / W - sA H -",
    "B265 2l:5x4+6:16 C sA G - lA / W - sA H sA",
    "B266 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u - - -",
    "B267 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA - -",
    "B268 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u -",
    "B269 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA",
    "B270 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA - -",
    "B271 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t -",
    "B272 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA",
    "B273 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T - - -",
    "B274 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - -",
    "B275 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA",
    "B276 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b - - -",
    "B277 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b lA - -",
    "B278 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b lA - u",
    "B279 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b lA - u / C sA - - -",
    "B280 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b lA - u / C sA lA - -",
    "B281 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b lA - u / C sA lA lA -",
    "B282 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b lA - u / C sA lA lA - / C - lS - -",
    "B283 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b lA - u / C sA lA lA - / C - lS lB -",
    "B284 2:16x3+0:32x1 C G sA - - / C - H - -",
    "B285 2:16x3+0:32x1 C G sA - - / C - H lA -",
    "B286 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB - - -",
    "B287 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u - -",
    "B288 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b -",
    "B289 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS",
    "B290 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - - -",
    "B291 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC -",
    "B292 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA",
    "B293 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b - - -",
    "B294 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA - -",
    "B295 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t -",
    "B296 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB",
    "B297 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS - - -",
    "B298 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS sB - -",
    "B299 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS sB lA -",
    "B300 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS sB lA b",
    "B301 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS sB lA b / C sA - - -",
    "B302 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS sB lA b / C sA lD - -",
    "B303 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS sB lA b / C sA lD lS -",
    "B304 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS sB lA b / C sA lD lS - / W - - - lA",
    "B305 2:16x4+1:32x1 W lP lB lG T / W G b u H",
    "B306 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u - - -",
    "B307 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T - -",
    "B308 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB -",
    "B309 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u - - -",
    "B310 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA - -",
    "B311 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA -",
    "B312 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA",
    "B313 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I - -",
    "B314 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD -",
    "B315 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA",
    "B316 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA / W t - - -",
    "B317 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA / W t sA - -",
    "B318 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA / W t sA lG -",
    "B319 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA / W t sA lG - / W - sA - -",
    "B320 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA / W t sA lG - / W - sA - - / W lA - - -",
    "B321 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA / W t sA lG - / W - sA - - / W lA lA - -",
    "B322 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA / W t sA lG - / W - sA - - / W lA lA lP -",
    "B323 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - -",
    "B324 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB",
    "B325 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u - - -",
    "B326 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - -",
    "B327 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u",
    "B328 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - - -",
    "B329 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB -",
    "B330 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS",
    "B331 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t - - -",
    "B332 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA - -",
    "B333 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB -",
    "B334 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD",
    "B335 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD / W - lA - -",
    "B336 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD / W - lA lR -",
    "B337 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD / W - lA lR u",
    "B338 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD / W - lA lR u / W sB - - -",
    "B339 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD / W - lA lR u / W sB lA - -",
    "B340 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD / W - lA lR u / W sB lA lB -",
    "B341 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD / W - lA lR u / W sB lA lB sA",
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
    printf("\nbus/bus-cuttwo\n");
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
        if (ch1 >= 0) printf("X %.4s c%d h%08x %d %d %d least %d %d %d |", s, c, (unsigned)h, best[2], best[1], best[8], best[9], best[10], best[11]);
        else printf("X %.4s c%d h%08x %d %d - least %d %d - |", s, c, (unsigned)h, best[2], best[1], best[9], best[10]); for (int i = 0; i < t && i < 4; i++) printf(" %d", best[3 + i]); printf(" @%d", lowb); printf(stuck ? " STUCK\n" : "\n");
    }
    calibrate("behind");
    ch1 = ch2 = -1; w32(0x1F801814u, 0x04000000u); w16(0x1F801DAAu, cnt); w16(0x1F801104u, m0); w32(0x1F801824u, 0x80000000u); w32(0x1F8010F0u, dpcr); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nbus/bus-cuttwo: Done.\n");
    for (;;) VSync(0);
}
