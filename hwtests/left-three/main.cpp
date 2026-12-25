/*
 * cpu/left-three - a scratchpad access between two bus accesses, one to eight SPU stores in a row, and a read right behind a store to its own register. (2026-12-24, the cold-io session, AngryEmpath's project.)
 *
 * WHY. The three places left where the CPU model is wrong in cpu/slow-read2, cpu/slow-store and cpu/rom-word.
 * WHAT. bus/bus-blocks' harness, no DMA: 541 blocks, written by experiments/coldio/leftthree/build.js; the words and the output as in hwtests/bus-blocks/main.cpp.
 * No assertions - compare against your emulator.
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
    "B001 - W T lS lR -",
    "B002 - C - - T lS / W lR - - -",
    "B003 - W - - T lS / W lR - - -",
    "B004 - C lB sA - - / C u - T lS / W lR - - -",
    "B005 - W T lS lC -",
    "B006 - C - - T lS / W lC - - -",
    "B007 - W - - T lS / W lC - - -",
    "B008 - C lB sA - - / C u - T lS / W lC - - -",
    "B009 - W T lS lP -",
    "B010 - C - - T lS / W lP - - -",
    "B011 - W - - T lS / W lP - - -",
    "B012 - C lB sA - - / C u - T lS / W lP - - -",
    "B013 - W T lS lA -",
    "B014 - C - - T lS / W lA - - -",
    "B015 - W - - T lS / W lA - - -",
    "B016 - C lB sA - - / C u - T lS / W lA - - -",
    "B017 - W T lS lD -",
    "B018 - C - - T lS / W lD - - -",
    "B019 - W - - T lS / W lD - - -",
    "B020 - C lB sA - - / C u - T lS / W lD - - -",
    "B021 - W T lS sA -",
    "B022 - C - - T lS / W sA - - -",
    "B023 - W - - T lS / W sA - - -",
    "B024 - C lB sA - - / C u - T lS / W sA - - -",
    "B025 - W T lS sD -",
    "B026 - C - - T lS / W sD - - -",
    "B027 - W - - T lS / W sD - - -",
    "B028 - C lB sA - - / C u - T lS / W sD - - -",
    "B029 - W T sS lR -",
    "B030 - C - - T sS / W lR - - -",
    "B031 - W T sS lC -",
    "B032 - C - - T sS / W lC - - -",
    "B033 - W T sS lP -",
    "B034 - C - - T sS / W lP - - -",
    "B035 - W T sS lA -",
    "B036 - C - - T sS / W lA - - -",
    "B037 - W T sS lD -",
    "B038 - C - - T sS / W lD - - -",
    "B039 - W T sS sA -",
    "B040 - C - - T sS / W sA - - -",
    "B041 - W T sS sD -",
    "B042 - C - - T sS / W sD - - -",
    "B043 - W T - lR -",
    "B044 - C - - T - / W lR - - -",
    "B045 - W T - lC -",
    "B046 - C - - T - / W lC - - -",
    "B047 - W T - lP -",
    "B048 - C - - T - / W lP - - -",
    "B049 - W T - lA -",
    "B050 - C - - T - / W lA - - -",
    "B051 - W T - lD -",
    "B052 - C - - T - / W lD - - -",
    "B053 - W T - sA -",
    "B054 - C - - T - / W sA - - -",
    "B055 - W T - sD -",
    "B056 - C - - T - / W sD - - -",
    "B057 - W lD lS lR -",
    "B058 - C - - lD lS / W lR - - -",
    "B059 - W lD lS lC -",
    "B060 - C - - lD lS / W lC - - -",
    "B061 - W lD lS lP -",
    "B062 - C - - lD lS / W lP - - -",
    "B063 - W lD lS lA -",
    "B064 - C - - lD lS / W lA - - -",
    "B065 - W lD lS lD -",
    "B066 - C - - lD lS / W lD - - -",
    "B067 - W lD lS sA -",
    "B068 - C - - lD lS / W sA - - -",
    "B069 - W lD lS sD -",
    "B070 - C - - lD lS / W sD - - -",
    "B071 - W lD sS lR -",
    "B072 - C - - lD sS / W lR - - -",
    "B073 - W lD sS lC -",
    "B074 - C - - lD sS / W lC - - -",
    "B075 - W lD sS lP -",
    "B076 - C - - lD sS / W lP - - -",
    "B077 - W lD sS lA -",
    "B078 - C - - lD sS / W lA - - -",
    "B079 - W lD sS lD -",
    "B080 - C - - lD sS / W lD - - -",
    "B081 - W lD sS sA -",
    "B082 - C - - lD sS / W sA - - -",
    "B083 - W lD sS sD -",
    "B084 - C - - lD sS / W sD - - -",
    "B085 - W lD - lR -",
    "B086 - C - - lD - / W lR - - -",
    "B087 - W lD - lC -",
    "B088 - C - - lD - / W lC - - -",
    "B089 - W lD - lP -",
    "B090 - C - - lD - / W lP - - -",
    "B091 - W lD - lA -",
    "B092 - C - - lD - / W lA - - -",
    "B093 - W lD - lD -",
    "B094 - C - - lD - / W lD - - -",
    "B095 - W lD - sA -",
    "B096 - C - - lD - / W sA - - -",
    "B097 - W lD - sD -",
    "B098 - C - - lD - / W sD - - -",
    "B099 - W I lS lR -",
    "B100 - W I lS lC -",
    "B101 - W I lS lP -",
    "B102 - W I lS lA -",
    "B103 - W I lS lD -",
    "B104 - W I lS sA -",
    "B105 - W I lS sD -",
    "B106 - W I sS lR -",
    "B107 - W I sS lC -",
    "B108 - W I sS lP -",
    "B109 - W I sS lA -",
    "B110 - W I sS lD -",
    "B111 - W I sS sA -",
    "B112 - W I sS sD -",
    "B113 - W I - lR -",
    "B114 - W I - lC -",
    "B115 - W I - lP -",
    "B116 - W I - lA -",
    "B117 - W I - lD -",
    "B118 - W I - sA -",
    "B119 - W I - sD -",
    "B120 - W lA lS lR -",
    "B121 - C - - lA lS / W lR - - -",
    "B122 - W lA lS lC -",
    "B123 - C - - lA lS / W lC - - -",
    "B124 - W lA lS lP -",
    "B125 - C - - lA lS / W lP - - -",
    "B126 - W lA lS lA -",
    "B127 - C - - lA lS / W lA - - -",
    "B128 - W lA lS lD -",
    "B129 - C - - lA lS / W lD - - -",
    "B130 - W lA lS sA -",
    "B131 - C - - lA lS / W sA - - -",
    "B132 - W lA lS sD -",
    "B133 - C - - lA lS / W sD - - -",
    "B134 - W lA sS lR -",
    "B135 - C - - lA sS / W lR - - -",
    "B136 - W lA sS lC -",
    "B137 - C - - lA sS / W lC - - -",
    "B138 - W lA sS lP -",
    "B139 - C - - lA sS / W lP - - -",
    "B140 - W lA sS lA -",
    "B141 - C - - lA sS / W lA - - -",
    "B142 - W lA sS lD -",
    "B143 - C - - lA sS / W lD - - -",
    "B144 - W lA sS sA -",
    "B145 - C - - lA sS / W sA - - -",
    "B146 - W lA sS sD -",
    "B147 - C - - lA sS / W sD - - -",
    "B148 - W lA - lR -",
    "B149 - C - - lA - / W lR - - -",
    "B150 - W lA - lC -",
    "B151 - C - - lA - / W lC - - -",
    "B152 - W lA - lP -",
    "B153 - C - - lA - / W lP - - -",
    "B154 - W lA - lA -",
    "B155 - C - - lA - / W lA - - -",
    "B156 - W lA - lD -",
    "B157 - C - - lA - / W lD - - -",
    "B158 - W lA - sA -",
    "B159 - C - - lA - / W sA - - -",
    "B160 - W lA - sD -",
    "B161 - C - - lA - / W sD - - -",
    "B162 - W lP lS lR -",
    "B163 - W lP lS lC -",
    "B164 - W lP lS lP -",
    "B165 - W lP lS lA -",
    "B166 - W lP lS lD -",
    "B167 - W lP lS sA -",
    "B168 - W lP lS sD -",
    "B169 - W lP sS lR -",
    "B170 - W lP sS lC -",
    "B171 - W lP sS lP -",
    "B172 - W lP sS lA -",
    "B173 - W lP sS lD -",
    "B174 - W lP sS sA -",
    "B175 - W lP sS sD -",
    "B176 - W lP - lR -",
    "B177 - W lP - lC -",
    "B178 - W lP - lP -",
    "B179 - W lP - lA -",
    "B180 - W lP - lD -",
    "B181 - W lP - sA -",
    "B182 - W lP - sD -",
    "B183 - W lG lS lR -",
    "B184 - W lG lS lC -",
    "B185 - W lG lS lP -",
    "B186 - W lG lS lA -",
    "B187 - W lG lS lD -",
    "B188 - W lG lS sA -",
    "B189 - W lG lS sD -",
    "B190 - W lG sS lR -",
    "B191 - W lG sS lC -",
    "B192 - W lG sS lP -",
    "B193 - W lG sS lA -",
    "B194 - W lG sS lD -",
    "B195 - W lG sS sA -",
    "B196 - W lG sS sD -",
    "B197 - W lG - lR -",
    "B198 - W lG - lC -",
    "B199 - W lG - lP -",
    "B200 - W lG - lA -",
    "B201 - W lG - lD -",
    "B202 - W lG - sA -",
    "B203 - W lG - sD -",
    "B204 - W sP - - -",
    "B205 - W sP T - -",
    "B206 - W sP - T -",
    "B207 - W sP - - T",
    "B208 - W sP - - - / W - T - -",
    "B209 - W sP lA - -",
    "B210 - W sP sP - -",
    "B211 - W sP sP T -",
    "B212 - W sP sP - T",
    "B213 - W sP sP - - / W T - - -",
    "B214 - W sP sP - - / W - - T -",
    "B215 - W sP sP lA -",
    "B216 - W sP - sP -",
    "B217 - W sP - sP T",
    "B218 - W sP - sP - / W T - - -",
    "B219 - W sP - sP - / W - T - -",
    "B220 - W sP - sP - / W - - - T",
    "B221 - W sP - sP lA",
    "B222 - W sP - - sP",
    "B223 - W sP - - sP / W T - - -",
    "B224 - W sP - - sP / W - T - -",
    "B225 - W sP - - sP / W lA - - -",
    "B226 - W sP - - - / W sP - - -",
    "B227 - W sP - - - / W sP T - -",
    "B228 - W sP - - - / W sP - T -",
    "B229 - W sP - - - / W sP lA - -",
    "B230 - W sP sP sP -",
    "B231 - W sP sP sP T",
    "B232 - W sP sP sP - / W T - - -",
    "B233 - W sP sP sP - / W - T - -",
    "B234 - W sP sP sP - / W - - - T",
    "B235 - W sP sP sP lA",
    "B236 - W sP - sP - / W sP - - -",
    "B237 - W sP - sP - / W sP T - -",
    "B238 - W sP - sP - / W sP - T -",
    "B239 - W sP - sP - / W sP - - T",
    "B240 - W sP - sP - / W sP - - - / W - T - -",
    "B241 - W sP - sP - / W sP lA - -",
    "B242 - W sP - - sP / W - - sP -",
    "B243 - W sP - - sP / W - - sP T",
    "B244 - W sP - - sP / W - - sP - / W T - - -",
    "B245 - W sP - - sP / W - - sP lA",
    "B246 - W sP - - - / W sP - - - / W sP - - -",
    "B247 - W sP - - - / W sP - - - / W sP T - -",
    "B248 - W sP - - - / W sP - - - / W sP - T -",
    "B249 - W sP - - - / W sP - - - / W sP lA - -",
    "B250 - W sP sP sP sP",
    "B251 - W sP sP sP sP / W T - - -",
    "B252 - W sP sP sP sP / W - T - -",
    "B253 - W sP sP sP sP / W - - T -",
    "B254 - W sP sP sP sP / W - - - - / W T - - -",
    "B255 - W sP sP sP sP / W lA - - -",
    "B256 - W sP - sP - / W sP - sP -",
    "B257 - W sP - sP - / W sP - sP T",
    "B258 - W sP - sP - / W sP - sP - / W T - - -",
    "B259 - W sP - sP - / W sP - sP - / W - T - -",
    "B260 - W sP - sP - / W sP - sP - / W - - - T",
    "B261 - W sP - sP - / W sP - sP lA",
    "B262 - W sP - - sP / W - - sP - / W - sP - -",
    "B263 - W sP - - sP / W - - sP - / W - sP T -",
    "B264 - W sP - - sP / W - - sP - / W - sP - T",
    "B265 - W sP - - sP / W - - sP - / W - sP lA -",
    "B266 - W sP - - - / W sP - - - / W sP - - - / W sP - - -",
    "B267 - W sP - - - / W sP - - - / W sP - - - / W sP T - -",
    "B268 - W sP - - - / W sP - - - / W sP - - - / W sP - T -",
    "B269 - W sP - - - / W sP - - - / W sP - - - / W sP lA - -",
    "B270 - W sP sP sP sP / W sP - - -",
    "B271 - W sP sP sP sP / W sP T - -",
    "B272 - W sP sP sP sP / W sP - T -",
    "B273 - W sP sP sP sP / W sP - - T",
    "B274 - W sP sP sP sP / W sP - - - / W - T - -",
    "B275 - W sP sP sP sP / W sP lA - -",
    "B276 - W sP - sP - / W sP - sP - / W sP - - -",
    "B277 - W sP - sP - / W sP - sP - / W sP T - -",
    "B278 - W sP - sP - / W sP - sP - / W sP - T -",
    "B279 - W sP - sP - / W sP - sP - / W sP - - T",
    "B280 - W sP - sP - / W sP - sP - / W sP - - - / W - T - -",
    "B281 - W sP - sP - / W sP - sP - / W sP lA - -",
    "B282 - W sP - - sP / W - - sP - / W - sP - - / W sP - - -",
    "B283 - W sP - - sP / W - - sP - / W - sP - - / W sP T - -",
    "B284 - W sP - - sP / W - - sP - / W - sP - - / W sP - T -",
    "B285 - W sP - - sP / W - - sP - / W - sP - - / W sP lA - -",
    "B286 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - -",
    "B287 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP T - -",
    "B288 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - T -",
    "B289 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP lA - -",
    "B290 - W sP sP sP sP / W sP sP - -",
    "B291 - W sP sP sP sP / W sP sP T -",
    "B292 - W sP sP sP sP / W sP sP - T",
    "B293 - W sP sP sP sP / W sP sP - - / W T - - -",
    "B294 - W sP sP sP sP / W sP sP - - / W - - T -",
    "B295 - W sP sP sP sP / W sP sP lA -",
    "B296 - W sP - sP - / W sP - sP - / W sP - sP -",
    "B297 - W sP - sP - / W sP - sP - / W sP - sP T",
    "B298 - W sP - sP - / W sP - sP - / W sP - sP - / W T - - -",
    "B299 - W sP - sP - / W sP - sP - / W sP - sP - / W - T - -",
    "B300 - W sP - sP - / W sP - sP - / W sP - sP - / W - - - T",
    "B301 - W sP - sP - / W sP - sP - / W sP - sP lA",
    "B302 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP",
    "B303 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W T - - -",
    "B304 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - T - -",
    "B305 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W lA - - -",
    "B306 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - -",
    "B307 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP T - -",
    "B308 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - T -",
    "B309 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP lA - -",
    "B310 - W sP sP sP sP / W sP sP sP -",
    "B311 - W sP sP sP sP / W sP sP sP T",
    "B312 - W sP sP sP sP / W sP sP sP - / W T - - -",
    "B313 - W sP sP sP sP / W sP sP sP - / W - T - -",
    "B314 - W sP sP sP sP / W sP sP sP - / W - - - T",
    "B315 - W sP sP sP sP / W sP sP sP lA",
    "B316 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - - -",
    "B317 - W sP - sP - / W sP - sP - / W sP - sP - / W sP T - -",
    "B318 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - T -",
    "B319 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - - T",
    "B320 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - - - / W - T - -",
    "B321 - W sP - sP - / W sP - sP - / W sP - sP - / W sP lA - -",
    "B322 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - - sP -",
    "B323 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - - sP T",
    "B324 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - - sP - / W T - - -",
    "B325 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - - sP lA",
    "B326 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - -",
    "B327 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP T - -",
    "B328 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - T -",
    "B329 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP lA - -",
    "B330 - W sP sP sP sP / W sP sP sP sP",
    "B331 - W sP sP sP sP / W sP sP sP sP / W T - - -",
    "B332 - W sP sP sP sP / W sP sP sP sP / W - T - -",
    "B333 - W sP sP sP sP / W sP sP sP sP / W - - T -",
    "B334 - W sP sP sP sP / W sP sP sP sP / W - - - - / W T - - -",
    "B335 - W sP sP sP sP / W sP sP sP sP / W lA - - -",
    "B336 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - sP -",
    "B337 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - sP T",
    "B338 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - sP - / W T - - -",
    "B339 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - sP - / W - T - -",
    "B340 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - sP - / W - - - T",
    "B341 - W sP - sP - / W sP - sP - / W sP - sP - / W sP - sP lA",
    "B342 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - - sP - / W - sP - -",
    "B343 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - - sP - / W - sP T -",
    "B344 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - - sP - / W - sP - T",
    "B345 - W sP - - sP / W - - sP - / W - sP - - / W sP - - sP / W - - sP - / W - sP lA -",
    "B346 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - -",
    "B347 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP T - -",
    "B348 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - T -",
    "B349 - W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP - - - / W sP lA - -",
    "B350 - W sA sD lD sA",
    "B351 - W sA sD lD lA",
    "B352 - W sA sD lD -",
    "B353 - W sA sD lD sD",
    "B354 - W sA sD lD - / W sA - - -",
    "B355 - W sA sD lD u / W sA - - -",
    "B356 - W sA sD - lD / W sA - - -",
    "B357 - W sA sD - lD / W lA - - -",
    "B358 - W sA sD - lD / W - - - -",
    "B359 - W sA sD - lD / W sD - - -",
    "B360 - W sA sD - lD / W - sA - -",
    "B361 - W sA sD - lD / W u sA - -",
    "B362 - W sA sD I sA",
    "B363 - W sA sD I lA",
    "B364 - W sA sD I -",
    "B365 - W sA sD I sD",
    "B366 - W sA sD I - / W sA - - -",
    "B367 - W sA sD I u / W sA - - -",
    "B368 - W sA sD - I / W sA - - -",
    "B369 - W sA sD - I / W lA - - -",
    "B370 - W sA sD - I / W - - - -",
    "B371 - W sA sD - I / W sD - - -",
    "B372 - W sA sD - I / W - sA - -",
    "B373 - W sA sD - I / W u sA - -",
    "B374 - W sA t T sA",
    "B375 - W sA t T lA",
    "B376 - W sA t T -",
    "B377 - W sA t T sD",
    "B378 - W sA t T - / W sA - - -",
    "B379 - W sA t T u / W sA - - -",
    "B380 - W sA sP lP sA",
    "B381 - W sA sP lP lA",
    "B382 - W sA sP lP -",
    "B383 - W sA sP lP sD",
    "B384 - W sA sP lP - / W sA - - -",
    "B385 - W sA sP lP u / W sA - - -",
    "B386 - W sA sD sD lD / W sA - - -",
    "B387 - W sA sD sD lD / W lA - - -",
    "B388 - W sA sD sD lD / W - - - -",
    "B389 - W sA sD sD lD / W sD - - -",
    "B390 - W sA sD sD lD / W - sA - -",
    "B391 - W sA sD sD lD / W u sA - -",
    "B392 - W sA sD lD lD / W sA - - -",
    "B393 - W sA sD lD lD / W lA - - -",
    "B394 - W sA sD lD lD / W - - - -",
    "B395 - W sA sD lD lD / W sD - - -",
    "B396 - W sA sD lD lD / W - sA - -",
    "B397 - W sA sD lD lD / W u sA - -",
    "B398 - W - sD lD sA",
    "B399 - W - sD lD lA",
    "B400 - W - sD lD -",
    "B401 - W - sD lD sD",
    "B402 - W - sD lD - / W sA - - -",
    "B403 - W - sD lD u / W sA - - -",
    "B404 - W - sD - lD / W sA - - -",
    "B405 - W - sD - lD / W lA - - -",
    "B406 - W - sD - lD / W - - - -",
    "B407 - W - sD - lD / W sD - - -",
    "B408 - W - sD - lD / W - sA - -",
    "B409 - W - sD - lD / W u sA - -",
    "B410 - W - sD I sA",
    "B411 - W - sD I lA",
    "B412 - W - sD I -",
    "B413 - W - sD I sD",
    "B414 - W - sD I - / W sA - - -",
    "B415 - W - sD I u / W sA - - -",
    "B416 - W - sD - I / W sA - - -",
    "B417 - W - sD - I / W lA - - -",
    "B418 - W - sD - I / W - - - -",
    "B419 - W - sD - I / W sD - - -",
    "B420 - W - sD - I / W - sA - -",
    "B421 - W - sD - I / W u sA - -",
    "B422 - W - t T sA",
    "B423 - W - t T lA",
    "B424 - W - t T -",
    "B425 - W - t T sD",
    "B426 - W - t T - / W sA - - -",
    "B427 - W - t T u / W sA - - -",
    "B428 - W - sP lP sA",
    "B429 - W - sP lP lA",
    "B430 - W - sP lP -",
    "B431 - W - sP lP sD",
    "B432 - W - sP lP - / W sA - - -",
    "B433 - W - sP lP u / W sA - - -",
    "B434 - W - sD sD lD / W sA - - -",
    "B435 - W - sD sD lD / W lA - - -",
    "B436 - W - sD sD lD / W - - - -",
    "B437 - W - sD sD lD / W sD - - -",
    "B438 - W - sD sD lD / W - sA - -",
    "B439 - W - sD sD lD / W u sA - -",
    "B440 - W - sD lD lD / W sA - - -",
    "B441 - W - sD lD lD / W lA - - -",
    "B442 - W - sD lD lD / W - - - -",
    "B443 - W - sD lD lD / W sD - - -",
    "B444 - W - sD lD lD / W - sA - -",
    "B445 - W - sD lD lD / W u sA - -",
    "B446 - W sB sA sD lD / W sA - - -",
    "B447 - W sB sA sD lD / W lA - - -",
    "B448 - W sB sA sD lD / W - - - -",
    "B449 - W sB sA sD lD / W sD - - -",
    "B450 - W sB sA sD lD / W - sA - -",
    "B451 - W sB sA sD lD / W u sA - -",
    "B452 - W sB sA sD - / W lD sA - -",
    "B453 - W sB sA sD - / W lD lA - -",
    "B454 - W sB sA sD - / W lD - - -",
    "B455 - W sB sA sD - / W lD sD - -",
    "B456 - W sB sA sD - / W lD - sA -",
    "B457 - W sB sA sD - / W lD u sA -",
    "B458 - W sB sA sD I / W sA - - -",
    "B459 - W sB sA sD I / W lA - - -",
    "B460 - W sB sA sD I / W - - - -",
    "B461 - W sB sA sD I / W sD - - -",
    "B462 - W sB sA sD I / W - sA - -",
    "B463 - W sB sA sD I / W u sA - -",
    "B464 - W sB sA sD - / W I sA - -",
    "B465 - W sB sA sD - / W I lA - -",
    "B466 - W sB sA sD - / W I - - -",
    "B467 - W sB sA sD - / W I sD - -",
    "B468 - W sB sA sD - / W I - sA -",
    "B469 - W sB sA sD - / W I u sA -",
    "B470 - W sB sA t T / W sA - - -",
    "B471 - W sB sA t T / W lA - - -",
    "B472 - W sB sA t T / W - - - -",
    "B473 - W sB sA t T / W sD - - -",
    "B474 - W sB sA t T / W - sA - -",
    "B475 - W sB sA t T / W u sA - -",
    "B476 - W sB sA sP lP / W sA - - -",
    "B477 - W sB sA sP lP / W lA - - -",
    "B478 - W sB sA sP lP / W - - - -",
    "B479 - W sB sA sP lP / W sD - - -",
    "B480 - W sB sA sP lP / W - sA - -",
    "B481 - W sB sA sP lP / W u sA - -",
    "B482 - W sB sA sD sD / W lD sA - -",
    "B483 - W sB sA sD sD / W lD lA - -",
    "B484 - W sB sA sD sD / W lD - - -",
    "B485 - W sB sA sD sD / W lD sD - -",
    "B486 - W sB sA sD sD / W lD - sA -",
    "B487 - W sB sA sD sD / W lD u sA -",
    "B488 - W sB sA sD lD / W lD sA - -",
    "B489 - W sB sA sD lD / W lD lA - -",
    "B490 - W sB sA sD lD / W lD - - -",
    "B491 - W sB sA sD lD / W lD sD - -",
    "B492 - W sB sA sD lD / W lD - sA -",
    "B493 - W sB sA sD lD / W lD u sA -",
    "B494 - W lA sD lD sA",
    "B495 - W lA sD lD lA",
    "B496 - W lA sD lD -",
    "B497 - W lA sD lD sD",
    "B498 - W lA sD lD - / W sA - - -",
    "B499 - W lA sD lD u / W sA - - -",
    "B500 - W lA sD - lD / W sA - - -",
    "B501 - W lA sD - lD / W lA - - -",
    "B502 - W lA sD - lD / W - - - -",
    "B503 - W lA sD - lD / W sD - - -",
    "B504 - W lA sD - lD / W - sA - -",
    "B505 - W lA sD - lD / W u sA - -",
    "B506 - W lA sD I sA",
    "B507 - W lA sD I lA",
    "B508 - W lA sD I -",
    "B509 - W lA sD I sD",
    "B510 - W lA sD I - / W sA - - -",
    "B511 - W lA sD I u / W sA - - -",
    "B512 - W lA sD - I / W sA - - -",
    "B513 - W lA sD - I / W lA - - -",
    "B514 - W lA sD - I / W - - - -",
    "B515 - W lA sD - I / W sD - - -",
    "B516 - W lA sD - I / W - sA - -",
    "B517 - W lA sD - I / W u sA - -",
    "B518 - W lA t T sA",
    "B519 - W lA t T lA",
    "B520 - W lA t T -",
    "B521 - W lA t T sD",
    "B522 - W lA t T - / W sA - - -",
    "B523 - W lA t T u / W sA - - -",
    "B524 - W lA sP lP sA",
    "B525 - W lA sP lP lA",
    "B526 - W lA sP lP -",
    "B527 - W lA sP lP sD",
    "B528 - W lA sP lP - / W sA - - -",
    "B529 - W lA sP lP u / W sA - - -",
    "B530 - W lA sD sD lD / W sA - - -",
    "B531 - W lA sD sD lD / W lA - - -",
    "B532 - W lA sD sD lD / W - - - -",
    "B533 - W lA sD sD lD / W sD - - -",
    "B534 - W lA sD sD lD / W - sA - -",
    "B535 - W lA sD sD lD / W u sA - -",
    "B536 - W lA sD lD lD / W sA - - -",
    "B537 - W lA sD lD lD / W lA - - -",
    "B538 - W lA sD lD lD / W - - - -",
    "B539 - W lA sD lD lD / W sD - - -",
    "B540 - W lA sD lD lD / W - sA - -",
    "B541 - W lA sD lD lD / W u sA - -",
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
    printf("\ncpu/left-three\n");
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
    printf("\ncpu/left-three: Done.\n");
    for (;;) VSync(0);
}
