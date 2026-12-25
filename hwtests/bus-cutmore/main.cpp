/*
 * bus/bus-cutmore - dense code beside a list or the MDEC's pair, blocks not in the first ladders, cut off behind every word (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. The first ladders (bus-cutlist, bus-cutmdec) gave four rules in a day: a block cut behind each word shows the word at which console and rules part (experiments/bus-model/v6).
 * WHAT. bus/bus-cutmore' harness and output, other blocks: 524 cuts of 38 blocks of judge day's and bus-true's that the rules still get wrong (experiments/clockmap/dmaerr/mkcut2.js). The words are as in hwtests/bus-blocks/main.cpp.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-cutmore --quiet=6000`.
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
    "B001 2l:3x5 W b lB G -",
    "B002 2l:3x5 W b lB G lA",
    "B003 2l:3x5 W b lB G lA / W - lS - -",
    "B004 2l:3x5 W b lB G lA / W - lS - - / W - T - -",
    "B005 2l:3x5 W b lB G lA / W - lS - - / W - T T -",
    "B006 2l:3x5 W b lB G lA / W - lS - - / W - T T sD",
    "B007 2l:7x12 W lG lB lA G",
    "B008 2l:7x12 W lG lB lA G / W lA - - -",
    "B009 2l:7x12 W lG lB lA G / W lA sA - -",
    "B010 2l:7x12 W lG lB lA G / W lA sA u -",
    "B011 2l:7x12 W lG lB lA G / W lA sA u - / W u - - -",
    "B012 2l:7x12 W lG lB lA G / W lA sA u - / W u sA - -",
    "B013 2l:7x12 W lG lB lA G / W lA sA u - / W u sA lA -",
    "B014 2l:7x12 W lG lB lA G / W lA sA u - / W u sA lA lR",
    "B015 1:32x1+0:32x1 C G lA sA - / C lB H - -",
    "B016 1:32x1+0:32x1 C G lA sA - / C lB H sB -",
    "B017 1:32x1+0:32x1 C G lA sA - / C lB H sB lB",
    "B018 1:32x1+0:32x1 C G lA sA - / C lB H sB lB / W lG - - -",
    "B019 1:32x1+0:32x1 C G lA sA - / C lB H sB lB / W lG - lG -",
    "B020 1:32x1+0:32x1 W lA sA G H",
    "B021 1:32x1+0:32x1 W lA sA G H / W sG - - -",
    "B022 1:32x1+0:32x1 W lA sA G H / W sG sA - -",
    "B023 1:32x1+0:32x1 W lA sA G H / W sG sA sS -",
    "B024 1:32x1+0:32x1 W lA sA G H / W sG sA sS lB",
    "B025 1:32x1+0:32x1 W lA sA G H / W sG sA sS lB / C - sB - -",
    "B026 1:32x1+0:32x1 W lA sA G H / W sG sA sS lB / C - sB lA -",
    "B027 1:32x1+0:32x1 W lA sA G H / W sG sA sS lB / C - sB lA T",
    "B028 2l:4x1 W sB G - -",
    "B029 2l:4x1 W sB G lG -",
    "B030 2l:4x1 W sB G lG - / C lB - - -",
    "B031 2l:4x1 W sB G lG - / C lB - lA -",
    "B032 2l:4x1 W sB G lG - / C lB - lA u",
    "B033 2l:4x1 W sB G lG - / C lB - lA u / W sA - - -",
    "B034 2l:4x1 W sB G lG - / C lB - lA u / W sA - lA -",
    "B035 2l:4x1 W sB G lG - / C lB - lA u / W sA - lA b",
    "B036 2l:4x1 W sB G lG - / C lB - lA u / W sA - lA b / W lA - - -",
    "B037 2l:4x1 W sB G lG - / C lB - lA u / W sA - lA b / W lA lR - -",
    "B038 2l:4x1 W sB G lG - / C lB - lA u / W sA - lA b / W lA lR - u",
    "B039 2l:8x0 W sA G - -",
    "B040 2l:8x0 W sA G - lA",
    "B041 2l:8x0 W sA G - lA / W lC - - -",
    "B042 2l:8x0 W sA G - lA / W lC lA - -",
    "B043 2l:8x0 W sA G - lA / W lC lA - - / C lA - - -",
    "B044 2l:8x0 W sA G - lA / W lC lA - - / C lA lA - -",
    "B045 2l:8x0 W sA G - lA / W lC lA - - / C lA lA lA -",
    "B046 2l:8x0 W sA G - lA / W lC lA - - / C lA lA lA sA",
    "B047 2l:5x5 W - sA lA T / W G - - -",
    "B048 2l:5x5 W - sA lA T / W G lB - -",
    "B049 2l:5x5 W - sA lA T / W G lB sP -",
    "B050 2l:5x5 W - sA lA T / W G lB sP lP",
    "B051 2l:5x5 W - sA lA T / W G lB sP lP / W sA - - -",
    "B052 2l:5x5 W - sA lA T / W G lB sP lP / W sA - sB -",
    "B053 2l:5x5 W - sA lA T / W G lB sP lP / W sA - sB u",
    "B054 2l:5x5 W - sA lA T / W G lB sP lP / W sA - sB u / W - lC - -",
    "B055 2l:5x5 W - sA lA T / W G lB sP lP / W sA - sB u / W - lC sB -",
    "B056 2l:2x12 W lA lG sB G",
    "B057 2l:2x12 W lA lG sB G / W lB - - -",
    "B058 2l:2x12 W lA lG sB G / W lB u - -",
    "B059 2l:2x12 W lA lG sB G / W lB u lD -",
    "B060 2l:2x12 W lA lG sB G / W lB u lD sA",
    "B061 2l:2x12 W lA lG sB G / W lB u lD sA / W lC - - -",
    "B062 2l:2x12 W lA lG sB G / W lB u lD sA / W lC t - -",
    "B063 2l:2x12 W lA lG sB G / W lB u lD sA / W lC t T -",
    "B064 2l:2x12 W lA lG sB G / W lB u lD sA / W lC t T sA",
    "B065 2l:2x12 W lA lG sB G / W lB u lD sA / W lC t T sA / W u - - -",
    "B066 2l:2x12 W lA lG sB G / W lB u lD sA / W lC t T sA / W u lP - -",
    "B067 2l:2x12 W lA lG sB G / W lB u lD sA / W lC t T sA / W u lP sA -",
    "B068 0:32x1+1:32x1 C lA sA - G / W H - - -",
    "B069 0:32x1+1:32x1 C lA sA - G / W H sA - -",
    "B070 0:32x1+1:32x1 C lA sA - G / W H sA - lA",
    "B071 0:32x1+1:32x1 C lA sA - G / W H sA - lA / W - - lG -",
    "B072 0:32x1+1:32x1 C lA sA - G / W H sA - lA / W - - lG lD",
    "B073 0:32x1+1:32x1 C lA sA - G / W H sA - lA / W - - lG lD / C u - - -",
    "B074 0:32x1+1:32x1 C lA sA - G / W H sA - lA / W - - lG lD / C u sA - -",
    "B075 0:32x1+1:32x1 W - G - H",
    "B076 0:32x1+1:32x1 W - G - H / W lA - - -",
    "B077 0:32x1+1:32x1 W - G - H / W lA t - -",
    "B078 0:32x1+1:32x1 W - G - H / W lA t u -",
    "B079 0:32x1+1:32x1 W - G - H / W lA t u sB",
    "B080 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB - - -",
    "B081 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB t - -",
    "B082 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB t sA -",
    "B083 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB t sA sA",
    "B084 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB t sA sA / W T - - -",
    "B085 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB t sA sA / W T lA - -",
    "B086 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB t sA sA / W T lA lA -",
    "B087 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB t sA sA / W T lA lA u",
    "B088 0:32x1+1:32x1 W G lA t u / W lS lG H -",
    "B089 0:32x1+1:32x1 W G lA t u / W lS lG H u",
    "B090 0:32x1+1:32x1 W G lA t u / W lS lG H u / C b - - -",
    "B091 0:32x1+1:32x1 W G lA t u / W lS lG H u / C b lA - -",
    "B092 0:32x1+1:32x1 W G lA t u / W lS lG H u / C b lA - lA",
    "B093 0:32x1+1:32x1 W G lA t u / W lS lG H u / C b lA - lA / W lA - - -",
    "B094 0:32x1+1:32x1 W G lA t u / W lS lG H u / C b lA - lA / W lA - lS -",
    "B095 0:32x1+1:32x1 W G lA t u / W lS lG H u / C b lA - lA / W lA - lS T",
    "B096 0:32x1+1:32x1 W sG lB G lA / C H - - -",
    "B097 0:32x1+1:32x1 W sG lB G lA / C H lA - -",
    "B098 0:32x1+1:32x1 W sG lB G lA / C H lA u -",
    "B099 0:32x1+1:32x1 W sG lB G lA / C H lA u - / W sS - - -",
    "B100 0:32x1+1:32x1 W sG lB G lA / C H lA u - / W sS - lA -",
    "B101 0:32x1+1:32x1 W sG lB G lA / C H lA u - / W sS - lA - / W T - - -",
    "B102 0:32x1+1:32x1 W sG lB G lA / C H lA u - / W sS - lA - / W T u - -",
    "B103 0:32x1+1:32x1 W sG lB G lA / C H lA u - / W sS - lA - / W T u lA -",
    "B104 0:32x1+1:32x1 W sG lB G lA / C H lA u - / W sS - lA - / W T u lA sA",
    "B105 0:32x1+1:32x1 W sA G lA - / W sA H - -",
    "B106 0:32x1+1:32x1 W sA G lA - / W sA H - - / W lA - - -",
    "B107 0:32x1+1:32x1 W sA G lA - / W sA H - - / W lA - u -",
    "B108 0:32x1+1:32x1 W sA G lA - / W sA H - - / W lA - u u",
    "B109 0:32x1+1:32x1 W sA G lA - / W sA H - - / W lA - u u / C - - lA -",
    "B110 0:32x1+1:32x1 W sA G lA - / W sA H - - / W lA - u u / C - - lA T",
    "B111 0:32x1+1:32x1 W sA G lA - / W sA H - - / W lA - u u / C - - lA T / W - u - -",
    "B112 0:32x1+1:32x1 W sA G lA - / W sA H - - / W lA - u u / C - - lA T / W - u - sA",
    "B113 1:32x1+0:32x1 W T sB G - / W - b lA H",
    "B114 1:32x1+0:32x1 W T sB G - / W - b lA H / W lP - - -",
    "B115 1:32x1+0:32x1 W T sB G - / W - b lA H / W lP b - -",
    "B116 1:32x1+0:32x1 W T sB G - / W - b lA H / W lP b u -",
    "B117 1:32x1+0:32x1 W T sB G - / W - b lA H / W lP b u u",
    "B118 1:32x1+0:32x1 W T sB G - / W - b lA H / W lP b u u / W - - sA -",
    "B119 1:32x1+0:32x1 W T sB G - / W - b lA H / W lP b u u / W - - sA lG",
    "B120 1:32x1+0:32x1 W T sB G - / W - b lA H / W lP b u u / W - - sA lG / W - lG - -",
    "B121 0:32x1+1:32x1 W - - t lP / C G lP lB H",
    "B122 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I - - -",
    "B123 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I lA - -",
    "B124 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I lA sB -",
    "B125 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I lA sB - / C b - - -",
    "B126 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I lA sB - / C b - lB -",
    "B127 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I lA sB - / C b - lB lG",
    "B128 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I lA sB - / C b - lB lG / C sA - - -",
    "B129 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I lA sB - / C b - lB lG / C sA b - -",
    "B130 1:32x1+0:32x1 W lA b G sA / C - lA lG H",
    "B131 1:32x1+0:32x1 W lA b G sA / C - lA lG H / W lA - - -",
    "B132 1:32x1+0:32x1 W lA b G sA / C - lA lG H / W lA - lA -",
    "B133 1:32x1+0:32x1 W lA b G sA / C - lA lG H / W lA - lA lG",
    "B134 1:32x1+0:32x1 W lA b G sA / C - lA lG H / W lA - lA lG / C lA - - -",
    "B135 1:32x1+0:32x1 W lA b G sA / C - lA lG H / W lA - lA lG / C lA sA - -",
    "B136 1:32x1+0:32x1 W lA b G sA / C - lA lG H / W lA - lA lG / C lA sA - lA",
    "B137 1:32x1+0:32x1 W lA b G sA / C - lA lG H / W lA - lA lG / C lA sA - lA / W - - u -",
    "B138 2l:4x0 W lA lA lP - / W G - - -",
    "B139 2l:4x0 W lA lA lP - / W G lG - -",
    "B140 2l:4x0 W lA lA lP - / W G lG u -",
    "B141 2l:4x0 W lA lA lP - / W G lG u u",
    "B142 2l:4x0 W lA lA lP - / W G lG u u / C - T - -",
    "B143 2l:4x0 W lA lA lP - / W G lG u u / C - T lA -",
    "B144 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - - -",
    "B145 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - b -",
    "B146 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - b - / W sA - - -",
    "B147 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - b - / W sA u - -",
    "B148 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - b - / W sA u sA -",
    "B149 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - b - / W sA u sA lB",
    "B150 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - b - / W sA u sA lB / C - u - -",
    "B151 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - b - / W sA u sA lB / C - u lA -",
    "B152 2l:7x5 C - lB sA sS / C G - - -",
    "B153 2l:7x5 C - lB sA sS / C G - sB -",
    "B154 2l:7x5 C - lB sA sS / C G - sB lB",
    "B155 2l:7x5 C - lB sA sS / C G - sB lB / C lA - - -",
    "B156 2l:7x5 C - lB sA sS / C G - sB lB / C lA b - -",
    "B157 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA -",
    "B158 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA",
    "B159 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b - - -",
    "B160 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T - -",
    "B161 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u -",
    "B162 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u u",
    "B163 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u u / C b - - -",
    "B164 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u u / C b lB - -",
    "B165 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u u / C b lB lB -",
    "B166 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u u / C b lB lB u",
    "B167 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u u / C b lB lB u / C - lC - -",
    "B168 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u u / C b lB lB u / C - lC sA -",
    "B169 2l:7x4 W sA - G -",
    "B170 2l:7x4 W sA - G lA",
    "B171 2l:7x4 W sA - G lA / C - lA - -",
    "B172 2l:7x4 W sA - G lA / C - lA lB -",
    "B173 2l:7x4 W sA - G lA / C - lA lB sD",
    "B174 2l:7x4 W sA - G lA / C - lA lB sD / W lB - - -",
    "B175 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA -",
    "B176 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC - - -",
    "B177 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA - -",
    "B178 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP -",
    "B179 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB",
    "B180 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB / C t - - -",
    "B181 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB / C t lA - -",
    "B182 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB / C t lA sA -",
    "B183 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB / C t lA sA u",
    "B184 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB / C t lA sA u / W lB - - -",
    "B185 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB / C t lA sA u / W lB t - -",
    "B186 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB / C t lA sA u / W lB t - lA",
    "B187 0:32x1+1:32x1 W lA sG - G / C lG b u H",
    "B188 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR - - -",
    "B189 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - -",
    "B190 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS",
    "B191 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS / C lA - - -",
    "B192 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS / C lA t - -",
    "B193 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS / C lA t - - / C sA - - -",
    "B194 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS / C lA t - - / C sA - u -",
    "B195 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS / C lA t - - / C sA - u T",
    "B196 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS / C lA t - - / C sA - u T / W - - lA -",
    "B197 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS / C lA t - - / C sA - u T / W - - lA t",
    "B198 1:32x1+0:32x1 C G - - H",
    "B199 1:32x1+0:32x1 C G - - H / W sB - - -",
    "B200 1:32x1+0:32x1 C G - - H / W sB T - -",
    "B201 1:32x1+0:32x1 C G - - H / W sB T - u",
    "B202 1:32x1+0:32x1 C G - - H / W sB T - u / C lB - - -",
    "B203 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I - -",
    "B204 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b -",
    "B205 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP",
    "B206 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC - - -",
    "B207 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA - -",
    "B208 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA lA -",
    "B209 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA lA lG",
    "B210 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA lA lG / C u - - -",
    "B211 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA lA lG / C u sA - -",
    "B212 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA lA lG / C u sA - lA",
    "B213 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA lA lG / C u sA - lA / C T - - -",
    "B214 2l:7x12 C - G - -",
    "B215 2l:7x12 C - G lC -",
    "B216 2l:7x12 C - G lC sA",
    "B217 2l:7x12 C - G lC sA / W sA - - -",
    "B218 2l:7x12 C - G lC sA / W sA lA - -",
    "B219 2l:7x12 C - G lC sA / W sA lA lA -",
    "B220 2l:7x12 C - G lC sA / W sA lA lA - / W sA - - -",
    "B221 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG - -",
    "B222 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS -",
    "B223 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA",
    "B224 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG - - -",
    "B225 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG lA - -",
    "B226 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG lA T -",
    "B227 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG lA T u",
    "B228 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG lA T u / C - - lA -",
    "B229 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG lA T u / C - - lA lD",
    "B230 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG lA T u / C - - lA lD / C lB - - -",
    "B231 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG lA T u / C - - lA lD / C lB - sA -",
    "B232 1:32x1+0:32x1 C lS sA G lB / W H - - -",
    "B233 1:32x1+0:32x1 C lS sA G lB / W H sB - -",
    "B234 1:32x1+0:32x1 C lS sA G lB / W H sB lA -",
    "B235 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB",
    "B236 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - - -",
    "B237 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T -",
    "B238 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA",
    "B239 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - -",
    "B240 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA",
    "B241 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA / C - sA - -",
    "B242 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA / C - sA lA -",
    "B243 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA / C - sA lA lG",
    "B244 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA / C - sA lA lG / C - sA - -",
    "B245 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA / C - sA lA lG / C - sA lA -",
    "B246 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA / C - sA lA lG / C - sA lA T",
    "B247 2l:3x9 C lB sA G -",
    "B248 2l:3x9 C lB sA G lA",
    "B249 2l:3x9 C lB sA G lA / W sA - - -",
    "B250 2l:3x9 C lB sA G lA / W sA - - b",
    "B251 2l:3x9 C lB sA G lA / W sA - - b / C lA - - -",
    "B252 2l:3x9 C lB sA G lA / W sA - - b / C lA u - -",
    "B253 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA",
    "B254 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA - -",
    "B255 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u -",
    "B256 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA",
    "B257 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA - - -",
    "B258 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB - -",
    "B259 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB sA -",
    "B260 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB sA lA",
    "B261 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB sA lA / W - u - -",
    "B262 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB sA lA / W - u - lB",
    "B263 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB sA lA / W - u - lB / W sA - - -",
    "B264 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB sA lA / W - u - lB / W sA u - -",
    "B265 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB sA lA / W - u - lB / W sA u - u",
    "B266 0:32x1+1:32x1 C - b - G / C lS t u - / W u H - -",
    "B267 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b -",
    "B268 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP",
    "B269 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u -",
    "B270 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA",
    "B271 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - - -",
    "B272 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - lB -",
    "B273 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - lB lB",
    "B274 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - lB lB / W - - lA -",
    "B275 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - lB lB / W - - lA lG",
    "B276 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - lB lB / W - - lA lG / W lB - - -",
    "B277 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - lB lB / W - - lA lG / W lB u - -",
    "B278 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - lB lB / W - - lA lG / W lB u sS -",
    "B279 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H - -",
    "B280 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA -",
    "B281 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u",
    "B282 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB - -",
    "B283 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u -",
    "B284 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA",
    "B285 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - -",
    "B286 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - lA",
    "B287 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - lA / W lR - - -",
    "B288 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - lA / W lR lD - -",
    "B289 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - lA / W lR lD b -",
    "B290 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - lA / W lR lD b - / W T - - -",
    "B291 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - lA / W lR lD b - / W T lS - -",
    "B292 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - lA / W lR lD b - / W T lS - u",
    "B293 0:32x1+1:32x1 W - b G - / W - lA H -",
    "B294 0:32x1+1:32x1 W - b G - / W - lA H - / W b - - -",
    "B295 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR -",
    "B296 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA",
    "B297 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - - -",
    "B298 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA -",
    "B299 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB",
    "B300 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB -",
    "B301 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB sA",
    "B302 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB sA / W lA - - -",
    "B303 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB sA / W lA - - t",
    "B304 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB sA / W lA - - t / W u - - -",
    "B305 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB sA / W lA - - t / W u lA - -",
    "B306 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB sA / W lA - - t / W u lA sA -",
    "B307 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB sA / W lA - - t / W u lA sA u",
    "B308 0:32x1+1:32x1 W b sA G lA / C H - - -",
    "B309 0:32x1+1:32x1 W b sA G lA / C H b - -",
    "B310 0:32x1+1:32x1 W b sA G lA / C H b sG -",
    "B311 0:32x1+1:32x1 W b sA G lA / C H b sG u",
    "B312 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP -",
    "B313 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG -",
    "B314 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP",
    "B315 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD - - -",
    "B316 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS - -",
    "B317 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b -",
    "B318 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b lA",
    "B319 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b lA / C t - - -",
    "B320 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b lA / C t sA - -",
    "B321 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b lA / C t sA lA -",
    "B322 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b lA / C t sA lA T",
    "B323 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b lA / C t sA lA T / W T - - -",
    "B324 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b lA / C t sA lA T / W T - - lA",
    "B325 1:32x1+0:32x1 C lA G u H",
    "B326 1:32x1+0:32x1 C lA G u H / C - - lA -",
    "B327 1:32x1+0:32x1 C lA G u H / C - - lA lB",
    "B328 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - - -",
    "B329 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB -",
    "B330 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA",
    "B331 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD - -",
    "B332 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA -",
    "B333 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA - / C - sS - -",
    "B334 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA - / C - sS lA -",
    "B335 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA - / C - sS lA lG",
    "B336 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA - / C - sS lA lG / W - b - -",
    "B337 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA - / C - sS lA lG / W - b - u",
    "B338 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA - / C - sS lA lG / W - b - u / W - lP - -",
    "B339 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA - / C - sS lA lG / W - b - u / W - lP lA -",
    "B340 0:32x1+1:32x1 C - G lB lP / W H - - -",
    "B341 0:32x1+1:32x1 C - G lB lP / W H u - -",
    "B342 0:32x1+1:32x1 C - G lB lP / W H u - lB",
    "B343 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - - -",
    "B344 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b -",
    "B345 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA",
    "B346 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - -",
    "B347 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA",
    "B348 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA -",
    "B349 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG",
    "B350 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG / W - - sA -",
    "B351 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG / W - - sA sB",
    "B352 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG / W - - sA sB / C lG - - -",
    "B353 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG / W - - sA sB / C lG sA - -",
    "B354 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG / W - - sA sB / C lG sA lB -",
    "B355 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG / W - - sA sB / C lG sA lB sA",
    "B356 0:32x1+1:32x1 W - sA b G / W H - - -",
    "B357 0:32x1+1:32x1 W - sA b G / W H - lA -",
    "B358 0:32x1+1:32x1 W - sA b G / W H - lA lR",
    "B359 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b - - -",
    "B360 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA - -",
    "B361 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA -",
    "B362 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA",
    "B363 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA - -",
    "B364 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA -",
    "B365 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB - - -",
    "B366 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - -",
    "B367 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA",
    "B368 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB - - -",
    "B369 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB u - -",
    "B370 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB u sB -",
    "B371 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB u sB lA",
    "B372 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB u sB lA / W lR - - -",
    "B373 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB u sB lA / W lR lB - -",
    "B374 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB u sB lA / W lR lB u -",
    "B375 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB u sB lA / W lR lB u T",
    "B376 2l:8x1 C - lA sA G",
    "B377 2l:8x1 C - lA sA G / W - lA - -",
    "B378 2l:8x1 C - lA sA G / W - lA - lB",
    "B379 2l:8x1 C - lA sA G / W - lA - lB / W - t - -",
    "B380 2l:8x1 C - lA sA G / W - lA - lB / W - t u -",
    "B381 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD - - -",
    "B382 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA - -",
    "B383 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T -",
    "B384 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - - -",
    "B385 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I -",
    "B386 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA",
    "B387 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA / W - - sA -",
    "B388 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA / W - - sA u",
    "B389 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA / W - - sA u / C - - u -",
    "B390 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA / W - - sA u / C - - u sA",
    "B391 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA / W - - sA u / C - - u sA / C u - - -",
    "B392 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA / W - - sA u / C - - u sA / C u T - -",
    "B393 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA / W - - sA u / C - - u sA / C u T - lG",
    "B394 0:32x1+1:32x1 W lA G lA H",
    "B395 0:32x1+1:32x1 W lA G lA H / W lR - - -",
    "B396 0:32x1+1:32x1 W lA G lA H / W lR lA - -",
    "B397 0:32x1+1:32x1 W lA G lA H / W lR lA sA -",
    "B398 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA",
    "B399 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB - - -",
    "B400 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB - -",
    "B401 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I -",
    "B402 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T",
    "B403 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA - - -",
    "B404 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG - -",
    "B405 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u -",
    "B406 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b",
    "B407 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP - - -",
    "B408 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA - -",
    "B409 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA lB -",
    "B410 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA lB t",
    "B411 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA lB t / W lR - - -",
    "B412 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA lB t / W lR lA - -",
    "B413 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA lB t / W lR lA - lB",
    "B414 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA lB t / W lR lA - lB / C - - lC -",
    "B415 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA lB t / W lR lA - lB / C - - lC sA",
    "B416 2l:5x12 C b sA G -",
    "B417 2l:5x12 C b sA G lA",
    "B418 2l:5x12 C b sA G lA / W lA - - -",
    "B419 2l:5x12 C b sA G lA / W lA lG - -",
    "B420 2l:5x12 C b sA G lA / W lA lG - lS",
    "B421 2l:5x12 C b sA G lA / W lA lG - lS / C - b - -",
    "B422 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA",
    "B423 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - -",
    "B424 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - - -",
    "B425 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA -",
    "B426 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA - / C - - sA -",
    "B427 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA - / C - - sA sB",
    "B428 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA - / C - - sA sB / C sA - - -",
    "B429 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA - / C - - sA sB / C sA lP - -",
    "B430 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA - / C - - sA sB / C sA lP - sB",
    "B431 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA - / C - - sA sB / C sA lP - sB / C lG - - -",
    "B432 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA - / C - - sA sB / C sA lP - sB / C lG - - sA",
    "B433 2l:3x4 W sA lA lA G",
    "B434 2l:3x4 W sA lA lA G / W sA - - -",
    "B435 2l:3x4 W sA lA lA G / W sA u - -",
    "B436 2l:3x4 W sA lA lA G / W sA u - lS",
    "B437 2l:3x4 W sA lA lA G / W sA u - lS / W - u - -",
    "B438 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA -",
    "B439 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA",
    "B440 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA - - -",
    "B441 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - -",
    "B442 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u",
    "B443 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB - - -",
    "B444 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB - -",
    "B445 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b -",
    "B446 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t",
    "B447 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u - - -",
    "B448 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA - -",
    "B449 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD -",
    "B450 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB",
    "B451 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB / W lA - - -",
    "B452 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB / W lA lG - -",
    "B453 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB / W lA lG - t",
    "B454 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB / W lA lG - t / W lG - - -",
    "B455 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB / W lA lG - t / W lG lA - -",
    "B456 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB / W lA lG - t / W lG lA lA -",
    "B457 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB / W lA lG - t / W lG lA lA T",
    "B458 2l:5x12 W - b G -",
    "B459 2l:5x12 W - b G lA",
    "B460 2l:5x12 W - b G lA / W lB - - -",
    "B461 2l:5x12 W - b G lA / W lB sA - -",
    "B462 2l:5x12 W - b G lA / W lB sA b -",
    "B463 2l:5x12 W - b G lA / W lB sA b sB",
    "B464 2l:5x12 W - b G lA / W lB sA b sB / C lG - - -",
    "B465 2l:5x12 W - b G lA / W lB sA b sB / C lG u - -",
    "B466 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA -",
    "B467 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR",
    "B468 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA - - -",
    "B469 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b - -",
    "B470 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t -",
    "B471 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA - - -",
    "B472 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u - -",
    "B473 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA -",
    "B474 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS",
    "B475 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA - -",
    "B476 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA lB -",
    "B477 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA lB lB",
    "B478 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA lB lB / C - lC - -",
    "B479 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA lB lB / C - lC lG -",
    "B480 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA lB lB / C - lC lG lG",
    "B481 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA lB lB / C - lC lG lG / W lA - - -",
    "B482 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA lB lB / C - lC lG lG / W lA u - -",
    "B483 1:32x1+0:32x1 C sS sB - sA / C G b - H",
    "B484 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - - -",
    "B485 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u -",
    "B486 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG",
    "B487 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u - - -",
    "B488 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b - -",
    "B489 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u -",
    "B490 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA",
    "B491 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG - - -",
    "B492 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR - -",
    "B493 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA -",
    "B494 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - -",
    "B495 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - lG",
    "B496 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - lG / C sB - - -",
    "B497 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - lG / C sB lA - -",
    "B498 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - lG / C sB lA sA -",
    "B499 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - lG / C sB lA sA lB",
    "B500 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - lG / C sB lA sA lB / C lA - - -",
    "B501 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - lG / C sB lA sA lB / C lA sA - -",
    "B502 1:32x1+0:32x1 W t G H -",
    "B503 1:32x1+0:32x1 W t G H lS",
    "B504 1:32x1+0:32x1 W t G H lS / C lC - - -",
    "B505 1:32x1+0:32x1 W t G H lS / C lC sA - -",
    "B506 1:32x1+0:32x1 W t G H lS / C lC sA sG -",
    "B507 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG - -",
    "B508 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA -",
    "B509 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA",
    "B510 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - - -",
    "B511 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T -",
    "B512 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u",
    "B513 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u - -",
    "B514 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA -",
    "B515 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T",
    "B516 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA - - -",
    "B517 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB - -",
    "B518 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB lP -",
    "B519 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB lP - / W sA - - -",
    "B520 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB lP - / W sA lP - -",
    "B521 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB lP - / W sA lP - lB",
    "B522 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB lP - / W sA lP - lB / W lA - - -",
    "B523 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB lP - / W sA lP - lB / W lA - lA -",
    "B524 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB lP - / W sA lP - lB / W lA - lA sB",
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
    printf("\nbus/bus-cutmore\n");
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
    printf("\nbus/bus-cutmore: Done.\n");
    for (;;) VSync(0);
}
