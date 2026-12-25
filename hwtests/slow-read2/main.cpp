/*
 * cpu/slow-read2 - a CPU read of a slow chip (the CD's index register, a BIOS word, an SPU register) beside a store, another read, a line fill and a reader. (2026-12-24, the cold-io session, AngryEmpath's project.)
 *
 * WHY. On judge day's 500 fresh blocks the CPU model had 52 of the 53 without a CD or ROM read right at every place of the refresh, and 13 of the 25 with one wrong (experiments/coldio/judge1): nobody had measured these two reads beside their neighbours.
 * WHAT. cpu/slow-read2' harness, no DMA: 466 blocks, a grid and those 14 blocks cut behind every word (experiments/coldio/slowread/build.js). A line of four words, C cold / W cached; lC lR lP the slow reads, the other words and the output as in hwtests/bus-blocks/main.cpp.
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
    "B001 - W lC - - -",
    "B002 - W lR - - -",
    "B003 - W lP - - -",
    "B004 - W lC u - -",
    "B005 - W lR u - -",
    "B006 - W lP u - -",
    "B007 - W lC - u -",
    "B008 - W lR - u -",
    "B009 - W lP - u -",
    "B010 - W lC - - u",
    "B011 - W lR - - u",
    "B012 - W lP - - u",
    "B013 - W lC - - - / W u - - -",
    "B014 - W lR - - - / W u - - -",
    "B015 - W lP - - - / W u - - -",
    "B016 - W lC - - - / W - u - -",
    "B017 - W lR - - - / W - u - -",
    "B018 - W lP - - - / W - u - -",
    "B019 - W lC b - -",
    "B020 - W lR b - -",
    "B021 - W lP b - -",
    "B022 - W sA lC - -",
    "B023 - W sA lR - -",
    "B024 - W sA lP - -",
    "B025 - W sA - lC -",
    "B026 - W sA - lR -",
    "B027 - W sA - lP -",
    "B028 - W sA - - lC",
    "B029 - W sA - - lR",
    "B030 - W sA - - lP",
    "B031 - W sA - - - / W lC - - -",
    "B032 - W sA - - - / W lR - - -",
    "B033 - W sA - - - / W lP - - -",
    "B034 - W sA sA lC -",
    "B035 - W sA sA lR -",
    "B036 - W sA sA lP -",
    "B037 - W sA sB lC -",
    "B038 - W sA sB lR -",
    "B039 - W sA sB lP -",
    "B040 - W sA sB - lC",
    "B041 - W sA sB - lR",
    "B042 - W sA sB - lP",
    "B043 - W sA sB sA lC",
    "B044 - W sA sB sA lR",
    "B045 - W sA sB sA lP",
    "B046 - W sD lC - -",
    "B047 - W sD lR - -",
    "B048 - W sD lP - -",
    "B049 - W sD - lC -",
    "B050 - W sD - lR -",
    "B051 - W sD - lP -",
    "B052 - W sD sD lC -",
    "B053 - W sD sD lR -",
    "B054 - W sD sD lP -",
    "B055 - W sP lC - -",
    "B056 - W sP lR - -",
    "B057 - W sP lP - -",
    "B058 - W sS lC - -",
    "B059 - W sS lR - -",
    "B060 - W sS lP - -",
    "B061 - W lC sA - -",
    "B062 - W lR sA - -",
    "B063 - W lP sA - -",
    "B064 - W lC - sA -",
    "B065 - W lR - sA -",
    "B066 - W lP - sA -",
    "B067 - W lC - - sA",
    "B068 - W lR - - sA",
    "B069 - W lP - - sA",
    "B070 - W lC sA sA -",
    "B071 - W lR sA sA -",
    "B072 - W lP sA sA -",
    "B073 - W lC sA sB -",
    "B074 - W lR sA sB -",
    "B075 - W lP sA sB -",
    "B076 - W lC sD - -",
    "B077 - W lR sD - -",
    "B078 - W lP sD - -",
    "B079 - W lC - sD -",
    "B080 - W lR - sD -",
    "B081 - W lP - sD -",
    "B082 - W lC sP - -",
    "B083 - W lR sP - -",
    "B084 - W lP sP - -",
    "B085 - W lC sS - -",
    "B086 - W lR sS - -",
    "B087 - W lP sS - -",
    "B088 - W lC sA u -",
    "B089 - W lR sA u -",
    "B090 - W lP sA u -",
    "B091 - W lA lC - -",
    "B092 - W lA lR - -",
    "B093 - W lA lP - -",
    "B094 - W lA - lC -",
    "B095 - W lA - lR -",
    "B096 - W lA - lP -",
    "B097 - W lA - - lC",
    "B098 - W lA - - lR",
    "B099 - W lA - - lP",
    "B100 - W lD lC - -",
    "B101 - W lD lR - -",
    "B102 - W lD lP - -",
    "B103 - W lD - lC -",
    "B104 - W lD - lR -",
    "B105 - W lD - lP -",
    "B106 - W lG lC - -",
    "B107 - W lG lR - -",
    "B108 - W lG lP - -",
    "B109 - W lS lC - -",
    "B110 - W lS lR - -",
    "B111 - W lS lP - -",
    "B112 - W lC lC - -",
    "B113 - W lR lR - -",
    "B114 - W lP lP - -",
    "B115 - W lC - lC -",
    "B116 - W lR - lR -",
    "B117 - W lP - lP -",
    "B118 - W lC lA - -",
    "B119 - W lR lA - -",
    "B120 - W lP lA - -",
    "B121 - W lC - lA -",
    "B122 - W lR - lA -",
    "B123 - W lP - lA -",
    "B124 - W lC - - lA",
    "B125 - W lR - - lA",
    "B126 - W lP - - lA",
    "B127 - W lC lA u -",
    "B128 - W lR lA u -",
    "B129 - W lP lA u -",
    "B130 - W lC - lA u",
    "B131 - W lR - lA u",
    "B132 - W lP - lA u",
    "B133 - W lC lD - -",
    "B134 - W lR lD - -",
    "B135 - W lP lD - -",
    "B136 - W lC - lD -",
    "B137 - W lR - lD -",
    "B138 - W lP - lD -",
    "B139 - W lC lG - -",
    "B140 - W lR lG - -",
    "B141 - W lP lG - -",
    "B142 - W lC lS - -",
    "B143 - W lR lS - -",
    "B144 - W lP lS - -",
    "B145 - W lC - - - / C - - - -",
    "B146 - W lR - - - / C - - - -",
    "B147 - W lP - - - / C - - - -",
    "B148 - W - lC - - / C - - - -",
    "B149 - W - lR - - / C - - - -",
    "B150 - W - lP - - / C - - - -",
    "B151 - W - - lC - / C - - - -",
    "B152 - W - - lR - / C - - - -",
    "B153 - W - - lP - / C - - - -",
    "B154 - W - - - lC / C - - - -",
    "B155 - W - - - lR / C - - - -",
    "B156 - W - - - lP / C - - - -",
    "B157 - W - - lC - / C u - - -",
    "B158 - W - - lR - / C u - - -",
    "B159 - W - - lP - / C u - - -",
    "B160 - W - - - lC / C u - - -",
    "B161 - W - - - lR / C u - - -",
    "B162 - W - - - lP / C u - - -",
    "B163 - W - - - lC / C sA - - -",
    "B164 - W - - - lR / C sA - - -",
    "B165 - W - - - lP / C sA - - -",
    "B166 - W - - - lC / C lA - - -",
    "B167 - W - - - lR / C lA - - -",
    "B168 - W - - - lP / C lA - - -",
    "B169 - W - - - lC / C lC - - -",
    "B170 - W - - - lR / C lR - - -",
    "B171 - W - - - lP / C lP - - -",
    "B172 - C lC - - -",
    "B173 - C lR - - -",
    "B174 - C lP - - -",
    "B175 - C - lC - -",
    "B176 - C - lR - -",
    "B177 - C - lP - -",
    "B178 - C - - lC -",
    "B179 - C - - lR -",
    "B180 - C - - lP -",
    "B181 - C - - - lC",
    "B182 - C - - - lR",
    "B183 - C - - - lP",
    "B184 - C lC u - -",
    "B185 - C lR u - -",
    "B186 - C lP u - -",
    "B187 - C - lC u -",
    "B188 - C - lR u -",
    "B189 - C - lP u -",
    "B190 - C lC - - - / C - - - -",
    "B191 - C lR - - - / C - - - -",
    "B192 - C lP - - - / C - - - -",
    "B193 - C - lC - - / C - - - -",
    "B194 - C - lR - - / C - - - -",
    "B195 - C - lP - - / C - - - -",
    "B196 - C - - lC - / C - - - -",
    "B197 - C - - lR - / C - - - -",
    "B198 - C - - lP - / C - - - -",
    "B199 - C - - - lC / C - - - -",
    "B200 - C - - - lR / C - - - -",
    "B201 - C - - - lP / C - - - -",
    "B202 - C sA lC - -",
    "B203 - C sA lR - -",
    "B204 - C sA lP - -",
    "B205 - C sA - lC -",
    "B206 - C sA - lR -",
    "B207 - C sA - lP -",
    "B208 - C lC sA - -",
    "B209 - C lR sA - -",
    "B210 - C lP sA - -",
    "B211 - C lC - sA -",
    "B212 - C lR - sA -",
    "B213 - C lP - sA -",
    "B214 - C lA lC - -",
    "B215 - C lA lR - -",
    "B216 - C lA lP - -",
    "B217 - C lA - lC -",
    "B218 - C lA - lR -",
    "B219 - C lA - lP -",
    "B220 - C lC lA - -",
    "B221 - C lR lA - -",
    "B222 - C lP lA - -",
    "B223 - C lC - lA -",
    "B224 - C lR - lA -",
    "B225 - C lP - lA -",
    "B226 - C sA - - - / C lC - - -",
    "B227 - C sA - - - / C lR - - -",
    "B228 - C sA - - - / C lP - - -",
    "B229 - C lA - - - / C lC - - -",
    "B230 - C lA - - - / C lR - - -",
    "B231 - C lA - - - / C lP - - -",
    "B232 - C - - - sA / C lC - - -",
    "B233 - C - - - sA / C lR - - -",
    "B234 - C - - - sA / C lP - - -",
    "B235 - C - - - lC / C sA - - -",
    "B236 - C - - - lR / C sA - - -",
    "B237 - C - - - lP / C sA - - -",
    "B238 - C - - - lC / C lA - - -",
    "B239 - C - - - lR / C lA - - -",
    "B240 - C - - - lP / C lA - - -",
    "B241 - C lA - - -",
    "B242 - C lA - - lA",
    "B243 - C lA - - lA / W - - - b",
    "B244 - C lA - - lA / W - - - b / W sA - - -",
    "B245 - C lA - - lA / W - - - b / W sA lR - -",
    "B246 - C lA - - lA / W - - - b / W sA lR sA -",
    "B247 - C lA - - lA / W - - - b / W sA lR sA sA",
    "B248 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - - -",
    "B249 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB -",
    "B250 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T - - -",
    "B251 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA - -",
    "B252 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB -",
    "B253 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA",
    "B254 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - - -",
    "B255 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T -",
    "B256 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS",
    "B257 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS / W lR - - -",
    "B258 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS / W lR - b -",
    "B259 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS / W lR - b sB",
    "B260 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS / W lR - b sB / W lA - - -",
    "B261 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS / W lR - b sB / W lA lB - -",
    "B262 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS / W lR - b sB / W lA lB lG -",
    "B263 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS / W lR - b sB / W lA lB lG u",
    "B264 - W - sA - -",
    "B265 - W - sA lC -",
    "B266 - W - sA lC lB",
    "B267 - W - sA lC lB / W - lS - -",
    "B268 - W - sA lC lB / W - lS - u",
    "B269 - W - sA lC lB / W - lS - u / C u - - -",
    "B270 - W - sA lC lB / W - lS - u / C u lA - -",
    "B271 - W - sA lC lB / W - lS - u / C u lA - lA",
    "B272 - W lB - - -",
    "B273 - W lB b - -",
    "B274 - W lB b lD -",
    "B275 - W lB b lD b",
    "B276 - W lB b lD b / C sA - - -",
    "B277 - W lB b lD b / C sA sA - -",
    "B278 - W lB b lD b / C sA sA sA -",
    "B279 - W lB b lD b / C sA sA sA lB",
    "B280 - W lB b lD b / C sA sA sA lB / W - - lR -",
    "B281 - W lB b lD b / C sA sA sA lB / W - - lR lA",
    "B282 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA - -",
    "B283 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T -",
    "B284 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u",
    "B285 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I - -",
    "B286 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB -",
    "B287 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I",
    "B288 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - -",
    "B289 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - u",
    "B290 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - u / C lB - - -",
    "B291 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - u / C lB sS - -",
    "B292 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - u / C lB sS u -",
    "B293 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - u / C lB sS u - / C sA - - -",
    "B294 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - u / C lB sS u - / C sA lG - -",
    "B295 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - u / C lB sS u - / C sA lG lB -",
    "B296 - C lB - - -",
    "B297 - C lB u - -",
    "B298 - C lB u lB -",
    "B299 - C lB u lB lB",
    "B300 - C lB u lB lB / W lD - - -",
    "B301 - C lB u lB lB / W lD lA - -",
    "B302 - C lB u lB lB / W lD lA sA -",
    "B303 - C lB u lB lB / W lD lA sA lA",
    "B304 - C lB u lB lB / W lD lA sA lA / W sB - - -",
    "B305 - C lB u lB lB / W lD lA sA lA / W sB - b -",
    "B306 - C lB u lB lB / W lD lA sA lA / W sB - b sB",
    "B307 - C lB u lB lB / W lD lA sA lA / W sB - b sB / W lC - - -",
    "B308 - C lB u lB lB / W lD lA sA lA / W sB - b sB / W lC sB - -",
    "B309 - C lB u lB lB / W lD lA sA lA / W sB - b sB / W lC sB - lS",
    "B310 - W lA - - -",
    "B311 - W lA lA - -",
    "B312 - W lA lA - - / W lA - - -",
    "B313 - W lA lA - - / W lA b - -",
    "B314 - W lA lA - - / W lA b lB -",
    "B315 - W lA lA - - / W lA b lB - / W b - - -",
    "B316 - W lA lA - - / W lA b lB - / W b - u -",
    "B317 - W lA lA - - / W lA b lB - / W b - u sA",
    "B318 - W lA lA - - / W lA b lB - / W b - u sA / W lC - - -",
    "B319 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS - -",
    "B320 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS lB -",
    "B321 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS lB u",
    "B322 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS lB u / C - lA - -",
    "B323 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS lB u / C - lA lG -",
    "B324 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS lB u / C - lA lG lB",
    "B325 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS lB u / C - lA lG lB / W - - - - / W - sA - -",
    "B326 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS lB u / C - lA lG lB / W - - - - / W - sA lB -",
    "B327 - W lA lA - u",
    "B328 - W lA lA - u / C - T - -",
    "B329 - W lA lA - u / C - T lA -",
    "B330 - W lA lA - u / C - T lA - / W lR - - -",
    "B331 - W lA lA - u / C - T lA - / W lR - lA -",
    "B332 - W lA lA - u / C - T lA - / W lR - lA b",
    "B333 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - -",
    "B334 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - lA",
    "B335 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - lA / W u - - -",
    "B336 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - lA / W u sA - -",
    "B337 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - lA / W u sA u -",
    "B338 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - lA / W u sA u lR",
    "B339 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - lA / W u sA u lR / W - - I -",
    "B340 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - lA / W u sA u lR / W - - I lA",
    "B341 - C sB - - -",
    "B342 - C sB - lC -",
    "B343 - C sB - lC lB",
    "B344 - C sB - lC lB / W sA - - -",
    "B345 - C sB - lC lB / W sA - lB -",
    "B346 - C sB - lC lB / W sA - lB lA",
    "B347 - C sB - lC lB / W sA - lB lA / W sA - - -",
    "B348 - C sB - lC lB / W sA - lB lA / W sA I - -",
    "B349 - C sB - lC lB / W sA - lB lA / W sA I sA -",
    "B350 - C sB - lC lB / W sA - lB lA / W sA I sA lB",
    "B351 - C sB - lC lB / W sA - lB lA / W sA I sA lB / C u - - -",
    "B352 - C sB - lC lB / W sA - lB lA / W sA I sA lB / C u lB - -",
    "B353 - C sB - lC lB / W sA - lB lA / W sA I sA lB / C u lB lD -",
    "B354 - C sB - lC lB / W sA - lB lA / W sA I sA lB / C u lB lD sB",
    "B355 - C sA - - -",
    "B356 - C sA sA - -",
    "B357 - C sA sA lR -",
    "B358 - C sA sA lR - / W sB - - -",
    "B359 - C sA sA lR - / W sB sB - -",
    "B360 - C sA sA lR - / W sB sB u -",
    "B361 - C sA sA lR - / W sB sB u - / C sA - - -",
    "B362 - C sA sA lR - / W sB sB u - / C sA u - -",
    "B363 - C sA sA lR - / W sB sB u - / C sA u - - / W I - - -",
    "B364 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS - -",
    "B365 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS lA -",
    "B366 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS lA - / W - - lA -",
    "B367 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS lA - / W - - lA sA",
    "B368 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS lA - / W - - lA sA / W lA - - -",
    "B369 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS lA - / W - - lA sA / W lA - lA -",
    "B370 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS lA - / W - - lA sA / W lA - lA - / W lA - - -",
    "B371 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS lA - / W - - lA sA / W lA - lA - / W lA - lA -",
    "B372 - C lA u - -",
    "B373 - C lA u - T",
    "B374 - C lA u - T / W lA - - -",
    "B375 - C lA u - T / W lA lB - -",
    "B376 - C lA u - T / W lA lB sP -",
    "B377 - C lA u - T / W lA lB sP lP",
    "B378 - C lA u - T / W lA lB sP lP / W sP - - -",
    "B379 - C lA u - T / W lA lB sP lP / W sP sA - -",
    "B380 - C lA u - T / W lA lB sP lP / W sP sA - sA",
    "B381 - W - - lA -",
    "B382 - W - - lA T",
    "B383 - W - - lA T / W sA - - -",
    "B384 - W - - lA T / W sA lA - -",
    "B385 - W - - lA T / W sA lA lG -",
    "B386 - W - - lA T / W sA lA lG - / C lA - - -",
    "B387 - W - - lA T / W sA lA lG - / C lA lA - -",
    "B388 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA - -",
    "B389 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b -",
    "B390 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA",
    "B391 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA - -",
    "B392 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA -",
    "B393 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB",
    "B394 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA - - -",
    "B395 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR - -",
    "B396 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR sB -",
    "B397 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR sB sB",
    "B398 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR sB sB / W b - - -",
    "B399 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR sB sB / W b - lB -",
    "B400 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR sB sB / W b - lB u",
    "B401 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR sB sB / W b - lB u / W sA - - -",
    "B402 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR sB sB / W b - lB u / W sA lA - -",
    "B403 - C sA - lR - / W - b - -",
    "B404 - C sA - lR - / W - b - lA",
    "B405 - C sA - lR - / W - b - lA / W b - - -",
    "B406 - C sA - lR - / W - b - lA / W b - - lA",
    "B407 - C sA - lR - / W - b - lA / W b - - lA / W - lD - -",
    "B408 - C sA - lR - / W - b - lA / W b - - lA / W - lD u -",
    "B409 - C sA - lR - / W - b - lA / W b - - lA / W - lD u lB",
    "B410 - W lA - - lB",
    "B411 - W lA - - lB / W - - lA -",
    "B412 - W lA - - lB / W - - lA - / C - sG - -",
    "B413 - W lA - - lB / W - - lA - / C - sG lA -",
    "B414 - W lA - - lB / W - - lA - / C - sG lA u",
    "B415 - W lA - - lB / W - - lA - / C - sG lA u / W sB - - -",
    "B416 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - -",
    "B417 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA",
    "B418 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA - - -",
    "B419 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB - -",
    "B420 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS -",
    "B421 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS lA",
    "B422 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS lA / C lA - - -",
    "B423 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS lA / C lA - - sA",
    "B424 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS lA / C lA - - sA / W - u - -",
    "B425 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS lA / C lA - - sA / W - u T -",
    "B426 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS lA / C lA - - sA / W - u T lS",
    "B427 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS lA / C lA - - sA / W - u T lS / C - sB - -",
    "B428 - C lA sA - -",
    "B429 - C lA sA - - / W sA - - -",
    "B430 - C lA sA - - / W sA sD - -",
    "B431 - C lA sA - - / W sA sD - I",
    "B432 - C lA sA - - / W sA sD - I / W - b - -",
    "B433 - C lA sA - - / W sA sD - I / W - b sA -",
    "B434 - C lA sA - - / W sA sD - I / W - b sA lA",
    "B435 - C lA sA - - / W sA sD - I / W - b sA lA / C lC - - -",
    "B436 - C lA sA - - / W sA sD - I / W - b sA lA / C lC - sS -",
    "B437 - C lA sA - - / W sA sD - I / W - b sA lA / C lC - sS lA",
    "B438 - C lA sA - - / W sA sD - I / W - b sA lA / C lC - sS lA / W lA - - -",
    "B439 - C lA sA - - / W sA sD - I / W - b sA lA / C lC - sS lA / W lA lB - -",
    "B440 - C lA sA - - / W sA sD - I / W - b sA lA / C lC - sS lA / W lA lB u -",
    "B441 - C lA sA - - / W sA sD - I / W - b sA lA / C lC - sS lA / W lA lB u u",
    "B442 - W sB - - -",
    "B443 - W sB - - - / W - sA - -",
    "B444 - W sB - - - / W - sA sG -",
    "B445 - W sB - - - / W - sA sG sA",
    "B446 - W sB - - - / W - sA sG sA / C lA - - -",
    "B447 - W sB - - - / W - sA sG sA / C lA - lR -",
    "B448 - W sB - - - / W - sA sG sA / C lA - lR sA",
    "B449 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG - - -",
    "B450 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA - -",
    "B451 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA -",
    "B452 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA",
    "B453 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP - - -",
    "B454 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - -",
    "B455 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b - - -",
    "B456 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG - -",
    "B457 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u -",
    "B458 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u",
    "B459 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB - - -",
    "B460 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB sA - -",
    "B461 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB sA b -",
    "B462 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB sA b lA",
    "B463 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB sA b lA / C sA - - -",
    "B464 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB sA b lA / C sA b - -",
    "B465 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB sA b lA / C sA b lD -",
    "B466 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB sA b lA / C sA b lD sB",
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
    printf("\ncpu/slow-read2\n");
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
    printf("\ncpu/slow-read2: Done.\n");
    for (;;) VSync(0);
}
