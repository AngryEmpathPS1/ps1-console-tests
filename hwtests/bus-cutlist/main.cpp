/*
 * bus/bus-cutlist - dense code beside a GPU linked list, cut off behind every word (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. One access moved through a transfer is right in the bus rules (bus-gapcpu, -gapdma, -gaptwo: 4,014 of 4,026 rows), dense blocks beside one are not (experiments/clockmap/dmaerr). A block cut behind each word shows the word at which the two part.
 * WHAT. bus/bus-cutlist' harness and output, other blocks: 440 cuts of 31 of judge day's blocks (experiments/clockmap/dmaerr/mkcut.js). The words are as in hwtests/bus-blocks/main.cpp.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-cutlist --quiet=6000`.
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
    "B001 2l:3x9 C lA b - G",
    "B002 2l:3x9 C lA b - G / W lD - - -",
    "B003 2l:3x9 C lA b - G / W lD - sA -",
    "B004 2l:3x9 C lA b - G / W lD - sA u",
    "B005 2l:3x9 C lA b - G / W lD - sA u / C u - - -",
    "B006 2l:3x9 C lA b - G / W lD - sA u / C u - t -",
    "B007 2l:3x9 C lA b - G / W lD - sA u / C u - t sD",
    "B008 2l:3x9 C lA b - G / W lD - sA u / C u - t sD / W lA - - -",
    "B009 2l:3x9 C lA b - G / W lD - sA u / C u - t sD / W lA - - lA",
    "B010 2l:6x1 C - - lA - / W G - - -",
    "B011 2l:6x1 C - - lA - / W G - T -",
    "B012 2l:6x1 C - - lA - / W G - T lB",
    "B013 2l:6x1 C - - lA - / W G - T lB / C lA - - -",
    "B014 2l:6x1 C - - lA - / W G - T lB / C lA lA - -",
    "B015 2l:6x1 C - - lA - / W G - T lB / C lA lA lS -",
    "B016 2l:6x1 C - - lA - / W G - T lB / C lA lA lS - / W u - - -",
    "B017 2l:6x1 C - - lA - / W G - T lB / C lA lA lS - / W u sA - -",
    "B018 2l:6x1 C - - lA - / W G - T lB / C lA lA lS - / W u sA u -",
    "B019 2l:6x1 C - - lA - / W G - T lB / C lA lA lS - / W u sA u sA",
    "B020 2l:7x5 C - G - -",
    "B021 2l:7x5 C - G lA -",
    "B022 2l:7x5 C - G lA - / W b - - -",
    "B023 2l:7x5 C - G lA - / W b - lA -",
    "B024 2l:7x5 C - G lA - / W b - lA - / C - lS - -",
    "B025 2l:7x5 C - G lA - / W b - lA - / C - lS - sA",
    "B026 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA - - -",
    "B027 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b - -",
    "B028 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u -",
    "B029 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - - -",
    "B030 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I -",
    "B031 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA",
    "B032 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA - - -",
    "B033 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA u - -",
    "B034 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA u sA -",
    "B035 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA u sA - / W - - sB -",
    "B036 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA u sA - / W - - sB sA",
    "B037 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA u sA - / W - - sB sA / C b - - -",
    "B038 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA u sA - / W - - sB sA / C b sA - -",
    "B039 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA u sA - / W - - sB sA / C b sA lP -",
    "B040 2l:6x4 W G - - -",
    "B041 2l:6x4 W G - - - / W lA - - -",
    "B042 2l:6x4 W G - - - / W lA b - -",
    "B043 2l:6x4 W G - - - / W lA b sD -",
    "B044 2l:6x4 W G - - - / W lA b sD sB",
    "B045 2l:6x4 W G - - - / W lA b sD sB / C sA - - -",
    "B046 2l:6x4 W G - - - / W lA b sD sB / C sA I - -",
    "B047 2l:6x4 W G - - - / W lA b sD sB / C sA I lA -",
    "B048 2l:6x4 W G - - - / W lA b sD sB / C sA I lA sS",
    "B049 2l:6x4 W G - - - / W lA b sD sB / C sA I lA sS / W sB - - -",
    "B050 2l:6x4 W G - - - / W lA b sD sB / C sA I lA sS / W sB lR - -",
    "B051 2l:6x4 W G - - - / W lA b sD sB / C sA I lA sS / W sB lR lA -",
    "B052 2l:1x9 W lA - u G",
    "B053 2l:1x9 W lA - u G / C - - - lC",
    "B054 2l:1x9 W lA - u G / C - - - lC / C - - - b",
    "B055 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG - - -",
    "B056 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b - -",
    "B057 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR -",
    "B058 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T",
    "B059 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - - -",
    "B060 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA -",
    "B061 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA b",
    "B062 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA b / W - b - -",
    "B063 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA b / W - b lA -",
    "B064 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA b / W - b lA lP",
    "B065 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA b / W - b lA lP / W u - - -",
    "B066 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA b / W - b lA lP / W u - lA -",
    "B067 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA b / W - b lA lP / W u - lA lB",
    "B068 2l:8x12 C sA lB lA - / W G - - -",
    "B069 2l:8x12 C sA lB lA - / W G - b -",
    "B070 2l:8x12 C sA lB lA - / W G - b lB",
    "B071 2l:8x12 C sA lB lA - / W G - b lB / W lA - - -",
    "B072 2l:8x12 C sA lB lA - / W G - b lB / W lA lA - -",
    "B073 2l:8x12 C sA lB lA - / W G - b lB / W lA lA - sB",
    "B074 2l:7x0 C G - - -",
    "B075 2l:7x0 C G - sB -",
    "B076 2l:7x0 C G - sB lA",
    "B077 2l:7x0 C G - sB lA / W - sA - -",
    "B078 2l:7x0 C G - sB lA / W - sA - sA",
    "B079 2l:7x0 C G - sB lA / W - sA - sA / W sB - - -",
    "B080 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA",
    "B081 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T - -",
    "B082 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA -",
    "B083 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC",
    "B084 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA - - -",
    "B085 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u - -",
    "B086 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u sA -",
    "B087 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u sA - / W lA - - -",
    "B088 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u sA - / W lA sA - -",
    "B089 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u sA - / W lA sA b -",
    "B090 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u sA - / W lA sA b - / W - sB - -",
    "B091 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u sA - / W lA sA b - / W - sB I -",
    "B092 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u sA - / W lA sA b - / W - sB I lA",
    "B093 2l:8x9 C lB u G -",
    "B094 2l:8x9 C lB u G lP",
    "B095 2l:8x9 C lB u G lP / W T - - -",
    "B096 2l:8x9 C lB u G lP / W T lG - -",
    "B097 2l:8x9 C lB u G lP / W T lG lA -",
    "B098 2l:8x9 C lB u G lP / W T lG lA lB",
    "B099 2l:8x9 C lB u G lP / W T lG lA lB / W sA - - -",
    "B100 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA - -",
    "B101 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b -",
    "B102 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA",
    "B103 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - - -",
    "B104 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA -",
    "B105 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u - - -",
    "B106 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA - -",
    "B107 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB -",
    "B108 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA - - -",
    "B109 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA lA - -",
    "B110 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA lA lA -",
    "B111 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA lA lA lA",
    "B112 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA lA lA lA / W u - - -",
    "B113 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA lA lA lA / W u - - T",
    "B114 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA lA lA lA / W u - - T / C - lB - -",
    "B115 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA lA lA lA / W u - - T / C - lB - T",
    "B116 2l:2x0 W t sS G -",
    "B117 2l:2x0 W t sS G b",
    "B118 2l:2x0 W t sS G b / C lA - - -",
    "B119 2l:2x0 W t sS G b / C lA lR - -",
    "B120 2l:2x0 W t sS G b / C lA lR b -",
    "B121 2l:2x0 W t sS G b / C lA lR b - / C - sA - -",
    "B122 2l:2x0 W t sS G b / C lA lR b - / C - sA lA -",
    "B123 2l:8x5 C lB G - -",
    "B124 2l:8x5 C lB G lA -",
    "B125 2l:8x5 C lB G lA u",
    "B126 2l:8x5 C lB G lA u / W t - - -",
    "B127 2l:8x5 C lB G lA u / W t - sA -",
    "B128 2l:8x5 C lB G lA u / W t - sA lB",
    "B129 2l:8x5 C lB G lA u / W t - sA lB / W sD - - -",
    "B130 2l:8x5 C lB G lA u / W t - sA lB / W sD - t -",
    "B131 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA",
    "B132 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - - -",
    "B133 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS -",
    "B134 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS u",
    "B135 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS u / W - - lA -",
    "B136 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS u / W - - lA sB",
    "B137 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS u / W - - lA sB / C b - - -",
    "B138 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS u / W - - lA sB / C b lC - -",
    "B139 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS u / W - - lA sB / C b lC lC -",
    "B140 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS u / W - - lA sB / C b lC lC sB",
    "B141 2l:8x0 W lA lA G -",
    "B142 2l:8x0 W lA lA G lA",
    "B143 2l:8x0 W lA lA G lA / C b - - -",
    "B144 2l:8x0 W lA lA G lA / C b sP - -",
    "B145 2l:8x0 W lA lA G lA / C b sP - - / W lB - - -",
    "B146 2l:8x0 W lA lA G lA / C b sP - - / W lB - lA -",
    "B147 2l:8x0 W lA lA G lA / C b sP - - / W lB - lA lG",
    "B148 2l:8x0 W lA lA G lA / C b sP - - / W lB - lA lG / C - - u -",
    "B149 2l:8x0 W lA lA G lA / C b sP - - / W lB - lA lG / C - - u - / W - - sB -",
    "B150 2l:8x0 W lA lA G lA / C b sP - - / W lB - lA lG / C - - u - / W - - sB u",
    "B151 2l:4x0 W lA - G -",
    "B152 2l:4x0 W lA - G b",
    "B153 2l:4x0 W lA - G b / W sA - - -",
    "B154 2l:4x0 W lA - G b / W sA - T -",
    "B155 2l:4x0 W lA - G b / W sA - T u",
    "B156 2l:4x0 W lA - G b / W sA - T u / C - lA - -",
    "B157 2l:4x0 W lA - G b / W sA - T u / C - lA lA -",
    "B158 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA",
    "B159 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA / C sA - - -",
    "B160 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA / C sA lA - -",
    "B161 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA / C sA lA - lA",
    "B162 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA / C sA lA - lA / W lA - - -",
    "B163 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA / C sA lA - lA / W lA t - -",
    "B164 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA / C sA lA - lA / W lA t T -",
    "B165 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA / C sA lA - lA / W lA t T lA",
    "B166 2l:5x9 C G - - -",
    "B167 2l:5x9 C G - sA -",
    "B168 2l:5x9 C G - sA sB",
    "B169 2l:5x9 C G - sA sB / W lA - - -",
    "B170 2l:5x9 C G - sA sB / W lA T - -",
    "B171 2l:5x9 C G - sA sB / W lA T sA -",
    "B172 2l:5x9 C G - sA sB / W lA T sA sA",
    "B173 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - -",
    "B174 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR - - -",
    "B175 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA - -",
    "B176 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB -",
    "B177 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b",
    "B178 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA - - -",
    "B179 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA t - -",
    "B180 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA t sA -",
    "B181 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA t sA sB",
    "B182 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA t sA sB / W sD - - -",
    "B183 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA t sA sB / W sD sB - -",
    "B184 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA t sA sB / W sD sB lD -",
    "B185 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA t sA sB / W sD sB lD lA",
    "B186 2l:8x0 W sA G - -",
    "B187 2l:8x0 W sA G - lA",
    "B188 2l:8x0 W sA G - lA / W lC - - -",
    "B189 2l:8x0 W sA G - lA / W lC lA - -",
    "B190 2l:8x0 W sA G - lA / W lC lA - - / C lA - - -",
    "B191 2l:8x0 W sA G - lA / W lC lA - - / C lA lA - -",
    "B192 2l:8x0 W sA G - lA / W lC lA - - / C lA lA lA -",
    "B193 2l:8x0 W sA G - lA / W lC lA - - / C lA lA lA sA",
    "B194 2l:4x12 C sB sA lA G",
    "B195 2l:4x12 C sB sA lA G / W sA - - -",
    "B196 2l:4x12 C sB sA lA G / W sA sA - -",
    "B197 2l:4x12 C sB sA lA G / W sA sA lB -",
    "B198 2l:4x12 C sB sA lA G / W sA sA lB t",
    "B199 2l:4x12 C sB sA lA G / W sA sA lB t / W lA - - -",
    "B200 2l:4x12 C sB sA lA G / W sA sA lB t / W lA lR - -",
    "B201 2l:4x12 C sB sA lA G / W sA sA lB t / W lA lR lP -",
    "B202 2l:4x12 C sB sA lA G / W sA sA lB t / W lA lR lP - / W - - - lA",
    "B203 2l:4x12 C sB sA lA G / W sA sA lB t / W lA lR lP - / W - - - lA / C lG - - -",
    "B204 2l:4x12 C sB sA lA G / W sA sA lB t / W lA lR lP - / W - - - lA / C lG - sA -",
    "B205 2l:4x12 C sB sA lA G / W sA sA lB t / W lA lR lP - / W - - - lA / C lG - sA T",
    "B206 2l:4x12 C sB sA lA G / W sA sA lB t / W lA lR lP - / W - - - lA / C lG - sA T / C u - - -",
    "B207 2l:3x5 W G - - -",
    "B208 2l:3x5 W G sA - -",
    "B209 2l:3x5 W G sA lS -",
    "B210 2l:3x5 W G sA lS u",
    "B211 2l:3x5 W G sA lS u / W sA - - -",
    "B212 2l:3x5 W G sA lS u / W sA b - -",
    "B213 2l:3x5 W G sA lS u / W sA b sP -",
    "B214 2l:3x5 W G sA lS u / W sA b sP lG",
    "B215 2l:3x5 W G sA lS u / W sA b sP lG / W lS - - -",
    "B216 2l:3x5 W G sA lS u / W sA b sP lG / W lS sB - -",
    "B217 2l:3x5 W G sA lS u / W sA b sP lG / W lS sB u -",
    "B218 2l:3x5 W G sA lS u / W sA b sP lG / W lS sB u - / C lA - - -",
    "B219 2l:3x5 W G sA lS u / W sA b sP lG / W lS sB u - / C lA - sB -",
    "B220 2l:3x5 W G sA lS u / W sA b sP lG / W lS sB u - / C lA - sB - / C sB - - -",
    "B221 2l:3x5 W G sA lS u / W sA b sP lG / W lS sB u - / C lA - sB - / C sB - - lA",
    "B222 2l:5x0 W - - G -",
    "B223 2l:5x0 W - - G lA",
    "B224 2l:5x0 W - - G lA / C u - - -",
    "B225 2l:5x0 W - - G lA / C u b - -",
    "B226 2l:5x0 W - - G lA / C u b lB -",
    "B227 2l:5x0 W - - G lA / C u b lB sA",
    "B228 2l:5x0 W - - G lA / C u b lB sA / W T - - -",
    "B229 2l:5x0 W - - G lA / C u b lB sA / W T sA - -",
    "B230 2l:5x0 W - - G lA / C u b lB sA / W T sA lA -",
    "B231 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA",
    "B232 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T - - -",
    "B233 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I - -",
    "B234 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB -",
    "B235 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB - / C - T - -",
    "B236 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB - / C - T lA -",
    "B237 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB - / C - T lA sB",
    "B238 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB - / C - T lA sB / W T - - -",
    "B239 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB - / C - T lA sB / W T - lB -",
    "B240 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB - / C - T lA sB / W T - lB - / W lB - - -",
    "B241 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB - / C - T lA sB / W T - lB - / W lB - - sA",
    "B242 2l:5x9 W - sA G -",
    "B243 2l:5x9 W - sA G lS",
    "B244 2l:5x9 W - sA G lS / W sA - - -",
    "B245 2l:5x9 W - sA G lS / W sA lB - -",
    "B246 2l:5x9 W - sA G lS / W sA lB sA -",
    "B247 2l:5x9 W - sA G lS / W sA lB sA sB",
    "B248 2l:5x9 W - sA G lS / W sA lB sA sB / C b - - -",
    "B249 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB - -",
    "B250 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA -",
    "B251 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA",
    "B252 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA / W - lA - -",
    "B253 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA / W - lA u -",
    "B254 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA / W - lA u u",
    "B255 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA / W - lA u u / C b - - -",
    "B256 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA / W - lA u u / C b sA - -",
    "B257 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA / W - lA u u / C b sA lB -",
    "B258 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA / W - lA u u / C b sA lB lP",
    "B259 2l:1x4 C sA T lB G",
    "B260 2l:1x4 C sA T lB G / C - - - - / W lC - - -",
    "B261 2l:1x4 C sA T lB G / C - - - - / W lC sD - -",
    "B262 2l:1x4 C sA T lB G / C - - - - / W lC sD lS -",
    "B263 2l:1x4 C sA T lB G / C - - - - / W lC sD lS lA",
    "B264 2l:1x4 C sA T lB G / C - - - - / W lC sD lS lA / W - b - -",
    "B265 2l:1x4 C sA T lB G / C - - - - / W lC sD lS lA / W - b u -",
    "B266 2l:1x4 C sA T lB G / C - - - - / W lC sD lS lA / W - b u lA",
    "B267 2l:6x9 W lG - G -",
    "B268 2l:6x9 W lG - G - / C lB - - -",
    "B269 2l:6x9 W lG - G - / C lB sS - -",
    "B270 2l:6x9 W lG - G - / C lB sS sA -",
    "B271 2l:6x9 W lG - G - / C lB sS sA lA",
    "B272 2l:6x9 W lG - G - / C lB sS sA lA / W lS - - -",
    "B273 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA -",
    "B274 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA",
    "B275 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - -",
    "B276 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP -",
    "B277 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB",
    "B278 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA - - -",
    "B279 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB - -",
    "B280 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u -",
    "B281 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u lB",
    "B282 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u lB / C T - - -",
    "B283 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u lB / C T sA - -",
    "B284 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u lB / C T sA lA -",
    "B285 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u lB / C T sA lA b",
    "B286 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u lB / C T sA lA b / C - b - -",
    "B287 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u lB / C T sA lA b / C - b lA -",
    "B288 2l:6x4 W sA G - -",
    "B289 2l:6x4 W sA G lA -",
    "B290 2l:6x4 W sA G lA lA",
    "B291 2l:6x4 W sA G lA lA / W u - - -",
    "B292 2l:6x4 W sA G lA lA / W u u - -",
    "B293 2l:6x4 W sA G lA lA / W u u - - / C lG - - -",
    "B294 2l:6x4 W sA G lA lA / W u u - - / C lG b - -",
    "B295 2l:6x4 W sA G lA lA / W u u - - / C lG b T -",
    "B296 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB",
    "B297 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB / W sA - - -",
    "B298 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB / W sA sD - -",
    "B299 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB / W sA sD lB -",
    "B300 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB / W sA sD lB lA",
    "B301 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB / W sA sD lB lA / C sA - - -",
    "B302 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB / W sA sD lB lA / C sA lG - -",
    "B303 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB / W sA sD lB lA / C sA lG - sA",
    "B304 2l:5x0 C sA G - -",
    "B305 2l:5x0 C sA G lB -",
    "B306 2l:5x0 C sA G lB u",
    "B307 2l:5x0 C sA G lB u / W lA - - -",
    "B308 2l:5x0 C sA G lB u / W lA sP - -",
    "B309 2l:5x0 C sA G lB u / W lA sP lA -",
    "B310 2l:5x0 C sA G lB u / W lA sP lA lB",
    "B311 2l:5x0 C sA G lB u / W lA sP lA lB / W - u - -",
    "B312 2l:5x0 C sA G lB u / W lA sP lA lB / W - u T -",
    "B313 2l:5x0 C sA G lB u / W lA sP lA lB / W - u T lG",
    "B314 2l:4x1 C t lG - G",
    "B315 2l:4x1 C t lG - G / W lA - - -",
    "B316 2l:4x1 C t lG - G / W lA - sA -",
    "B317 2l:4x1 C t lG - G / W lA - sA lB",
    "B318 2l:4x1 C t lG - G / W lA - sA lB / W lA - - -",
    "B319 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA",
    "B320 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u - - -",
    "B321 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - -",
    "B322 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u",
    "B323 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB - - -",
    "B324 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u - -",
    "B325 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T -",
    "B326 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u",
    "B327 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB - - -",
    "B328 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB sB - -",
    "B329 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB sB u -",
    "B330 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB sB u - / C - b - -",
    "B331 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB sB u - / C - b lA -",
    "B332 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB sB u - / C - b lA - / W sA - - -",
    "B333 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB sB u - / C - b lA - / W sA lP - -",
    "B334 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB sB u - / C - b lA - / W sA lP u -",
    "B335 2l:3x9 W lA G - -",
    "B336 2l:3x9 W lA G sA -",
    "B337 2l:3x9 W lA G sA sA",
    "B338 2l:3x9 W lA G sA sA / C lA - - -",
    "B339 2l:3x9 W lA G sA sA / C lA - sA -",
    "B340 2l:3x9 W lA G sA sA / C lA - sA lG",
    "B341 2l:3x9 W lA G sA sA / C lA - sA lG / W - b - -",
    "B342 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u -",
    "B343 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP",
    "B344 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - -",
    "B345 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA",
    "B346 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA / C T - - -",
    "B347 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA / C T - - sS",
    "B348 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA / C T - - sS / C b - - -",
    "B349 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA / C T - - sS / C b lA - -",
    "B350 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA / C T - - sS / C b lA - - / W - lA - -",
    "B351 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA / C T - - sS / C b lA - - / W - lA u -",
    "B352 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA / C T - - sS / C b lA - - / W - lA u lA",
    "B353 2l:7x12 W sB G - -",
    "B354 2l:7x12 W sB G - sD",
    "B355 2l:7x12 W sB G - sD / W lA - - -",
    "B356 2l:7x12 W sB G - sD / W lA sA - -",
    "B357 2l:7x12 W sB G - sD / W lA sA - lA",
    "B358 2l:7x12 W sB G - sD / W lA sA - lA / W - lR - -",
    "B359 2l:7x12 W sB G - sD / W lA sA - lA / W - lR lR -",
    "B360 2l:7x12 W sB G - sD / W lA sA - lA / W - lR lR lA",
    "B361 2l:7x12 W sB G - sD / W lA sA - lA / W - lR lR lA / C T - - -",
    "B362 2l:7x12 W sB G - sD / W lA sA - lA / W - lR lR lA / C T - lA -",
    "B363 2l:3x1 W lA G - -",
    "B364 2l:3x1 W lA G - - / C t - - -",
    "B365 2l:3x1 W lA G - - / C t u - -",
    "B366 2l:3x1 W lA G - - / C t u - - / C lG - - -",
    "B367 2l:3x1 W lA G - - / C t u - - / C lG lA - -",
    "B368 2l:3x1 W lA G - - / C t u - - / C lG lA lR -",
    "B369 2l:3x1 W lA G - - / C t u - - / C lG lA lR T",
    "B370 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS -",
    "B371 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG",
    "B372 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB - -",
    "B373 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB b -",
    "B374 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB b lA",
    "B375 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB b lA / W - - lA -",
    "B376 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB b lA / W - - lA T",
    "B377 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB b lA / W - - lA T / W T - - -",
    "B378 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB b lA / W - - lA T / W T - sB -",
    "B379 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB b lA / W - - lA T / W T - sB lA",
    "B380 2l:8x12 C T G - -",
    "B381 2l:8x12 C T G u -",
    "B382 2l:8x12 C T G u lA",
    "B383 2l:8x12 C T G u lA / W b - - -",
    "B384 2l:8x12 C T G u lA / W b - sA -",
    "B385 2l:8x12 C T G u lA / W b - sA b",
    "B386 2l:8x12 C T G u lA / W b - sA b / W - lA - -",
    "B387 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - -",
    "B388 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b",
    "B389 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b / W sA - - -",
    "B390 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b / W sA sA - -",
    "B391 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b / W sA sA t -",
    "B392 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b / W sA sA t sA",
    "B393 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b / W sA sA t sA / W - T - -",
    "B394 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b / W sA sA t sA / W - T t -",
    "B395 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b / W sA sA t sA / W - T t u",
    "B396 2l:8x5 C - lA lB lA / C G - - -",
    "B397 2l:8x5 C - lA lB lA / C G lA - -",
    "B398 2l:8x5 C - lA lB lA / C G lA - - / W b - - -",
    "B399 2l:8x5 C - lA lB lA / C G lA - - / W b - sA -",
    "B400 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA",
    "B401 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - -",
    "B402 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u",
    "B403 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA - -",
    "B404 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA lB -",
    "B405 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA lB - / W lC - - -",
    "B406 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA lB - / W lC u - -",
    "B407 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA lB - / W lC u - sB",
    "B408 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA lB - / W lC u - sB / W lR - - -",
    "B409 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA lB - / W lC u - sB / W lR sB - -",
    "B410 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA lB - / W lC u - sB / W lR sB - lG",
    "B411 2l:7x4 W G - - -",
    "B412 2l:7x4 W G - - - / W - lB - -",
    "B413 2l:7x4 W G - - - / W - lB sA -",
    "B414 2l:7x4 W G - - - / W - lB sA sA",
    "B415 2l:7x4 W G - - - / W - lB sA sA / W lB - - -",
    "B416 2l:7x4 W G - - - / W - lB sA sA / W lB lA - -",
    "B417 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB -",
    "B418 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB",
    "B419 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA - - -",
    "B420 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB - -",
    "B421 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB u -",
    "B422 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB u u",
    "B423 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB u u / C - T - -",
    "B424 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB u u / C - T - - / C lA - - -",
    "B425 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB u u / C - T - - / C lA lD - -",
    "B426 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB u u / C - T - - / C lA lD lC -",
    "B427 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB u u / C - T - - / C lA lD lC lS",
    "B428 2l:4x5 C lA b sP G",
    "B429 2l:4x5 C lA b sP G / W sA - - -",
    "B430 2l:4x5 C lA b sP G / W sA - lA -",
    "B431 2l:4x5 C lA b sP G / W sA - lA - / W sP - - -",
    "B432 2l:4x5 C lA b sP G / W sA - lA - / W sP - sD -",
    "B433 2l:4x5 C lA b sP G / W sA - lA - / W sP - sD - / W - sA - -",
    "B434 2l:8x4 C sA G - -",
    "B435 2l:8x4 C sA G - - / C lP - - -",
    "B436 2l:8x4 C sA G - - / C lP sB - -",
    "B437 2l:8x4 C sA G - - / C lP sB lB -",
    "B438 2l:8x4 C sA G - - / C lP sB lB - / W sA - - -",
    "B439 2l:8x4 C sA G - - / C lP sB lB - / W sA u - -",
    "B440 2l:8x4 C sA G - - / C lP sB lB - / W sA u lA -",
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
    printf("\nbus/bus-cutlist\n");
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
    printf("\nbus/bus-cutlist: Done.\n");
    for (;;) VSync(0);
}
