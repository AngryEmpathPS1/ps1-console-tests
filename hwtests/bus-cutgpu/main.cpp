/*
 * bus/bus-cutgpu - dense code beside one channel: GPU blocks, bursts, chopped, an OTC, the MDEC, cut off behind every word (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. The first ladders (bus-cutlist, bus-cutmdec) gave four rules in a day: a block cut behind each word shows the word at which console and rules part (experiments/bus-model/v6).
 * WHAT. bus/bus-cutgpu' harness and output, other blocks: 671 cuts of 44 blocks of judge day's and bus-true's that the rules still get wrong (experiments/clockmap/dmaerr/mkcut2.js). The words are as in hwtests/bus-blocks/main.cpp.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-cutgpu --quiet=6000`.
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
    "B001 2:8x6 W - - G -",
    "B002 2:8x6 W - - G - / C lB - - -",
    "B003 2:8x6 W - - G - / C lB - lA -",
    "B004 2:8x6 W - - G - / C lB - lA sA",
    "B005 2:8x6 W - - G - / C lB - lA sA / C lA - - -",
    "B006 2:8x6 W - - G - / C lB - lA sA / C lA u - -",
    "B007 2:8x6 W - - G - / C lB - lA sA / C lA u u -",
    "B008 2:8x6 W - - G - / C lB - lA sA / C lA u u sA",
    "B009 2b:200 W - sA - G",
    "B010 2b:200 W - sA - G / W lB - - -",
    "B011 2b:200 W - sA - G / W lB lS - -",
    "B012 2b:200 W - sA - G / W lB lS - - / W T - - -",
    "B013 2b:200 W - sA - G / W lB lS - - / W T - lA -",
    "B014 0:32x1 C - G - -",
    "B015 0:32x1 C - G lS -",
    "B016 0:32x1 C - G lS sA",
    "B017 0:32x1 C - G lS sA / C sB - - -",
    "B018 0:32x1 C - G lS sA / C sB - lA -",
    "B019 0:32x1 C - G lS sA / C sB - lA lA",
    "B020 2:16x5 W G - - -",
    "B021 2:16x5 W G - sB -",
    "B022 2:16x5 W G - sB sA",
    "B023 2:16x5 W G - sB sA / W T - - -",
    "B024 2:16x5 W G - sB sA / W T - T -",
    "B025 2:16x5 W G - sB sA / W T - T sP",
    "B026 2:16x5 W G - sB sA / W T - T sP / C b - - -",
    "B027 2:16x5 W G - sB sA / W T - T sP / C b lG - -",
    "B028 2:16x5 W G - sB sA / W T - T sP / C b lG lB -",
    "B029 2:4x3 W - lA lB lA / C G - - -",
    "B030 2:4x3 W - lA lB lA / C G lA - -",
    "B031 2:4x3 W - lA lB lA / C G lA sA -",
    "B032 2:4x3 W - lA lB lA / C G lA sA - / C sB - - -",
    "B033 2:4x3 W - lA lB lA / C G lA sA - / C sB t - -",
    "B034 2:4x3 W - lA lB lA / C G lA sA - / C sB t sA -",
    "B035 2:16x3 W lA sA lA G",
    "B036 2:16x3 W lA sA lA G / C u - - -",
    "B037 2:16x3 W lA sA lA G / C u lA - -",
    "B038 2:16x3 W lA sA lA G / C u lA - lA",
    "B039 2:16x3 W lA sA lA G / C u lA - lA / W lB - - -",
    "B040 2:16x3 W lA sA lA G / C u lA - lA / W lB sD - -",
    "B041 2:16x3 W lA sA lA G / C u lA - lA / W lB sD lA -",
    "B042 2:16x3 W lA sA lA G / C u lA - lA / W lB sD lA lA",
    "B043 2c:1,6,64 C sP lR G -",
    "B044 2c:1,6,64 C sP lR G lS",
    "B045 2c:1,6,64 C sP lR G lS / W - - lA -",
    "B046 2c:1,6,64 C sP lR G lS / W - - lA lG",
    "B047 2c:1,6,64 C sP lR G lS / W - - lA lG / C - lA - -",
    "B048 2c:1,6,64 C sP lR G lS / W - - lA lG / C - lA - I",
    "B049 2:16x6 W G - - -",
    "B050 2:16x6 W G - lB -",
    "B051 2:16x6 W G - lB sA",
    "B052 2:16x6 W G - lB sA / C lA - - -",
    "B053 2:16x6 W G - lB sA / C lA - - lA",
    "B054 2:16x6 W G - lB sA / C lA - - lA / W - - - sB",
    "B055 2:16x6 W G - lB sA / C lA - - lA / W - - - sB / W lB - - -",
    "B056 2:16x6 W G - lB sA / C lA - - lA / W - - - sB / W lB - u -",
    "B057 2:16x6 W G - lB sA / C lA - - lA / W - - - sB / W lB - u T",
    "B058 2:4x2 W - - lR lR / W G - - -",
    "B059 2:4x2 W - - lR lR / W G u - -",
    "B060 2:4x2 W - - lR lR / W G u lA -",
    "B061 2:4x2 W - - lR lR / W G u lA lA",
    "B062 2:4x2 W - - lR lR / W G u lA lA / W sB - - -",
    "B063 2:4x2 W - - lR lR / W G u lA lA / W sB u - -",
    "B064 2:4x2 W - - lR lR / W G u lA lA / W sB u - u",
    "B065 2:4x2 W - - lR lR / W G u lA lA / W sB u - u / W - T - -",
    "B066 2:4x2 W - - lR lR / W G u lA lA / W sB u - u / W - T lB -",
    "B067 2:4x2 W - - lR lR / W G u lA lA / W sB u - u / W - T lB lS",
    "B068 2b:16 W lS sB sA b / W G - - -",
    "B069 2b:16 W lS sB sA b / W G - - - / W lA - - -",
    "B070 2b:16 W lS sB sA b / W G - - - / W lA u - -",
    "B071 2b:16 W lS sB sA b / W G - - - / W lA u T -",
    "B072 2b:16 W lS sB sA b / W G - - - / W lA u T lA",
    "B073 2b:16 W lS sB sA b / W G - - - / W lA u T lA / W lA - - -",
    "B074 2b:16 W lS sB sA b / W G - - - / W lA u T lA / W lA lA - -",
    "B075 2b:16 W lS sB sA b / W G - - - / W lA u T lA / W lA lA lG -",
    "B076 2b:200 C I - sA sA / W G - - -",
    "B077 2b:200 C I - sA sA / W G lA - -",
    "B078 2b:200 C I - sA sA / W G lA - u",
    "B079 2b:200 C I - sA sA / W G lA - u / W lA - - -",
    "B080 2b:200 C I - sA sA / W G lA - u / W lA u - -",
    "B081 2b:200 C I - sA sA / W G lA - u / W lA u sP -",
    "B082 2b:200 C I - sA sA / W G lA - u / W lA u sP sB",
    "B083 2b:200 C I - sA sA / W G lA - u / W lA u sP sB / W - - sA -",
    "B084 2b:200 C I - sA sA / W G lA - u / W lA u sP sB / W - - sA T",
    "B085 2:4x2 C - lA lA - / W G - - -",
    "B086 2:4x2 C - lA lA - / W G - lA -",
    "B087 2:4x2 C - lA lA - / W G - lA sB",
    "B088 2:4x2 C - lA lA - / W G - lA sB / C u - - -",
    "B089 2:4x2 C - lA lA - / W G - lA sB / C u t - -",
    "B090 2:4x2 C - lA lA - / W G - lA sB / C u t sA -",
    "B091 2:4x2 C - lA lA - / W G - lA sB / C u t sA lA",
    "B092 2:4x2 C - lA lA - / W G - lA sB / C u t sA lA / W - lA - -",
    "B093 2:4x2 C - lA lA - / W G - lA sB / C u t sA lA / W - lA - u",
    "B094 2:4x2 C - lA lA - / W G - lA sB / C u t sA lA / W - lA - u / W sB - - -",
    "B095 2:4x2 C - lA lA - / W G - lA sB / C u t sA lA / W - lA - u / W sB b - -",
    "B096 2:4x2 C - lA lA - / W G - lA sB / C u t sA lA / W - lA - u / W sB b I -",
    "B097 0:32x1 C G - - -",
    "B098 0:32x1 C G - b -",
    "B099 0:32x1 C G - b lA",
    "B100 0:32x1 C G - b lA / C - - - - / C - - lA -",
    "B101 0:32x1 C G - b lA / C - - - - / C - - lA sA",
    "B102 0:32x1 C G - b lA / C - - - - / C - - lA sA / C u - - -",
    "B103 0:32x1 C G - b lA / C - - - - / C - - lA sA / C u sA - -",
    "B104 0:32x1 C G - b lA / C - - - - / C - - lA sA / C u sA lP -",
    "B105 0:32x1 C G - b lA / C - - - - / C - - lA sA / C u sA lP lA",
    "B106 0:32x1 C G - b lA / C - - - - / C - - lA sA / C u sA lP lA / C - - sA -",
    "B107 0:32x1 C G - b lA / C - - - - / C - - lA sA / C u sA lP lA / C - - sA sA",
    "B108 2:16x3 W lB G - -",
    "B109 2:16x3 W lB G lG -",
    "B110 2:16x3 W lB G lG lC",
    "B111 2:16x3 W lB G lG lC / W - T - -",
    "B112 2:16x3 W lB G lG lC / W - T lG -",
    "B113 2:16x3 W lB G lG lC / W - T lG sD",
    "B114 2:16x3 W lB G lG lC / W - T lG sD / C - - - - / W - lA - -",
    "B115 2:16x3 W lB G lG lC / W - T lG sD / C - - - - / W - lA u -",
    "B116 2:16x3 W lB G lG lC / W - T lG sD / C - - - - / W - lA u - / W b - - -",
    "B117 2:16x3 W lB G lG lC / W - T lG sD / C - - - - / W - lA u - / W b lA - -",
    "B118 2:16x3 W lB G lG lC / W - T lG sD / C - - - - / W - lA u - / W b lA lB -",
    "B119 2:16x3 W lB G lG lC / W - T lG sD / C - - - - / W - lA u - / W b lA lB u",
    "B120 6:200 W lA sA G -",
    "B121 6:200 W lA sA G - / W lC - - -",
    "B122 6:200 W lA sA G - / W lC - - b",
    "B123 6:200 W lA sA G - / W lC - - b / W t - - -",
    "B124 6:200 W lA sA G - / W lC - - b / W t lA - -",
    "B125 6:200 W lA sA G - / W lC - - b / W t lA u -",
    "B126 6:200 W lA sA G - / W lC - - b / W t lA u - / C - - sA -",
    "B127 6:200 W lA sA G - / W lC - - b / W t lA u - / C - - sA sB",
    "B128 6:200 W lA sA G - / W lC - - b / W t lA u - / C - - sA sB / C u - - -",
    "B129 6:200 W lA sA G - / W lC - - b / W t lA u - / C - - sA sB / C u sB - -",
    "B130 6:200 W lA sA G - / W lC - - b / W t lA u - / C - - sA sB / C u sB sP -",
    "B131 6:200 W lA sA G - / W lC - - b / W t lA u - / C - - sA sB / C u sB sP lA",
    "B132 2:4x5 W lA - lA G",
    "B133 2:4x5 W lA - lA G / W lA - - -",
    "B134 2:4x5 W lA - lA G / W lA T - -",
    "B135 2:4x5 W lA - lA G / W lA T lA -",
    "B136 2:4x5 W lA - lA G / W lA T lA sA",
    "B137 2:4x5 W lA - lA G / W lA T lA sA / W sA - - -",
    "B138 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - -",
    "B139 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t",
    "B140 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t / W u - - -",
    "B141 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t / W u sA - -",
    "B142 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t / W u sA b -",
    "B143 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t / W u sA b lS",
    "B144 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t / W u sA b lS / W sA - - -",
    "B145 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t / W u sA b lS / W sA - I -",
    "B146 0:32x1 C lA - b lA / C G - - -",
    "B147 0:32x1 C lA - b lA / C G u - -",
    "B148 0:32x1 C lA - b lA / C G u lS -",
    "B149 0:32x1 C lA - b lA / C G u lS lS",
    "B150 0:32x1 C lA - b lA / C G u lS lS / C - - b -",
    "B151 0:32x1 C lA - b lA / C G u lS lS / C - - b sA",
    "B152 0:32x1 C lA - b lA / C G u lS lS / C - - b sA / W - lD - -",
    "B153 0:32x1 C lA - b lA / C G u lS lS / C - - b sA / W - lD lG -",
    "B154 0:32x1 C lA - b lA / C G u lS lS / C - - b sA / W - lD lG lG",
    "B155 0:32x1 C lA - b lA / C G u lS lS / C - - b sA / W - lD lG lG / C lA - - -",
    "B156 0:32x1 C lA - b lA / C G u lS lS / C - - b sA / W - lD lG lG / C lA b - -",
    "B157 0:32x1 C lA - b lA / C G u lS lS / C - - b sA / W - lD lG lG / C lA b lA -",
    "B158 0:32x1 C lA - b lA / C G u lS lS / C - - b sA / W - lD lG lG / C lA b lA T",
    "B159 6:200 W sA G - -",
    "B160 6:200 W sA G lA -",
    "B161 6:200 W sA G lA - / W sD - - -",
    "B162 6:200 W sA G lA - / W sD sA - -",
    "B163 6:200 W sA G lA - / W sD sA lA -",
    "B164 6:200 W sA G lA - / W sD sA lA lA",
    "B165 6:200 W sA G lA - / W sD sA lA lA / W u - - -",
    "B166 6:200 W sA G lA - / W sD sA lA lA / W u - lA -",
    "B167 6:200 W sA G lA - / W sD sA lA lA / W u - lA - / W u - - -",
    "B168 6:200 W sA G lA - / W sD sA lA lA / W u - lA - / W u sA - -",
    "B169 6:200 W sA G lA - / W sD sA lA lA / W u - lA - / W u sA T -",
    "B170 6:200 W sA G lA - / W sD sA lA lA / W u - lA - / W u sA T lB",
    "B171 6:200 W sA G lA - / W sD sA lA lA / W u - lA - / W u sA T lB / C lA - - -",
    "B172 6:200 W sA G lA - / W sD sA lA lA / W u - lA - / W u sA T lB / C lA - - lA",
    "B173 2:16x5 C sB G - -",
    "B174 2:16x5 C sB G sP -",
    "B175 2:16x5 C sB G sP lA",
    "B176 2:16x5 C sB G sP lA / C lA - - -",
    "B177 2:16x5 C sB G sP lA / C lA - sB -",
    "B178 2:16x5 C sB G sP lA / C lA - sB lS",
    "B179 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - -",
    "B180 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - sP",
    "B181 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - sP / W lA - - -",
    "B182 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - sP / W lA - T -",
    "B183 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - sP / W lA - T lD",
    "B184 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - sP / W lA - T lD / C - lA - -",
    "B185 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - sP / W lA - T lD / C - lA lG -",
    "B186 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - sP / W lA - T lD / C - lA lG T",
    "B187 2b:100 W sA G - -",
    "B188 2b:100 W sA G lA -",
    "B189 2b:100 W sA G lA b",
    "B190 2b:100 W sA G lA b / W lA - - -",
    "B191 2b:100 W sA G lA b / W lA sA - -",
    "B192 2b:100 W sA G lA b / W lA sA lS -",
    "B193 2b:100 W sA G lA b / W lA sA lS lA",
    "B194 2b:100 W sA G lA b / W lA sA lS lA / C u - - -",
    "B195 2b:100 W sA G lA b / W lA sA lS lA / C u - sB -",
    "B196 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA",
    "B197 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA / W sB - - -",
    "B198 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA / W sB b - -",
    "B199 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA / W sB b - u",
    "B200 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA / W sB b - u / W sB - - -",
    "B201 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA / W sB b - u / W sB lA - -",
    "B202 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA / W sB b - u / W sB lA - lA",
    "B203 2:16x4 C - lA sA lB / W G - - -",
    "B204 2:16x4 C - lA sA lB / W G lB - -",
    "B205 2:16x4 C - lA sA lB / W G lB lA -",
    "B206 2:16x4 C - lA sA lB / W G lB lA sA",
    "B207 2:16x4 C - lA sA lB / W G lB lA sA / W u - - -",
    "B208 2:16x4 C - lA sA lB / W G lB lA sA / W u sA - -",
    "B209 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA -",
    "B210 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD",
    "B211 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD / W lS - - -",
    "B212 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD / W lS I - -",
    "B213 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD / W lS I sB -",
    "B214 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD / W lS I sB lB",
    "B215 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD / W lS I sB lB / C sS - - -",
    "B216 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD / W lS I sB lB / C sS sA - -",
    "B217 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD / W lS I sB lB / C sS sA sA -",
    "B218 1:32x1 W sA sB G -",
    "B219 1:32x1 W sA sB G - / W - lB - -",
    "B220 1:32x1 W sA sB G - / W - lB - sA",
    "B221 1:32x1 W sA sB G - / W - lB - sA / W - sG - -",
    "B222 1:32x1 W sA sB G - / W - lB - sA / W - sG lA -",
    "B223 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA - - -",
    "B224 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - -",
    "B225 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - lA",
    "B226 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - lA / W sA - - -",
    "B227 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - lA / W sA lA - -",
    "B228 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - lA / W sA lA u -",
    "B229 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - lA / W sA lA u - / C u - - -",
    "B230 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - lA / W sA lA u - / C u lA - -",
    "B231 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - lA / W sA lA u - / C u lA sA -",
    "B232 0:32x1 W lA - sA lA / W G - - -",
    "B233 0:32x1 W lA - sA lA / W G lS - -",
    "B234 0:32x1 W lA - sA lA / W G lS lS -",
    "B235 0:32x1 W lA - sA lA / W G lS lS sB",
    "B236 0:32x1 W lA - sA lA / W G lS lS sB / C sA - - -",
    "B237 0:32x1 W lA - sA lA / W G lS lS sB / C sA I - -",
    "B238 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB -",
    "B239 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b",
    "B240 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD - - -",
    "B241 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - -",
    "B242 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - sB",
    "B243 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - sB / C I - - -",
    "B244 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - sB / C I - T -",
    "B245 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - sB / C I - T sA",
    "B246 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - sB / C I - T sA / C lG - - -",
    "B247 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - sB / C I - T sA / C lG sB - -",
    "B248 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - sB / C I - T sA / C lG sB T -",
    "B249 1:32x1 W G - - -",
    "B250 1:32x1 W G b - -",
    "B251 1:32x1 W G b lA -",
    "B252 1:32x1 W G b lA lD",
    "B253 1:32x1 W G b lA lD / W sB - - -",
    "B254 1:32x1 W G b lA lD / W sB lA - -",
    "B255 1:32x1 W G b lA lD / W sB lA - t",
    "B256 1:32x1 W G b lA lD / W sB lA - t / W lA - - -",
    "B257 1:32x1 W G b lA lD / W sB lA - t / W lA lG - -",
    "B258 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA -",
    "B259 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG",
    "B260 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T",
    "B261 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T / W lA - - -",
    "B262 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T / W lA lC - -",
    "B263 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T / W lA lC lR -",
    "B264 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T / W lA lC lR sP",
    "B265 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T / W lA lC lR sP / W lR - - -",
    "B266 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T / W lA lC lR sP / W lR - T -",
    "B267 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T / W lA lC lR sP / W lR - T sA",
    "B268 2c:0,5,16 C - lS G -",
    "B269 2c:0,5,16 C - lS G sB",
    "B270 2c:0,5,16 C - lS G sB / W - lA - -",
    "B271 2c:0,5,16 C - lS G sB / W - lA - sA",
    "B272 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - - -",
    "B273 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA -",
    "B274 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T",
    "B275 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T / W - sA - -",
    "B276 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T / W - sA u -",
    "B277 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T / W - sA u - / W sA - - -",
    "B278 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T / W - sA u - / W sA sA - -",
    "B279 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T / W - sA u - / W sA sA t -",
    "B280 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T / W - sA u - / W sA sA t - / W - sP - -",
    "B281 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T / W - sA u - / W sA sA t - / W - sP lA -",
    "B282 2:8x4 C sB lS G -",
    "B283 2:8x4 C sB lS G lA",
    "B284 2:8x4 C sB lS G lA / W - lB - -",
    "B285 2:8x4 C sB lS G lA / W - lB lA -",
    "B286 2:8x4 C sB lS G lA / W - lB lA T",
    "B287 2:8x4 C sB lS G lA / W - lB lA T / W lA - - -",
    "B288 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - -",
    "B289 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP",
    "B290 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b -",
    "B291 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u",
    "B292 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA -",
    "B293 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA lB",
    "B294 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA lB / C T - - -",
    "B295 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA lB / C T lA - -",
    "B296 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA lB / C T lA - lG",
    "B297 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA lB / C T lA - lG / W sA - - -",
    "B298 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA lB / C T lA - lG / W sA u - -",
    "B299 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA lB / C T lA - lG / W sA u t -",
    "B300 1:32x1 W G lA - -",
    "B301 1:32x1 W G lA lA -",
    "B302 1:32x1 W G lA lA sA",
    "B303 1:32x1 W G lA lA sA / C - - sG -",
    "B304 1:32x1 W G lA lA sA / C - - sG lA",
    "B305 1:32x1 W G lA lA sA / C - - sG lA / C sA - - -",
    "B306 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA -",
    "B307 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA",
    "B308 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA",
    "B309 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u -",
    "B310 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b",
    "B311 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP - - -",
    "B312 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP sB - -",
    "B313 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP sB lP -",
    "B314 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP sB lP T",
    "B315 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP sB lP T / W T - - -",
    "B316 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP sB lP T / W T sS - -",
    "B317 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP sB lP T / W T sS T -",
    "B318 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP sB lP T / W T sS T lP",
    "B319 2b:100 W lA T b G",
    "B320 2b:100 W lA T b G / W lA - - -",
    "B321 2b:100 W lA T b G / W lA lG - -",
    "B322 2b:100 W lA T b G / W lA lG lA -",
    "B323 2b:100 W lA T b G / W lA lG lA lS",
    "B324 2b:100 W lA T b G / W lA lG lA lS / C - sB - -",
    "B325 2b:100 W lA T b G / W lA lG lA lS / C - sB sB -",
    "B326 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T",
    "B327 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB - - -",
    "B328 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - -",
    "B329 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA",
    "B330 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD - - -",
    "B331 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD sB - -",
    "B332 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD sB - - / C b - - -",
    "B333 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD sB - - / C b - sA -",
    "B334 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD sB - - / C b - sA lR",
    "B335 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD sB - - / C b - sA lR / W - lR - -",
    "B336 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD sB - - / C b - sA lR / W - lR lA -",
    "B337 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD sB - - / C b - sA lR / W - lR lA u",
    "B338 0:32x1 W - sA G -",
    "B339 0:32x1 W - sA G - / W lB - - -",
    "B340 0:32x1 W - sA G - / W lB - u -",
    "B341 0:32x1 W - sA G - / W lB - u sB",
    "B342 0:32x1 W - sA G - / W lB - u sB / W lP - - -",
    "B343 0:32x1 W - sA G - / W lB - u sB / W lP u - -",
    "B344 0:32x1 W - sA G - / W lB - u sB / W lP u lA -",
    "B345 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD",
    "B346 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u - - -",
    "B347 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b - -",
    "B348 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA -",
    "B349 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB",
    "B350 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA - -",
    "B351 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB -",
    "B352 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB sA",
    "B353 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB sA / W sA - - -",
    "B354 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB sA / W sA b - -",
    "B355 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB sA / W sA b lA -",
    "B356 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB sA / W sA b lA sB",
    "B357 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB sA / W sA b lA sB / C - sB - -",
    "B358 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB sA / W sA b lA sB / C - sB sA -",
    "B359 2:8x5 C - G - -",
    "B360 2:8x5 C - G - lD",
    "B361 2:8x5 C - G - lD / W lA - - -",
    "B362 2:8x5 C - G - lD / W lA lG - -",
    "B363 2:8x5 C - G - lD / W lA lG t -",
    "B364 2:8x5 C - G - lD / W lA lG t sA",
    "B365 2:8x5 C - G - lD / W lA lG t sA / C lB - - -",
    "B366 2:8x5 C - G - lD / W lA lG t sA / C lB sB - -",
    "B367 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD",
    "B368 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD - - -",
    "B369 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - -",
    "B370 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t",
    "B371 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA - - -",
    "B372 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB - -",
    "B373 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB -",
    "B374 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA - - -",
    "B375 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA lA - -",
    "B376 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA lA b -",
    "B377 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA lA b lB",
    "B378 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA lA b lB / C T - - -",
    "B379 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA lA b lB / C T lA - -",
    "B380 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA lA b lB / C T lA lA -",
    "B381 2:4x4 C lA - lB G",
    "B382 2:4x4 C lA - lB G / W sA - - -",
    "B383 2:4x4 C lA - lB G / W sA lA - -",
    "B384 2:4x4 C lA - lB G / W sA lA - - / W sB - - -",
    "B385 2:4x4 C lA - lB G / W sA lA - - / W sB lR - -",
    "B386 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS -",
    "B387 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - - -",
    "B388 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA -",
    "B389 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB - -",
    "B390 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS -",
    "B391 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB",
    "B392 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA - - -",
    "B393 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA lA - -",
    "B394 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA lA sA -",
    "B395 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA lA sA t",
    "B396 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA lA sA t / W sA - - -",
    "B397 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA lA sA t / W sA lB - -",
    "B398 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA lA sA t / W sA lB lA -",
    "B399 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA lA sA t / W sA lB lA lA",
    "B400 0:32x1 W - sA lA G",
    "B401 0:32x1 W - sA lA G / W - sP - -",
    "B402 0:32x1 W - sA lA G / W - sP - - / W lA - - -",
    "B403 0:32x1 W - sA lA G / W - sP - - / W lA T - -",
    "B404 0:32x1 W - sA lA G / W - sP - - / W lA T lA -",
    "B405 0:32x1 W - sA lA G / W - sP - - / W lA T lA I",
    "B406 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u - - -",
    "B407 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I - -",
    "B408 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u -",
    "B409 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - -",
    "B410 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA",
    "B411 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB - - -",
    "B412 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB b - -",
    "B413 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB b u -",
    "B414 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB b u sA",
    "B415 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB b u sA / C lA - - -",
    "B416 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB b u sA / C lA lA - -",
    "B417 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB b u sA / C lA lA - - / W - sP - -",
    "B418 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB b u sA / C lA lA - - / W - sP - u",
    "B419 2:16x4 C G - - -",
    "B420 2:16x4 C G - lB -",
    "B421 2:16x4 C G - lB sA",
    "B422 2:16x4 C G - lB sA / W T - - -",
    "B423 2:16x4 C G - lB sA / W T u - -",
    "B424 2:16x4 C G - lB sA / W T u - sA",
    "B425 2:16x4 C G - lB sA / W T u - sA / W lB - - -",
    "B426 2:16x4 C G - lB sA / W T u - sA / W lB sA - -",
    "B427 2:16x4 C G - lB sA / W T u - sA / W lB sA sA -",
    "B428 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t - - -",
    "B429 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS - -",
    "B430 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS b -",
    "B431 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS b - / C - - sS -",
    "B432 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS b - / C - - sS lP",
    "B433 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS b - / C - - sS lP / C - - u -",
    "B434 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS b - / C - - sS lP / C - - u sA",
    "B435 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS b - / C - - sS lP / C - - u sA / C lB - - -",
    "B436 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS b - / C - - sS lP / C - - u sA / C lB - - - / W lA - - -",
    "B437 1:32x1 C - G - -",
    "B438 1:32x1 C - G lA -",
    "B439 1:32x1 C - G lA b",
    "B440 1:32x1 C - G lA b / W - T - -",
    "B441 1:32x1 C - G lA b / W - T - sG",
    "B442 1:32x1 C - G lA b / W - T - sG / C - - t -",
    "B443 1:32x1 C - G lA b / W - T - sG / C - - t t",
    "B444 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR -",
    "B445 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA",
    "B446 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA - - -",
    "B447 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB - -",
    "B448 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS -",
    "B449 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA",
    "B450 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t - - -",
    "B451 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t lS - -",
    "B452 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t lS sA -",
    "B453 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t lS sA sA",
    "B454 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t lS sA sA / W lA - - -",
    "B455 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t lS sA sA / W lA - - - / W - b - -",
    "B456 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t lS sA sA / W lA - - - / W - b u -",
    "B457 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t lS sA sA / W lA - - - / W - b u lB",
    "B458 2:4x1 W - G - -",
    "B459 2:4x1 W - G - - / C lA - - -",
    "B460 2:4x1 W - G - - / C lA - T -",
    "B461 2:4x1 W - G - - / C lA - T sB",
    "B462 2:4x1 W - G - - / C lA - T sB / C sA - - -",
    "B463 2:4x1 W - G - - / C lA - T sB / C sA b - -",
    "B464 2:4x1 W - G - - / C lA - T sB / C sA b - lS",
    "B465 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS - - -",
    "B466 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - -",
    "B467 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u",
    "B468 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - -",
    "B469 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - - / C sA - - -",
    "B470 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - - / C sA - sB -",
    "B471 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - - / C sA - sB - / C sB - - -",
    "B472 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - - / C sA - sB - / C sB lA - -",
    "B473 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - - / C sA - sB - / C sB lA - - / W - lA - -",
    "B474 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - - / C sA - sB - / C sB lA - - / W - lA lB -",
    "B475 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - - / C sA - sB - / C sB lA - - / W - lA lB sA",
    "B476 2:8x6 C sP lC lS G",
    "B477 2:8x6 C sP lC lS G / W - b - -",
    "B478 2:8x6 C sP lC lS G / W - b - lG",
    "B479 2:8x6 C sP lC lS G / W - b - lG / W - lD - -",
    "B480 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA - - -",
    "B481 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA - -",
    "B482 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u -",
    "B483 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP",
    "B484 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - -",
    "B485 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b - - -",
    "B486 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS - -",
    "B487 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u -",
    "B488 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA",
    "B489 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA / W t - - -",
    "B490 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA / W t b - -",
    "B491 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA / W t b lA -",
    "B492 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA / W t b lA sA",
    "B493 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA / W t b lA sA / W t - - -",
    "B494 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA / W t b lA sA / W t - u -",
    "B495 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA / W t b lA sA / W t - u lA",
    "B496 6:100 C - sA lA sB / C G - - -",
    "B497 6:100 C - sA lA sB / C G - u -",
    "B498 6:100 C - sA lA sB / C G - u lB",
    "B499 6:100 C - sA lA sB / C G - u lB / W - sA - -",
    "B500 6:100 C - sA lA sB / C G - u lB / W - sA lG -",
    "B501 6:100 C - sA lA sB / C G - u lB / W - sA lG b",
    "B502 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB -",
    "B503 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b",
    "B504 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB - - -",
    "B505 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I - -",
    "B506 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP -",
    "B507 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b",
    "B508 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b / C - sP - -",
    "B509 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b / C - sP - - / W - lB - -",
    "B510 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b / C - sP - - / W - lB lR -",
    "B511 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b / C - sP - - / W - lB lR sA",
    "B512 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b / C - sP - - / W - lB lR sA / C b - - -",
    "B513 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b / C - sP - - / W - lB lR sA / C b u - -",
    "B514 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b / C - sP - - / W - lB lR sA / C b u - sA",
    "B515 2:16x5 W lA lA - sB / W G - - -",
    "B516 2:16x5 W lA lA - sB / W G b - -",
    "B517 2:16x5 W lA lA - sB / W G b lA -",
    "B518 2:16x5 W lA lA - sB / W G b lA lB",
    "B519 2:16x5 W lA lA - sB / W G b lA lB / W u - - -",
    "B520 2:16x5 W lA lA - sB / W G b lA lB / W u u - -",
    "B521 2:16x5 W lA lA - sB / W G b lA lB / W u u lA -",
    "B522 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b",
    "B523 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - - -",
    "B524 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA -",
    "B525 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS",
    "B526 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS / C lB - - -",
    "B527 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS / C lB - lA -",
    "B528 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS / C lB - lA u",
    "B529 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS / C lB - lA u / W lA - - -",
    "B530 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS / C lB - lA u / W lA - - sS",
    "B531 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS / C lB - lA u / W lA - - sS / W b - - -",
    "B532 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS / C lB - lA u / W lA - - sS / W b - - lA",
    "B533 6:63 W - lA G -",
    "B534 6:63 W - lA G lA",
    "B535 6:63 W - lA G lA / W sA - - -",
    "B536 6:63 W - lA G lA / W sA lB - -",
    "B537 6:63 W - lA G lA / W sA lB lA -",
    "B538 6:63 W - lA G lA / W sA lB lA - / W u - - -",
    "B539 6:63 W - lA G lA / W sA lB lA - / W u - lA -",
    "B540 6:63 W - lA G lA / W sA lB lA - / W u - lA sB",
    "B541 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB - - -",
    "B542 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - -",
    "B543 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T",
    "B544 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - - -",
    "B545 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t -",
    "B546 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA",
    "B547 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA - - -",
    "B548 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T - -",
    "B549 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T lS -",
    "B550 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T lS lB",
    "B551 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T lS lB / W T - - -",
    "B552 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T lS lB / W T lA - -",
    "B553 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T lS lB / W T lA - sA",
    "B554 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T lS lB / W T lA - sA / W lB - - -",
    "B555 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T lS lB / W T lA - sA / W lB - - u",
    "B556 2:16x3 W G - - -",
    "B557 2:16x3 W G sA - -",
    "B558 2:16x3 W G sA t -",
    "B559 2:16x3 W G sA t - / W lA - - -",
    "B560 2:16x3 W G sA t - / W lA lB - -",
    "B561 2:16x3 W G sA t - / W lA lB sA -",
    "B562 2:16x3 W G sA t - / W lA lB sA - / C lG - - -",
    "B563 2:16x3 W G sA t - / W lA lB sA - / C lG sA - -",
    "B564 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA -",
    "B565 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA - - -",
    "B566 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - -",
    "B567 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB",
    "B568 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA - - -",
    "B569 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u - -",
    "B570 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA -",
    "B571 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP",
    "B572 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - - -",
    "B573 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - lB -",
    "B574 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - lB sB",
    "B575 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - lB sB / W lD - - -",
    "B576 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - lB sB / W lD - - u",
    "B577 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - lB sB / W lD - - u / W - u - -",
    "B578 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - lB sB / W lD - - u / W - u u -",
    "B579 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - lB sB / W lD - - u / W - u u sA",
    "B580 0:32x1 W lA T sA G",
    "B581 0:32x1 W lA T sA G / W u - - -",
    "B582 0:32x1 W lA T sA G / W u lP - -",
    "B583 0:32x1 W lA T sA G / W u lP sB -",
    "B584 0:32x1 W lA T sA G / W u lP sB lB",
    "B585 0:32x1 W lA T sA G / W u lP sB lB / W T - - -",
    "B586 0:32x1 W lA T sA G / W u lP sB lB / W T sG - -",
    "B587 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - - -",
    "B588 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA -",
    "B589 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA",
    "B590 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA - - -",
    "B591 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA - -",
    "B592 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA -",
    "B593 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA - -",
    "B594 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA lA -",
    "B595 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA lA - / C u - - -",
    "B596 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA lA - / C u lA - -",
    "B597 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA lA - / C u lA lA -",
    "B598 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA lA - / C u lA lA lG",
    "B599 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA lA - / C u lA lA lG / W sB - - -",
    "B600 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA lA - / C u lA lA lG / W sB - - lD",
    "B601 1:32x1 C sA G - -",
    "B602 1:32x1 C sA G sS -",
    "B603 1:32x1 C sA G sS t",
    "B604 1:32x1 C sA G sS t / C sS - - -",
    "B605 1:32x1 C sA G sS t / C sS lA - -",
    "B606 1:32x1 C sA G sS t / C sS lA - sA",
    "B607 1:32x1 C sA G sS t / C sS lA - sA / C - lB - -",
    "B608 1:32x1 C sA G sS t / C sS lA - sA / C - lB u -",
    "B609 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG",
    "B610 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG - - -",
    "B611 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b - -",
    "B612 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP -",
    "B613 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA - - -",
    "B614 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T - -",
    "B615 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA -",
    "B616 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA",
    "B617 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP - - -",
    "B618 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b - -",
    "B619 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b t -",
    "B620 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b t lB",
    "B621 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b t lB / C t - - -",
    "B622 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b t lB / C t - sA -",
    "B623 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b t lB / C t - sA lA",
    "B624 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b t lB / C t - sA lA / C sB - - -",
    "B625 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b t lB / C t - sA lA / C sB - - lB",
    "B626 2:16x2 W G - - -",
    "B627 2:16x2 W G b - -",
    "B628 2:16x2 W G b - - / C sA - - -",
    "B629 2:16x2 W G b - - / C sA - sA -",
    "B630 2:16x2 W G b - - / C sA - sA - / C - lG - -",
    "B631 2:16x2 W G b - - / C sA - sA - / C - lG sB -",
    "B632 2:16x2 W G b - - / C sA - sA - / C - lG sB lA",
    "B633 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - -",
    "B634 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG",
    "B635 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA - - -",
    "B636 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB - -",
    "B637 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA -",
    "B638 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - - -",
    "B639 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I -",
    "B640 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB",
    "B641 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB / W lA - - -",
    "B642 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB / W lA lB - -",
    "B643 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB / W lA lB - sA",
    "B644 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB / W lA lB - sA / W lB - - -",
    "B645 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB / W lA lB - sA / W lB lA - -",
    "B646 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB / W lA lB - sA / W lB lA lA -",
    "B647 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB / W lA lB - sA / W lB lA lA lA",
    "B648 2c:0,4,64 C lA sA u - / W G - - -",
    "B649 2c:0,4,64 C lA sA u - / W G - - sB",
    "B650 2c:0,4,64 C lA sA u - / W G - - sB / C T - - -",
    "B651 2c:0,4,64 C lA sA u - / W G - - sB / C T u - -",
    "B652 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB -",
    "B653 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b",
    "B654 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD - - -",
    "B655 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA - -",
    "B656 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS -",
    "B657 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b",
    "B658 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA - - -",
    "B659 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB - -",
    "B660 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA -",
    "B661 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u",
    "B662 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC - - -",
    "B663 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR - -",
    "B664 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u -",
    "B665 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u - / C lA - - -",
    "B666 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u - / C lA lA - -",
    "B667 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u - / C lA lA sA -",
    "B668 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u - / C lA lA sA - / W lA - - -",
    "B669 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u - / C lA lA sA - / W lA sA - -",
    "B670 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u - / C lA lA sA - / W lA sA lS -",
    "B671 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u - / C lA lA sA - / W lA sA lS lB",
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
    printf("\nbus/bus-cutgpu\n");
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
    printf("\nbus/bus-cutgpu: Done.\n");
    for (;;) VSync(0);
}
