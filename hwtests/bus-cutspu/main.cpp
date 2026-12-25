/*
 * bus/bus-cutspu - dense code beside a write to the SPU, cut off behind every word (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. The first ladders (bus-cutlist, bus-cutmdec) gave four rules in a day: a block cut behind each word shows the word at which console and rules part (experiments/bus-model/v6).
 * WHAT. bus/bus-cutspu' harness and output, other blocks: 309 cuts of 24 blocks of judge day's and bus-true's that the rules still get wrong (experiments/clockmap/dmaerr/mkcut2.js). The words are as in hwtests/bus-blocks/main.cpp.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-cutspu --quiet=6000`.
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
    "B001 4:4x3 C sP - sA G",
    "B002 4:4x3 C sP - sA G / W lA - - -",
    "B003 4:4x3 C sP - sA G / W lA u - -",
    "B004 4:4x3 C sP - sA G / W lA u lB -",
    "B005 4:4x3 C sP - sA G / W lA u lB - / C sP - - -",
    "B006 4:4x3 C sP - sA G / W lA u lB - / C sP T - -",
    "B007 4:4x3 C sP - sA G / W lA u lB - / C sP T - sA",
    "B008 4:8x1 C - sB G -",
    "B009 4:8x1 C - sB G lA",
    "B010 4:8x1 C - sB G lA / W - sD - -",
    "B011 4:8x1 C - sB G lA / W - sD - - / C lA - - -",
    "B012 4:8x1 C - sB G lA / W - sD - - / C lA sP - -",
    "B013 4:8x1 C - sB G lA / W - sD - - / C lA sP - sA",
    "B014 4:16x3 C sA T u G",
    "B015 4:16x3 C sA T u G / W - - sA -",
    "B016 4:16x3 C sA T u G / W - - sA sA",
    "B017 4:16x3 C sA T u G / W - - sA sA / W sB - - -",
    "B018 4:16x3 C sA T u G / W - - sA sA / W sB - lB -",
    "B019 4:16x3 C sA T u G / W - - sA sA / W sB - lB lA",
    "B020 4:16x3 C sA T u G / W - - sA sA / W sB - lB lA / C lA - - -",
    "B021 4:16x3 C sA T u G / W - - sA sA / W sB - lB lA / C lA - - u",
    "B022 4:4x3 W G - - -",
    "B023 4:4x3 W G sA - -",
    "B024 4:4x3 W G sA lA -",
    "B025 4:4x3 W G sA lA lB",
    "B026 4:4x3 W G sA lA lB / W u - - -",
    "B027 4:4x3 W G sA lA lB / W u - - u",
    "B028 4:4x3 W G sA lA lB / W u - - u / W - sA - -",
    "B029 4:4x3 W G sA lA lB / W u - - u / W - sA lB -",
    "B030 4:4x3 W G sA lA lB / W u - - u / W - sA lB sA",
    "B031 4:4x3 W G sA lA lB / W u - - u / W - sA lB sA / C u - - -",
    "B032 4:4x3 W G sA lA lB / W u - - u / W - sA lB sA / C u lA - -",
    "B033 4:4x3 W G sA lA lB / W u - - u / W - sA lB sA / C u lA - lB",
    "B034 4:16x2+6:16 W G T H -",
    "B035 4:16x2+6:16 W G T H lC",
    "B036 4:16x2+6:16 W G T H lC / W t - - -",
    "B037 4:16x2+6:16 W G T H lC / W t b - -",
    "B038 4:16x2+6:16 W G T H lC / W t b - b",
    "B039 4:16x2+6:16 W G T H lC / W t b - b / W sA - - -",
    "B040 4:16x2+6:16 W G T H lC / W t b - b / W sA u - -",
    "B041 4:16x2+6:16 W G T H lC / W t b - b / W sA u lB -",
    "B042 4:16x2+6:16 W G T H lC / W t b - b / W sA u lB lA",
    "B043 4:16x2+6:16 W G T H lC / W t b - b / W sA u lB lA / W sA - - -",
    "B044 4:16x2+6:16 W G T H lC / W t b - b / W sA u lB lA / W sA u - -",
    "B045 4:16x2+6:16 W G T H lC / W t b - b / W sA u lB lA / W sA u lG -",
    "B046 2:16x3+4:16x2 W - T - G / C lC lA b - / W H - - -",
    "B047 2:16x3+4:16x2 W - T - G / C lC lA b - / W H lB - -",
    "B048 2:16x3+4:16x2 W - T - G / C lC lA b - / W H lB T -",
    "B049 2:16x3+4:16x2 W - T - G / C lC lA b - / W H lB T lA",
    "B050 2:16x3+4:16x2 W - T - G / C lC lA b - / W H lB T lA / W lG - - -",
    "B051 2:16x3+4:16x2 W - T - G / C lC lA b - / W H lB T lA / W lG u - -",
    "B052 2:16x3+4:16x2 W - T - G / C lC lA b - / W H lB T lA / W lG u u -",
    "B053 4:16x2+6:63 C sB G sA lA / W H - - -",
    "B054 4:16x2+6:63 C sB G sA lA / W H u - -",
    "B055 4:16x2+6:63 C sB G sA lA / W H u sA -",
    "B056 4:16x2+6:63 C sB G sA lA / W H u sA lS",
    "B057 4:16x2+6:63 C sB G sA lA / W H u sA lS / W T - - -",
    "B058 4:16x2+6:63 C sB G sA lA / W H u sA lS / W T b - -",
    "B059 4:16x2+6:63 C sB G sA lA / W H u sA lS / W T b lA -",
    "B060 4:16x2+6:63 C sB G sA lA / W H u sA lS / W T b lA sS",
    "B061 4:16x2+6:63 C sB G sA lA / W H u sA lS / W T b lA sS / W - lB - -",
    "B062 4:16x2+6:63 C sB G sA lA / W H u sA lS / W T b lA sS / W - lB lA -",
    "B063 4:16x2+6:63 C sB G sA lA / W H u sA lS / W T b lA sS / W - lB lA T",
    "B064 2:16x4+4:16x2 C lA - G H",
    "B065 2:16x4+4:16x2 C lA - G H / C lA - - -",
    "B066 2:16x4+4:16x2 C lA - G H / C lA b - -",
    "B067 2:16x4+4:16x2 C lA - G H / C lA b lB -",
    "B068 2:16x4+4:16x2 C lA - G H / C lA b lB - / W sA - - -",
    "B069 2:16x4+4:16x2 C lA - G H / C lA b lB - / W sA lB - -",
    "B070 2:16x4+4:16x2 C lA - G H / C lA b lB - / W sA lB t -",
    "B071 2:16x4+4:16x2 C lA - G H / C lA b lB - / W sA lB t sA",
    "B072 2:16x4+4:16x2 C lA - G H / C lA b lB - / W sA lB t sA / C - lR - -",
    "B073 2:16x4+4:16x2 C lA - G H / C lA b lB - / W sA lB t sA / C - lR lR -",
    "B074 2:16x4+4:16x2 C lA - G H / C lA b lB - / W sA lB t sA / C - lR lR lA",
    "B075 2:16x4+4:16x1 C sA G lP lB / W H - - -",
    "B076 2:16x4+4:16x1 C sA G lP lB / W H - sA -",
    "B077 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG - - -",
    "B078 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG t - -",
    "B079 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG t lA -",
    "B080 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG t lA lB",
    "B081 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG t lA lB / C lA - - -",
    "B082 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG t lA lB / C lA b - -",
    "B083 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG t lA lB / C lA b sA -",
    "B084 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG t lA lB / C lA b sA lS",
    "B085 4:4x2 C - G - -",
    "B086 4:4x2 C - G b -",
    "B087 4:4x2 C - G b lA",
    "B088 4:4x2 C - G b lA / W lA - - -",
    "B089 4:4x2 C - G b lA / W lA u - -",
    "B090 4:4x2 C - G b lA / W lA u lP -",
    "B091 4:4x2 C - G b lA / W lA u lP sP",
    "B092 4:4x2 C - G b lA / W lA u lP sP / C u - - -",
    "B093 4:4x2 C - G b lA / W lA u lP sP / C u - b -",
    "B094 4:4x2 C - G b lA / W lA u lP sP / C u - b lB",
    "B095 4:4x2 C - G b lA / W lA u lP sP / C u - b lB / C - lB - -",
    "B096 4:4x2 C - G b lA / W lA u lP sP / C u - b lB / C - lB sB -",
    "B097 4:4x2 C - G b lA / W lA u lP sP / C u - b lB / C - lB sB - / C lR - - -",
    "B098 4:4x2 C - G b lA / W lA u lP sP / C u - b lB / C - lB sB - / C lR - - lA",
    "B099 4:16x3 C lA G - -",
    "B100 4:16x3 C lA G - T",
    "B101 4:16x3 C lA G - T / W lG - - -",
    "B102 4:16x3 C lA G - T / W lG - lA -",
    "B103 4:16x3 C lA G - T / W lG - lA - / W u - - -",
    "B104 4:16x3 C lA G - T / W lG - lA - / W u sB - -",
    "B105 4:16x3 C lA G - T / W lG - lA - / W u sB - lA",
    "B106 4:16x3 C lA G - T / W lG - lA - / W u sB - lA / C lG - - -",
    "B107 4:16x3 C lA G - T / W lG - lA - / W u sB - lA / C lG sA - -",
    "B108 4:16x3 C lA G - T / W lG - lA - / W u sB - lA / C lG sA - lA",
    "B109 4:16x3 C lA G - T / W lG - lA - / W u sB - lA / C lG sA - lA / W b - - -",
    "B110 4:16x3 C lA G - T / W lG - lA - / W u sB - lA / C lG sA - lA / W b - u -",
    "B111 4:16x3 C lA G - T / W lG - lA - / W u sB - lA / C lG sA - lA / W b - u lA",
    "B112 4:4x2 C sA lA G -",
    "B113 4:4x2 C sA lA G sA",
    "B114 4:4x2 C sA lA G sA / C lR - - -",
    "B115 4:4x2 C sA lA G sA / C lR sB - -",
    "B116 4:4x2 C sA lA G sA / C lR sB u -",
    "B117 4:4x2 C sA lA G sA / C lR sB u b",
    "B118 4:4x2 C sA lA G sA / C lR sB u b / W - lA - -",
    "B119 4:4x2 C sA lA G sA / C lR sB u b / W - lA sA -",
    "B120 4:4x2 C sA lA G sA / C lR sB u b / W - lA sA sA",
    "B121 4:4x2 C sA lA G sA / C lR sB u b / W - lA sA sA / C - sA - -",
    "B122 4:4x2 C sA lA G sA / C lR sB u b / W - lA sA sA / C - sA T -",
    "B123 4:4x2 C sA lA G sA / C lR sB u b / W - lA sA sA / C - sA T - / W - lB - -",
    "B124 4:4x2 C sA lA G sA / C lR sB u b / W - lA sA sA / C - sA T - / W - lB u -",
    "B125 2:16x3+4:16x2 C lA lA u - / W G T H -",
    "B126 2:16x3+4:16x2 C lA lA u - / W G T H - / W t - - -",
    "B127 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - -",
    "B128 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - lA",
    "B129 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - lA / C - - u -",
    "B130 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - lA / C - - u b",
    "B131 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - lA / C - - u b / W sA - - -",
    "B132 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - lA / C - - u b / W sA sD - -",
    "B133 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - lA / C - - u b / W sA sD - lR",
    "B134 2:16x3+4:16x1 C lA G - H",
    "B135 2:16x3+4:16x1 C lA G - H / C - sB - -",
    "B136 2:16x3+4:16x1 C lA G - H / C - sB t -",
    "B137 2:16x3+4:16x1 C lA G - H / C - sB t u",
    "B138 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP - - -",
    "B139 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA - -",
    "B140 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA sS -",
    "B141 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA sS u",
    "B142 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA sS u / W lD - - -",
    "B143 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA sS u / W lD lA - -",
    "B144 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA sS u / W lD lA sA -",
    "B145 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA sS u / W lD lA sA - / W sA - - -",
    "B146 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA sS u / W lD lA sA - / W sA - u -",
    "B147 4:16x1 W I b sA u / C G - - -",
    "B148 4:16x1 W I b sA u / C G u - -",
    "B149 4:16x1 W I b sA u / C G u lA -",
    "B150 4:16x1 W I b sA u / C G u lA lD",
    "B151 4:16x1 W I b sA u / C G u lA lD / W sA - - -",
    "B152 4:16x1 W I b sA u / C G u lA lD / W sA - b -",
    "B153 4:16x1 W I b sA u / C G u lA lD / W sA - b lB",
    "B154 4:16x1 W I b sA u / C G u lA lD / W sA - b lB / C u - - -",
    "B155 4:16x1 W I b sA u / C G u lA lD / W sA - b lB / C u - - - / W - lS - -",
    "B156 4:16x1 W I b sA u / C G u lA lD / W sA - b lB / C u - - - / W - lS - - / W T - - -",
    "B157 4:16x1 W I b sA u / C G u lA lD / W sA - b lB / C u - - - / W - lS - - / W T - - lA",
    "B158 4:8x2 W lA G - -",
    "B159 4:8x2 W lA G - - / W t - - -",
    "B160 4:8x2 W lA G - - / W t lA - -",
    "B161 4:8x2 W lA G - - / W t lA lA -",
    "B162 4:8x2 W lA G - - / W t lA lA - / W u - - -",
    "B163 4:8x2 W lA G - - / W t lA lA - / W u - - sA",
    "B164 4:8x2 W lA G - - / W t lA lA - / W u - - sA / C sB - - -",
    "B165 4:8x2 W lA G - - / W t lA lA - / W u - - sA / C sB - u -",
    "B166 4:8x2 W lA G - - / W t lA lA - / W u - - sA / C sB - u - / W sA - - -",
    "B167 4:8x2 W lA G - - / W t lA lA - / W u - - sA / C sB - u - / W sA lB - -",
    "B168 4:8x2 W lA G - - / W t lA lA - / W u - - sA / C sB - u - / W sA lB - - / C - - u -",
    "B169 4:8x2 W lA G - - / W t lA lA - / W u - - sA / C sB - u - / W sA lB - - / C - - u lA",
    "B170 4:16x2+6:63 W sA lA G lC / W T b sA H",
    "B171 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA - - -",
    "B172 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - -",
    "B173 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b",
    "B174 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b / W - sA - -",
    "B175 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b / W - sA - - / W lA - - -",
    "B176 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b / W - sA - - / W lA lG - -",
    "B177 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b / W - sA - - / W lA lG lG -",
    "B178 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b / W - sA - - / W lA lG lG - / C - sA - -",
    "B179 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b / W - sA - - / W lA lG lG - / C - sA sA -",
    "B180 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b / W - sA - - / W lA lG lG - / C - sA sA u",
    "B181 4:16x2+6:16 W G H - -",
    "B182 4:16x2+6:16 W G H - lR",
    "B183 4:16x2+6:16 W G H - lR / C lS - - -",
    "B184 4:16x2+6:16 W G H - lR / C lS - lA -",
    "B185 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - -",
    "B186 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b - - -",
    "B187 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u - -",
    "B188 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB -",
    "B189 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS",
    "B190 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u - - -",
    "B191 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b - -",
    "B192 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b lA -",
    "B193 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b lA - / C lA - - -",
    "B194 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b lA - / C lA lB - -",
    "B195 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b lA - / C lA lB lB -",
    "B196 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b lA - / C lA lB lB - / W lA - - -",
    "B197 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b lA - / C lA lB lB - / W lA u - -",
    "B198 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b lA - / C lA lB lB - / W lA u lB -",
    "B199 2:16x2+4:16x2 W lA - G H",
    "B200 2:16x2+4:16x2 W lA - G H / W b - - -",
    "B201 2:16x2+4:16x2 W lA - G H / W b sA - -",
    "B202 2:16x2+4:16x2 W lA - G H / W b sA u -",
    "B203 2:16x2+4:16x2 W lA - G H / W b sA u lA",
    "B204 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB - - -",
    "B205 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I - -",
    "B206 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u -",
    "B207 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b - -",
    "B208 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t -",
    "B209 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA - - -",
    "B210 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA - -",
    "B211 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA b -",
    "B212 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA b sB",
    "B213 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA b sB / W lA - - -",
    "B214 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA b sB / W lA lA - -",
    "B215 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA b sB / W lA lA - u",
    "B216 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA b sB / W lA lA - u / W sB - - -",
    "B217 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA b sB / W lA lA - u / W sB - sS -",
    "B218 2:16x4+4:16x2 C G - sA b / W lB - H -",
    "B219 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b - -",
    "B220 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS -",
    "B221 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T",
    "B222 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS - - -",
    "B223 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u - -",
    "B224 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB -",
    "B225 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB",
    "B226 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA - - -",
    "B227 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u - -",
    "B228 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u -",
    "B229 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u lA",
    "B230 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u lA / C lP - - -",
    "B231 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u lA / C lP lA - -",
    "B232 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u lA / C lP lA - - / C lC - - -",
    "B233 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u lA / C lP lA - - / C lC lG - -",
    "B234 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u lA / C lP lA - - / C lC lG sA -",
    "B235 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u lA / C lP lA - - / C lC lG sA sB",
    "B236 4:16x3 C lP G - -",
    "B237 4:16x3 C lP G sS -",
    "B238 4:16x3 C lP G sS u",
    "B239 4:16x3 C lP G sS u / W sD - - -",
    "B240 4:16x3 C lP G sS u / W sD lA - -",
    "B241 4:16x3 C lP G sS u / W sD lA lA -",
    "B242 4:16x3 C lP G sS u / W sD lA lA - / C T - - -",
    "B243 4:16x3 C lP G sS u / W sD lA lA - / C T sB - -",
    "B244 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB -",
    "B245 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC - - -",
    "B246 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - -",
    "B247 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA",
    "B248 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - - -",
    "B249 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA -",
    "B250 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA lS",
    "B251 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA lS / W - lB - -",
    "B252 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA lS / W - lB u -",
    "B253 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA lS / W - lB u - / W - - - - / W u - - -",
    "B254 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA lS / W - lB u - / W - - - - / W u - lA -",
    "B255 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA lS / W - lB u - / W - - - - / W u - lA sA",
    "B256 4:8x2 W lB sG lD u / C G - - -",
    "B257 4:8x2 W lB sG lD u / C G sA - -",
    "B258 4:8x2 W lB sG lD u / C G sA b -",
    "B259 4:8x2 W lB sG lD u / C G sA b - / W sD - - -",
    "B260 4:8x2 W lB sG lD u / C G sA b - / W sD lB - -",
    "B261 4:8x2 W lB sG lD u / C G sA b - / W sD lB u -",
    "B262 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T",
    "B263 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - -",
    "B264 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD",
    "B265 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC -",
    "B266 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b",
    "B267 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP - - -",
    "B268 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP lC - -",
    "B269 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP lC lA -",
    "B270 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP lC lA - / W lG - - -",
    "B271 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP lC lA - / W lG lA - -",
    "B272 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP lC lA - / W lG lA sS -",
    "B273 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP lC lA - / W lG lA sS - / C - lS - -",
    "B274 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP lC lA - / W lG lA sS - / C - lS - lA",
    "B275 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H -",
    "B276 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA",
    "B277 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u - -",
    "B278 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB -",
    "B279 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD - - -",
    "B280 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - -",
    "B281 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T - - -",
    "B282 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB - -",
    "B283 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB -",
    "B284 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB lB",
    "B285 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB lB / W lS - - -",
    "B286 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB lB / W lS sA - -",
    "B287 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB lB / W lS sA lB -",
    "B288 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB lB / W lS sA lB - / W lA - - -",
    "B289 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB lB / W lS sA lB - / W lA lA - -",
    "B290 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB lB / W lS sA lB - / W lA lA - lA",
    "B291 4:16x2+6:63 W - G sP sA / W lA lA - H",
    "B292 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB - -",
    "B293 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T -",
    "B294 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB",
    "B295 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA - - -",
    "B296 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA - -",
    "B297 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP -",
    "B298 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA - - -",
    "B299 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB - -",
    "B300 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA -",
    "B301 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB",
    "B302 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - -",
    "B303 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - sD",
    "B304 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - sD / W - lG - -",
    "B305 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - sD / W - lG sB -",
    "B306 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - sD / W - lG sB sB",
    "B307 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - sD / W - lG sB sB / W - u - -",
    "B308 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - sD / W - lG sB sB / W - u sB -",
    "B309 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - sD / W - lG sB sB / W - u sB sG",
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
    printf("\nbus/bus-cutspu\n");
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
    printf("\nbus/bus-cutspu: Done.\n");
    for (;;) VSync(0);
}
