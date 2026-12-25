/*
 * cpu/slow-store - CPU stores to the SPU, GP0 and a DMA register beside reads, RAM stores and line fills; three and four RAM stores to two pages with a read behind. (2026-12-24, the cold-io session, AngryEmpath's project.)
 *
 * WHY. cpu/slow-read2 left these: judge day's blocks 302, 489 and 499 go wrong at an SPU, on-die or GP0 store, and W sA sB sA with any slow read behind is 11 to 15 cycles longer on the consoles than in the CPU model.
 * WHAT. bus/bus-blocks' harness, no DMA: 360 blocks (experiments/coldio/slowstore/build.js). The words and the output as in hwtests/bus-blocks/main.cpp.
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
    "B001 - W sP - - -",
    "B002 - W sG - - -",
    "B003 - W sD - - -",
    "B004 - W - - - sP",
    "B005 - W - - - sG",
    "B006 - W - - - sD",
    "B007 - W sP - - - / C - - - -",
    "B008 - W sG - - - / C - - - -",
    "B009 - W sD - - - / C - - - -",
    "B010 - W - - sP - / C - - - -",
    "B011 - W - - sG - / C - - - -",
    "B012 - W - - sD - / C - - - -",
    "B013 - W - - - sP / C - - - -",
    "B014 - W - - - sG / C - - - -",
    "B015 - W - - - sD / C - - - -",
    "B016 - C sP - - -",
    "B017 - C sG - - -",
    "B018 - C sD - - -",
    "B019 - C - - - sP",
    "B020 - C - - - sG",
    "B021 - C - - - sD",
    "B022 - C sP - - - / C - - - -",
    "B023 - C sG - - - / C - - - -",
    "B024 - C sD - - - / C - - - -",
    "B025 - C - - - sP / C - - - -",
    "B026 - C - - - sG / C - - - -",
    "B027 - C - - - sD / C - - - -",
    "B028 - W sP sP - -",
    "B029 - W sG sG - -",
    "B030 - W sD sD - -",
    "B031 - W sP - sP -",
    "B032 - W sG - sG -",
    "B033 - W sD - sD -",
    "B034 - W sP sP sP -",
    "B035 - W sG sG sG -",
    "B036 - W sD sD sD -",
    "B037 - W sP sP sP sP",
    "B038 - W sG sG sG sG",
    "B039 - W sD sD sD sD",
    "B040 - W sP sP sP sP / W sP - - -",
    "B041 - W sG sG sG sG / W sG - - -",
    "B042 - W sD sD sD sD / W sD - - -",
    "B043 - W sP sP sP sP / W sP sP - -",
    "B044 - W sG sG sG sG / W sG sG - -",
    "B045 - W sD sD sD sD / W sD sD - -",
    "B046 - W sP - sP - / W sP - sP -",
    "B047 - W sG - sG - / W sG - sG -",
    "B048 - W sD - sD - / W sD - sD -",
    "B049 - W sP lA - -",
    "B050 - W sG lA - -",
    "B051 - W sD lA - -",
    "B052 - W sP - lA -",
    "B053 - W sG - lA -",
    "B054 - W sD - lA -",
    "B055 - W sP - - lA",
    "B056 - W sG - - lA",
    "B057 - W sD - - lA",
    "B058 - W sP lD - -",
    "B059 - W sG lD - -",
    "B060 - W sD lD - -",
    "B061 - W sP - lD -",
    "B062 - W sG - lD -",
    "B063 - W sD - lD -",
    "B064 - W sP - - lD",
    "B065 - W sG - - lD",
    "B066 - W sD - - lD",
    "B067 - W sP lP - -",
    "B068 - W sG lP - -",
    "B069 - W sD lP - -",
    "B070 - W sP - lP -",
    "B071 - W sG - lP -",
    "B072 - W sD - lP -",
    "B073 - W sP - - lP",
    "B074 - W sG - - lP",
    "B075 - W sD - - lP",
    "B076 - W sP lG - -",
    "B077 - W sG lG - -",
    "B078 - W sD lG - -",
    "B079 - W sP - lG -",
    "B080 - W sG - lG -",
    "B081 - W sD - lG -",
    "B082 - W sP - - lG",
    "B083 - W sG - - lG",
    "B084 - W sD - - lG",
    "B085 - W sP lC - -",
    "B086 - W sG lC - -",
    "B087 - W sD lC - -",
    "B088 - W sP - lC -",
    "B089 - W sG - lC -",
    "B090 - W sD - lC -",
    "B091 - W sP - - lC",
    "B092 - W sG - - lC",
    "B093 - W sD - - lC",
    "B094 - W sP lR - -",
    "B095 - W sG lR - -",
    "B096 - W sD lR - -",
    "B097 - W sP - lR -",
    "B098 - W sG - lR -",
    "B099 - W sD - lR -",
    "B100 - W sP - - lR",
    "B101 - W sG - - lR",
    "B102 - W sD - - lR",
    "B103 - W sP lS - -",
    "B104 - W sG lS - -",
    "B105 - W sD lS - -",
    "B106 - W sP - lS -",
    "B107 - W sG - lS -",
    "B108 - W sD - lS -",
    "B109 - W sP - - lS",
    "B110 - W sG - - lS",
    "B111 - W sD - - lS",
    "B112 - W sP lA u -",
    "B113 - W sG lA u -",
    "B114 - W sD lA u -",
    "B115 - W sP lD u -",
    "B116 - W sG lD u -",
    "B117 - W sD lD u -",
    "B118 - W sP lP u -",
    "B119 - W sG lP u -",
    "B120 - W sD lP u -",
    "B121 - W sP sP lA -",
    "B122 - W sG sG lA -",
    "B123 - W sD sD lA -",
    "B124 - W sP sP lD -",
    "B125 - W sG sG lD -",
    "B126 - W sD sD lD -",
    "B127 - W sP sP lP -",
    "B128 - W sG sG lP -",
    "B129 - W sD sD lP -",
    "B130 - W lA sP - -",
    "B131 - W lA sG - -",
    "B132 - W lA sD - -",
    "B133 - W lA - sP -",
    "B134 - W lA - sG -",
    "B135 - W lA - sD -",
    "B136 - W lA sP sP -",
    "B137 - W lA sG sG -",
    "B138 - W lA sD sD -",
    "B139 - W lD sP - -",
    "B140 - W lD sG - -",
    "B141 - W lD sD - -",
    "B142 - W lD - sP -",
    "B143 - W lD - sG -",
    "B144 - W lD - sD -",
    "B145 - W lD sP sP -",
    "B146 - W lD sG sG -",
    "B147 - W lD sD sD -",
    "B148 - W lP sP - -",
    "B149 - W lP sG - -",
    "B150 - W lP sD - -",
    "B151 - W lP - sP -",
    "B152 - W lP - sG -",
    "B153 - W lP - sD -",
    "B154 - W lP sP sP -",
    "B155 - W lP sG sG -",
    "B156 - W lP sD sD -",
    "B157 - W lG sP - -",
    "B158 - W lG sG - -",
    "B159 - W lG sD - -",
    "B160 - W lG - sP -",
    "B161 - W lG - sG -",
    "B162 - W lG - sD -",
    "B163 - W lG sP sP -",
    "B164 - W lG sG sG -",
    "B165 - W lG sD sD -",
    "B166 - W lC sP - -",
    "B167 - W lC sG - -",
    "B168 - W lC sD - -",
    "B169 - W lC - sP -",
    "B170 - W lC - sG -",
    "B171 - W lC - sD -",
    "B172 - W lC sP sP -",
    "B173 - W lC sG sG -",
    "B174 - W lC sD sD -",
    "B175 - W sP lP sP -",
    "B176 - W sG lP sG -",
    "B177 - W sD lP sD -",
    "B178 - W sP lP sP lP",
    "B179 - W sG lP sG lP",
    "B180 - W sD lP sD lP",
    "B181 - W sP lD sP -",
    "B182 - W sG lD sG -",
    "B183 - W sD lD sD -",
    "B184 - W sP lA sP -",
    "B185 - W sG lA sG -",
    "B186 - W sD lA sD -",
    "B187 - W sP sA - -",
    "B188 - W sG sA - -",
    "B189 - W sD sA - -",
    "B190 - W sA sP - -",
    "B191 - W sA sG - -",
    "B192 - W sA sD - -",
    "B193 - W sP - sA -",
    "B194 - W sG - sA -",
    "B195 - W sD - sA -",
    "B196 - W sA - sP -",
    "B197 - W sA - sG -",
    "B198 - W sA - sD -",
    "B199 - W sA sP sA -",
    "B200 - W sA sG sA -",
    "B201 - W sA sD sA -",
    "B202 - W sP sA sP -",
    "B203 - W sG sA sG -",
    "B204 - W sD sA sD -",
    "B205 - W sA sB sP -",
    "B206 - W sA sB sG -",
    "B207 - W sA sB sD -",
    "B208 - W sP sA sB -",
    "B209 - W sG sA sB -",
    "B210 - W sD sA sB -",
    "B211 - W sA sP sB -",
    "B212 - W sA sG sB -",
    "B213 - W sA sD sB -",
    "B214 - W sA sP lA -",
    "B215 - W sA sG lA -",
    "B216 - W sA sD lA -",
    "B217 - W sP sA lD -",
    "B218 - W sG sA lD -",
    "B219 - W sD sA lD -",
    "B220 - W sA sP lD -",
    "B221 - W sA sG lD -",
    "B222 - W sA sD lD -",
    "B223 - W sP sA - - / C - - - -",
    "B224 - W sG sA - - / C - - - -",
    "B225 - W sD sA - - / C - - - -",
    "B226 - W sA sP - - / C - - - -",
    "B227 - W sA sG - - / C - - - -",
    "B228 - W sA sD - - / C - - - -",
    "B229 - C sP lA - -",
    "B230 - C sG lA - -",
    "B231 - C sD lA - -",
    "B232 - C sP lD - -",
    "B233 - C sG lD - -",
    "B234 - C sD lD - -",
    "B235 - C lA sP - -",
    "B236 - C lA sG - -",
    "B237 - C lA sD - -",
    "B238 - C sP sA - -",
    "B239 - C sG sA - -",
    "B240 - C sD sA - -",
    "B241 - C sA sP - -",
    "B242 - C sA sG - -",
    "B243 - C sA sD - -",
    "B244 - C sP sP - -",
    "B245 - C sG sG - -",
    "B246 - C sD sD - -",
    "B247 - W sP sG - -",
    "B248 - W sP - sG -",
    "B249 - W sP sG lA -",
    "B250 - W sP sG lD -",
    "B251 - W sG sP - -",
    "B252 - W sG - sP -",
    "B253 - W sG sP lA -",
    "B254 - W sG sP lD -",
    "B255 - W sP sD - -",
    "B256 - W sP - sD -",
    "B257 - W sP sD lA -",
    "B258 - W sP sD lD -",
    "B259 - W sD sP - -",
    "B260 - W sD - sP -",
    "B261 - W sD sP lA -",
    "B262 - W sD sP lD -",
    "B263 - W sG sD - -",
    "B264 - W sG - sD -",
    "B265 - W sG sD lA -",
    "B266 - W sG sD lD -",
    "B267 - W sD sG - -",
    "B268 - W sD - sG -",
    "B269 - W sD sG lA -",
    "B270 - W sD sG lD -",
    "B271 - W sA sB sA lA",
    "B272 - W sA sB sA - / W lA - - -",
    "B273 - W sA sB sA - / W - lA - -",
    "B274 - W sA sB sA lA / W - - - -",
    "B275 - W sA sB sA lA / W u - - -",
    "B276 - W sA sB sA sA / W lA - - -",
    "B277 - W sB sA sB lA",
    "B278 - W sA sA sB lA",
    "B279 - W sA sB sB lA",
    "B280 - W sA sB sA lB",
    "B281 - W sA sB sA - / W lB - - -",
    "B282 - W sA sB sA - / W - lB - -",
    "B283 - W sA sB sA lB / W - - - -",
    "B284 - W sA sB sA lB / W u - - -",
    "B285 - W sA sB sA sA / W lB - - -",
    "B286 - W sB sA sB lB",
    "B287 - W sA sA sB lB",
    "B288 - W sA sB sB lB",
    "B289 - W sA sB sA lD",
    "B290 - W sA sB sA - / W lD - - -",
    "B291 - W sA sB sA - / W - lD - -",
    "B292 - W sA sB sA lD / W - - - -",
    "B293 - W sA sB sA lD / W u - - -",
    "B294 - W sA sB sA sA / W lD - - -",
    "B295 - W sB sA sB lD",
    "B296 - W sA sA sB lD",
    "B297 - W sA sB sB lD",
    "B298 - W sA sB sA lG",
    "B299 - W sA sB sA - / W lG - - -",
    "B300 - W sA sB sA - / W - lG - -",
    "B301 - W sA sB sA lG / W - - - -",
    "B302 - W sA sB sA lG / W u - - -",
    "B303 - W sA sB sA sA / W lG - - -",
    "B304 - W sB sA sB lG",
    "B305 - W sA sA sB lG",
    "B306 - W sA sB sB lG",
    "B307 - W sA sB sA lS",
    "B308 - W sA sB sA - / W lS - - -",
    "B309 - W sA sB sA - / W - lS - -",
    "B310 - W sA sB sA lS / W - - - -",
    "B311 - W sA sB sA lS / W u - - -",
    "B312 - W sA sB sA sA / W lS - - -",
    "B313 - W sB sA sB lS",
    "B314 - W sA sA sB lS",
    "B315 - W sA sB sB lS",
    "B316 - W sA sB sA lP",
    "B317 - W sA sB sA - / W lP - - -",
    "B318 - W sA sB sA - / W - lP - -",
    "B319 - W sA sB sA lP / W - - - -",
    "B320 - W sA sB sA lP / W u - - -",
    "B321 - W sA sB sA sA / W lP - - -",
    "B322 - W sB sA sB lP",
    "B323 - W sA sA sB lP",
    "B324 - W sA sB sB lP",
    "B325 - W sA sB sA lC",
    "B326 - W sA sB sA - / W lC - - -",
    "B327 - W sA sB sA - / W - lC - -",
    "B328 - W sA sB sA lC / W - - - -",
    "B329 - W sA sB sA lC / W u - - -",
    "B330 - W sA sB sA sA / W lC - - -",
    "B331 - W sB sA sB lC",
    "B332 - W sA sA sB lC",
    "B333 - W sA sB sB lC",
    "B334 - W sA sB sA lR",
    "B335 - W sA sB sA - / W lR - - -",
    "B336 - W sA sB sA - / W - lR - -",
    "B337 - W sA sB sA lR / W - - - -",
    "B338 - W sA sB sA lR / W u - - -",
    "B339 - W sA sB sA sA / W lR - - -",
    "B340 - W sB sA sB lR",
    "B341 - W sA sA sB lR",
    "B342 - W sA sB sB lR",
    "B343 - W sA sA sA -",
    "B344 - W sA sA sA - / W - - - -",
    "B345 - W sA sA sA - / C - - - -",
    "B346 - C sA sA sA -",
    "B347 - W - sA sA sA / C - - - -",
    "B348 - C - sA sA sA",
    "B349 - W sA sB sA -",
    "B350 - W sA sB sA - / W - - - -",
    "B351 - W sA sB sA - / C - - - -",
    "B352 - C sA sB sA -",
    "B353 - W - sA sB sA / C - - - -",
    "B354 - C - sA sB sA",
    "B355 - W sA sA sB -",
    "B356 - W sA sA sB - / W - - - -",
    "B357 - W sA sA sB - / C - - - -",
    "B358 - C sA sA sB -",
    "B359 - W - sA sA sB / C - - - -",
    "B360 - C - sA sA sB",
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
    printf("\ncpu/slow-store\n");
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
    printf("\ncpu/slow-store: Done.\n");
    for (;;) VSync(0);
}
