/*
 * bus/bus-cutmdec - dense code beside the MDEC's two channels together, cut off behind every word (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. One access moved through a transfer is right in the bus rules (bus-gapcpu, -gapdma, -gaptwo: 4,014 of 4,026 rows), dense blocks beside one are not (experiments/clockmap/dmaerr). A block cut behind each word shows the word at which the two part.
 * WHAT. bus/bus-cutmdec' harness and output, other blocks: 294 cuts of 26 of judge day's blocks (experiments/clockmap/dmaerr/mkcut.js). The words are as in hwtests/bus-blocks/main.cpp.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-cutmdec --quiet=6000`.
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
    "B001 0:32x1+1:32x1 C T - sB G / W lR lA H -",
    "B002 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB -",
    "B003 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB b",
    "B004 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB b / W - - - - / W lA - - -",
    "B005 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB b / W - - - - / W lA sA - -",
    "B006 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB b / W - - - - / W lA sA b -",
    "B007 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB b / W - - - - / W lA sA b - / C lA - - -",
    "B008 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB b / W - - - - / W lA sA b - / C lA - lB -",
    "B009 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB b / W - - - - / W lA sA b - / C lA - lB lA",
    "B010 1:32x1+0:32x1 W - - lD u / W G H - -",
    "B011 1:32x1+0:32x1 W - - lD u / W G H - sA",
    "B012 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA - - -",
    "B013 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB - -",
    "B014 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB -",
    "B015 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - -",
    "B016 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB - - -",
    "B017 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB - -",
    "B018 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR -",
    "B019 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA",
    "B020 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA / C sS - - -",
    "B021 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA / C sS u - -",
    "B022 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA / C sS u lA -",
    "B023 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA / C sS u lA lA",
    "B024 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA / C sS u lA lA / C lA - - -",
    "B025 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA / C sS u lA lA / C lA sG - -",
    "B026 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA / C sS u lA lA / C lA sG - sB",
    "B027 1:32x1+0:32x1 C - b G - / W lA H - -",
    "B028 1:32x1+0:32x1 C - b G - / W lA H - sG",
    "B029 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - - -",
    "B030 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA -",
    "B031 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA",
    "B032 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u - - -",
    "B033 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA - -",
    "B034 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA -",
    "B035 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b",
    "B036 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - - -",
    "B037 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA -",
    "B038 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA - - -",
    "B039 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T - -",
    "B040 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T u -",
    "B041 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T u - / C sA - - -",
    "B042 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T u - / C sA sB - -",
    "B043 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T u - / C sA sB lA -",
    "B044 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T u - / C sA sB lA - / W u - - -",
    "B045 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T u - / C sA sB lA - / W u - lA -",
    "B046 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T u - / C sA sB lA - / W u - lA sA",
    "B047 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H - -",
    "B048 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H lB -",
    "B049 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H lB sP",
    "B050 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H lB sP / W lP - - -",
    "B051 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H lB sP / W lP - lP -",
    "B052 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H lB sP / W lP - lP lA",
    "B053 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H lB sP / W lP - lP lA / W - - sS -",
    "B054 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H lB sP / W lP - lP lA / W - - sS lB",
    "B055 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - -",
    "B056 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA",
    "B057 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA - - -",
    "B058 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - -",
    "B059 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b - - -",
    "B060 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB - -",
    "B061 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T -",
    "B062 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t",
    "B063 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t / C - b - -",
    "B064 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t / C - b - - / W - lA - -",
    "B065 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t / C - b - - / W - lA lA -",
    "B066 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t / C - b - - / W - lA lA - / W lB - - -",
    "B067 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t / C - b - - / W - lA lA - / W lB sA - -",
    "B068 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t / C - b - - / W - lA lA - / W lB sA T -",
    "B069 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t / C - b - - / W - lA lA - / W lB sA T lA",
    "B070 1:32x1+0:32x1 C lR - lA sA / C G lA sA - / C - H - -",
    "B071 1:32x1+0:32x1 C lR - lA sA / C G lA sA - / C - H lA -",
    "B072 1:32x1+0:32x1 C lR - lA sA / C G lA sA - / C - H lA lB",
    "B073 1:32x1+0:32x1 C lR - lA sA / C G lA sA - / C - H lA lB / C - - sA -",
    "B074 1:32x1+0:32x1 C lR - lA sA / C G lA sA - / C - H lA lB / C - - sA lG",
    "B075 1:32x1+0:32x1 W lB lB u G / W - b H -",
    "B076 1:32x1+0:32x1 W lB lB u G / W - b H sB",
    "B077 1:32x1+0:32x1 W lB lB u G / W - b H sB / C t - - -",
    "B078 1:32x1+0:32x1 W lB lB u G / W - b H sB / C t - sB -",
    "B079 0:32x1+1:32x1 C G H - -",
    "B080 0:32x1+1:32x1 C G H sP -",
    "B081 0:32x1+1:32x1 C G H sP sA",
    "B082 0:32x1+1:32x1 C G H sP sA / W lA - - -",
    "B083 0:32x1+1:32x1 C G H sP sA / W lA lB - -",
    "B084 0:32x1+1:32x1 C G H sP sA / W lA lB lB -",
    "B085 0:32x1+1:32x1 C G H sP sA / W lA lB lB lR",
    "B086 0:32x1+1:32x1 C G H sP sA / W lA lB lB lR / C lB - - -",
    "B087 0:32x1+1:32x1 C G H sP sA / W lA lB lB lR / C lB lG - -",
    "B088 0:32x1+1:32x1 C G H sP sA / W lA lB lB lR / C lB lG - b",
    "B089 0:32x1+1:32x1 C G H sP sA / W lA lB lB lR / C lB lG - b / W lA - - -",
    "B090 0:32x1+1:32x1 C G H sP sA / W lA lB lB lR / C lB lG - b / W lA - - lA",
    "B091 0:32x1+1:32x1 W - sA lS G / C sA sB H -",
    "B092 0:32x1+1:32x1 W - sA lS G / C sA sB H lA",
    "B093 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB - -",
    "B094 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB -",
    "B095 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB lA",
    "B096 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB lA / W sA - - -",
    "B097 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB lA / W sA sA - -",
    "B098 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB lA / W sA sA lA -",
    "B099 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB lA / W sA sA lA sS",
    "B100 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB lA / W sA sA lA sS / C - lB - -",
    "B101 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB lA / W sA sA lA sS / C - lB u -",
    "B102 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H -",
    "B103 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA",
    "B104 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA / W t - - -",
    "B105 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA / W t u - -",
    "B106 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA / W t u lA -",
    "B107 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA / W t u lA sA",
    "B108 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA / W t u lA sA / C sB - - -",
    "B109 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA / W t u lA sA / C sB lA - -",
    "B110 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA / W t u lA sA / C sB lA - lA",
    "B111 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H - - -",
    "B112 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB - -",
    "B113 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA -",
    "B114 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG",
    "B115 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b - - -",
    "B116 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - -",
    "B117 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA - - -",
    "B118 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA - -",
    "B119 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA sA -",
    "B120 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA sA sA",
    "B121 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA sA sA / W lA - - -",
    "B122 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA sA sA / W lA sS - -",
    "B123 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA sA sA / W lA sS sB -",
    "B124 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA sA sA / W lA sS sB - / W - u - -",
    "B125 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA sA sA / W lA sS sB - / W - u - lA",
    "B126 1:32x1+0:32x1 W T sB G u / W u H - -",
    "B127 1:32x1+0:32x1 W T sB G u / W u H - lA",
    "B128 1:32x1+0:32x1 W T sB G u / W u H - lA / C lA - - -",
    "B129 1:32x1+0:32x1 W T sB G u / W u H - lA / C lA - - lA",
    "B130 1:32x1+0:32x1 W T sB G u / W u H - lA / C lA - - lA / C u - - -",
    "B131 1:32x1+0:32x1 W T sB G u / W u H - lA / C lA - - lA / C u lA - -",
    "B132 1:32x1+0:32x1 W T sB G u / W u H - lA / C lA - - lA / C u lA lA -",
    "B133 1:32x1+0:32x1 W T sB G u / W u H - lA / C lA - - lA / C u lA lA lA",
    "B134 1:32x1+0:32x1 W T sB G u / W u H - lA / C lA - - lA / C u lA lA lA / W - T - -",
    "B135 0:32x1+1:32x1 C G lB u b / W H - - -",
    "B136 0:32x1+1:32x1 C G lB u b / W H lA - -",
    "B137 0:32x1+1:32x1 C G lB u b / W H lA sA -",
    "B138 0:32x1+1:32x1 C G lB u b / W H lA sA - / C lA - - -",
    "B139 0:32x1+1:32x1 C G lB u b / W H lA sA - / C lA u - -",
    "B140 0:32x1+1:32x1 C G lB u b / W H lA sA - / C lA u - b",
    "B141 0:32x1+1:32x1 C G lB u b / W H lA sA - / C lA u - b / W lP - - -",
    "B142 0:32x1+1:32x1 C G lB u b / W H lA sA - / C lA u - b / W lP sS - -",
    "B143 0:32x1+1:32x1 C G lB u b / W H lA sA - / C lA u - b / W lP sS lA -",
    "B144 0:32x1+1:32x1 W lA - lR G / W b lB sB u / W H - - -",
    "B145 0:32x1+1:32x1 W lA - lR G / W b lB sB u / W H lB - -",
    "B146 0:32x1+1:32x1 W lA - lR G / W b lB sB u / W H lB T -",
    "B147 1:32x1+0:32x1 W - b G H",
    "B148 1:32x1+0:32x1 W - b G H / C lC - - -",
    "B149 1:32x1+0:32x1 W - b G H / C lC sA - -",
    "B150 1:32x1+0:32x1 W - b G H / C lC sA u -",
    "B151 1:32x1+0:32x1 W - b G H / C lC sA u b",
    "B152 1:32x1+0:32x1 W - b G H / C lC sA u b / W lA - - -",
    "B153 1:32x1+0:32x1 W - b G H / C lC sA u b / W lA - sS -",
    "B154 1:32x1+0:32x1 W - b G H / C lC sA u b / W lA - sS lG",
    "B155 1:32x1+0:32x1 W - b G H / C lC sA u b / W lA - sS lG / C - u - -",
    "B156 1:32x1+0:32x1 W - b G H / C lC sA u b / W lA - sS lG / C - u sA -",
    "B157 1:32x1+0:32x1 W - b G H / C lC sA u b / W lA - sS lG / C - u sA lA",
    "B158 0:32x1+1:32x1 C G - H -",
    "B159 0:32x1+1:32x1 C G - H lC",
    "B160 0:32x1+1:32x1 C G - H lC / C - lA - -",
    "B161 0:32x1+1:32x1 C G - H lC / C - lA lA -",
    "B162 0:32x1+1:32x1 C G - H lC / C - lA lA b",
    "B163 0:32x1+1:32x1 C G - H lC / C - lA lA b / W - sB - -",
    "B164 0:32x1+1:32x1 C G - H lC / C - lA lA b / W - sB lA -",
    "B165 0:32x1+1:32x1 C G - H lC / C - lA lA b / W - sB lA lA",
    "B166 0:32x1+1:32x1 C sB sA G lA / C lA sA H -",
    "B167 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA - - -",
    "B168 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA u - -",
    "B169 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA u - u",
    "B170 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA u - u / W lC - - -",
    "B171 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA u - u / W lC - sS -",
    "B172 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA u - u / W lC - sS - / C b - - -",
    "B173 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA u - u / W lC - sS - / C b sG - -",
    "B174 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA u - u / W lC - sS - / C b sG lA -",
    "B175 1:32x1+0:32x1 W b T G - / W lA - b H",
    "B176 1:32x1+0:32x1 W b T G - / W lA - b H / W - u - -",
    "B177 1:32x1+0:32x1 W b T G - / W lA - b H / W - u - lP",
    "B178 1:32x1+0:32x1 W b T G - / W lA - b H / W - u - lP / C lR - - -",
    "B179 1:32x1+0:32x1 W b T G - / W lA - b H / W - u - lP / C lR sA - -",
    "B180 1:32x1+0:32x1 W b T G - / W lA - b H / W - u - lP / C lR sA T -",
    "B181 1:32x1+0:32x1 W b T G - / W lA - b H / W - u - lP / C lR sA T sB",
    "B182 0:32x1+1:32x1 C G - H lB",
    "B183 0:32x1+1:32x1 C G - H lB / C lB - - -",
    "B184 0:32x1+1:32x1 C G - H lB / C lB lR - -",
    "B185 0:32x1+1:32x1 C G - H lB / C lB lR sA -",
    "B186 0:32x1+1:32x1 C G - H lB / C lB lR sA t",
    "B187 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA - - -",
    "B188 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u - -",
    "B189 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG -",
    "B190 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b",
    "B191 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP - - -",
    "B192 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t - -",
    "B193 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA -",
    "B194 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD",
    "B195 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC - - -",
    "B196 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA - -",
    "B197 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u -",
    "B198 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b",
    "B199 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - -",
    "B200 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG",
    "B201 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u - - -",
    "B202 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u lA - -",
    "B203 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u lA lA -",
    "B204 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u lA lA lS",
    "B205 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u lA lA lS / W sG - - -",
    "B206 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u lA lA lS / W sG sA - -",
    "B207 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u lA lA lS / W sG sA sA -",
    "B208 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u lA lA lS / W sG sA sA lR",
    "B209 0:32x1+1:32x1 C lA G lA - / W H - - -",
    "B210 0:32x1+1:32x1 C lA G lA - / W H sB - -",
    "B211 0:32x1+1:32x1 C lA G lA - / W H sB sA -",
    "B212 0:32x1+1:32x1 C lA G lA - / W H sB sA sA",
    "B213 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - - -",
    "B214 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR -",
    "B215 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA",
    "B216 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - -",
    "B217 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - sS",
    "B218 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - sS / W - sA - -",
    "B219 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - sS / W - sA u -",
    "B220 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - sS / W - sA u - / C - - lR -",
    "B221 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - sS / W - sA u - / C - - lR lB",
    "B222 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - sS / W - sA u - / C - - lR lB / C - - u -",
    "B223 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - sS / W - sA u - / C - - lR lB / C - - u lA",
    "B224 0:32x1+1:32x1 C lA - lA G / W H - - -",
    "B225 0:32x1+1:32x1 C lA - lA G / W H sA - -",
    "B226 0:32x1+1:32x1 C lA - lA G / W H sA - u",
    "B227 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - - -",
    "B228 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA -",
    "B229 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - - -",
    "B230 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG -",
    "B231 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA - - -",
    "B232 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA - -",
    "B233 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA -",
    "B234 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA",
    "B235 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - -",
    "B236 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA",
    "B237 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA / W T - - -",
    "B238 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA / W T sG - -",
    "B239 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA / W T sG lP -",
    "B240 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA / W T sG lP u",
    "B241 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA / W T sG lP u / C sB - - -",
    "B242 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA / W T sG lP u / C sB - lS -",
    "B243 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA / W T sG lP u / C sB - lS sA",
    "B244 0:32x1+1:32x1 W lS - T G / W lB sA H -",
    "B245 0:32x1+1:32x1 W lS - T G / W lB sA H - / W - b - -",
    "B246 0:32x1+1:32x1 W lS - T G / W lB sA H - / W - b lB -",
    "B247 0:32x1+1:32x1 W lS - T G / W lB sA H - / W - b lB lA",
    "B248 1:32x1+0:32x1 W lA G H -",
    "B249 1:32x1+0:32x1 W lA G H b",
    "B250 1:32x1+0:32x1 W lA G H b / C - u - -",
    "B251 1:32x1+0:32x1 W lA G H b / C - u t -",
    "B252 1:32x1+0:32x1 W lA G H b / C - u t lR",
    "B253 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - - -",
    "B254 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u -",
    "B255 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u",
    "B256 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA -",
    "B257 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA lB",
    "B258 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA lB / W - lS - -",
    "B259 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA lB / W - lS u -",
    "B260 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA lB / W - lS u sA",
    "B261 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA lB / W - lS u sA / W t - - -",
    "B262 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA lB / W - lS u sA / W t - u -",
    "B263 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA lB / W - lS u sA / W t - u lA",
    "B264 0:32x1+1:32x1 W lB lG lA G / C - t H -",
    "B265 0:32x1+1:32x1 W lB lG lA G / C - t H lA",
    "B266 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA -",
    "B267 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b",
    "B268 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - - -",
    "B269 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS -",
    "B270 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T",
    "B271 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG - - -",
    "B272 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB - -",
    "B273 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB u -",
    "B274 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB u lG",
    "B275 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB u lG / C - - T -",
    "B276 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB u lG / C - - T T",
    "B277 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB u lG / C - - T T / C - - u -",
    "B278 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB u lG / C - - T T / C - - u lD",
    "B279 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB u lG / C - - T T / C - - u lD / C b - - -",
    "B280 0:32x1+1:32x1 C lR G sA - / W sB H - -",
    "B281 0:32x1+1:32x1 C lR G sA - / W sB H - lA",
    "B282 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA -",
    "B283 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP - -",
    "B284 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP T -",
    "B285 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP T sP",
    "B286 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP T sP / C sB - - -",
    "B287 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP T sP / C sB sA - -",
    "B288 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP T sP / C sB sA - u",
    "B289 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP T sP / C sB sA - u / W - - sS -",
    "B290 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP T sP / C sB sA - u / W - - sS sB",
    "B291 0:32x1+1:32x1 W T G lB b / W T H - -",
    "B292 0:32x1+1:32x1 W T G lB b / W T H - - / C lA - - -",
    "B293 0:32x1+1:32x1 W T G lB b / W T H - - / C lA - u -",
    "B294 0:32x1+1:32x1 W T G lB b / W T H - - / C lA - u lS",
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
    printf("\nbus/bus-cutmdec\n");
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
    printf("\nbus/bus-cutmdec: Done.\n");
    for (;;) VSync(0);
}
