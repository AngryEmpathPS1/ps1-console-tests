/*
 * bus/bus-rowlist - a GPU linked list whose words cross a 1 KB row of main RAM, and one whose nodes lie in rows of their own (2026-12-25, the clock-map session, AngryEmpath's project; asked by the GPU session).
 *
 * WHY. A transfer in blocks or in a burst pays 4 cycles for a row line inside it (bus-rowcross). No recording has a list that crosses one; games' lists do all the time.
 * WHAT. bus/bus-rowlist' harness and output, 106 blocks: 2h:<nodes>x<words>,<k> a packed list, k of its words (headers counted) in front of the line; 2s:<nodes>x<words>,<stride> each node <stride> words behind the last (256: every node in its own row).
 *   Each alone and with four Timer 2 reads behind the start. The other words as in hwtests/bus-rowcross/main.cpp.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-rowlist --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE 0x1F801124u
#define RUNS 160
enum { LUI = 0x0F, LW = 0x23, LHU = 0x25, SW = 0x2B, SH = 0x29, LWC2 = 0x32, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16, S1 = 17, S2 = 18, S3 = 19, S4 = 20, S5 = 21, S6 = 22, T8 = 24, T9 = 25 };
extern "C" { void ce_flush(void); void ce_call(void* code, uint32_t go1, uint32_t go2); void ce_cu2(void); extern uint32_t ce_out[8]; extern uint8_t ce_data[]; }
static uint32_t dsrc[256] __attribute__((aligned(1024))), dlist[256] __attribute__((aligned(1024))), dnode[256] __attribute__((aligned(1024))), dbig[1536] __attribute__((aligned(1024)));   /* dbig: read into, or crossed: its first row line at word 256 */
static char mode1, mode2;   /* zeros a DMA reads (GP0 no-ops, sound, a table); where channel 6 writes */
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
        if (c == 2 && (k ? mode2 : mode1) == 'r') { w32(0x1F801814u, 0x04000000u); w32(0x1F801810u, 0xC0000000u); w32(0x1F801810u, 0); w32(0x1F801810u, 0x10000u | ((bcr[k] & 0xFFFF) * (bcr[k] >> 16) * 2)); w32(0x1F801814u, 0x04000003u); for (int z = 0; z < 6000 && !(r32(0x1F801814u) & 0x08000000u); z++) {} wait(200); }
        else if (c == 2) { w32(0x1F801814u, 0x04000002u); for (int z = 0; z < 100000 && !(r32(0x1F801814u) & 0x04000000u); z++) {} }
        if (c == 4) { const uint16_t s = *(volatile uint16_t*)0x1F801DAAu & ~0x30; w16(0x1F801DAAu, s); for (int z = 0; z < 2000 && (*(volatile uint16_t*)0x1F801DAEu & 0x30); z++) {} w16(0x1F801DA6u, 0x1000); w16(0x1F801DAAu, s | ((k ? mode2 : mode1) == 'r' ? 0x30 : 0x20)); wait(800); }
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
    "B001 2h:3x4,0 W G - - -",
    "B002 2h:3x4,0 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B003 2h:3x4,1 W G - - -",
    "B004 2h:3x4,1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B005 2h:3x4,2 W G - - -",
    "B006 2h:3x4,2 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B007 2h:3x4,3 W G - - -",
    "B008 2h:3x4,3 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B009 2h:3x4,4 W G - - -",
    "B010 2h:3x4,4 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B011 2h:3x4,5 W G - - -",
    "B012 2h:3x4,5 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B013 2h:3x4,6 W G - - -",
    "B014 2h:3x4,6 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B015 2h:3x4,7 W G - - -",
    "B016 2h:3x4,7 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B017 2h:3x4,8 W G - - -",
    "B018 2h:3x4,8 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B019 2h:3x4,9 W G - - -",
    "B020 2h:3x4,9 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B021 2h:3x4,10 W G - - -",
    "B022 2h:3x4,10 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B023 2h:3x4,11 W G - - -",
    "B024 2h:3x4,11 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B025 2h:3x4,12 W G - - -",
    "B026 2h:3x4,12 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B027 2h:3x4,13 W G - - -",
    "B028 2h:3x4,13 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B029 2h:3x4,14 W G - - -",
    "B030 2h:3x4,14 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B031 2h:3x4,15 W G - - -",
    "B032 2h:3x4,15 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B033 2h:4x0,0 W G - - -",
    "B034 2h:4x0,0 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B035 2h:4x0,1 W G - - -",
    "B036 2h:4x0,1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B037 2h:4x0,2 W G - - -",
    "B038 2h:4x0,2 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B039 2h:4x0,3 W G - - -",
    "B040 2h:4x0,3 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B041 2h:4x0,4 W G - - -",
    "B042 2h:4x0,4 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B043 2h:2x12,0 W G - - -",
    "B044 2h:2x12,0 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B045 2h:2x12,1 W G - - -",
    "B046 2h:2x12,1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B047 2h:2x12,2 W G - - -",
    "B048 2h:2x12,2 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B049 2h:2x12,3 W G - - -",
    "B050 2h:2x12,3 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B051 2h:2x12,7 W G - - -",
    "B052 2h:2x12,7 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B053 2h:2x12,12 W G - - -",
    "B054 2h:2x12,12 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B055 2h:2x12,13 W G - - -",
    "B056 2h:2x12,13 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B057 2h:2x12,14 W G - - -",
    "B058 2h:2x12,14 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B059 2h:2x12,15 W G - - -",
    "B060 2h:2x12,15 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B061 2h:2x12,20 W G - - -",
    "B062 2h:2x12,20 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B063 2h:2x12,25 W G - - -",
    "B064 2h:2x12,25 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B065 2h:2x12,26 W G - - -",
    "B066 2h:2x12,26 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B067 2h:2x1,0 W G - - -",
    "B068 2h:2x1,0 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B069 2h:2x1,1 W G - - -",
    "B070 2h:2x1,1 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B071 2h:2x1,2 W G - - -",
    "B072 2h:2x1,2 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B073 2h:2x1,3 W G - - -",
    "B074 2h:2x1,3 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B075 2h:2x1,4 W G - - -",
    "B076 2h:2x1,4 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B077 2s:4x0,32 W G - - -",
    "B078 2s:4x0,32 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B079 2s:4x0,64 W G - - -",
    "B080 2s:4x0,64 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B081 2s:4x0,256 W G - - -",
    "B082 2s:4x0,256 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B083 2s:4x1,32 W G - - -",
    "B084 2s:4x1,32 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B085 2s:4x1,64 W G - - -",
    "B086 2s:4x1,64 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B087 2s:4x1,256 W G - - -",
    "B088 2s:4x1,256 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B089 2s:4x4,32 W G - - -",
    "B090 2s:4x4,32 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B091 2s:4x4,64 W G - - -",
    "B092 2s:4x4,64 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B093 2s:4x4,256 W G - - -",
    "B094 2s:4x4,256 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B095 2s:4x12,32 W G - - -",
    "B096 2s:4x12,32 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B097 2s:4x12,64 W G - - -",
    "B098 2s:4x12,64 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B099 2s:4x12,256 W G - - -",
    "B100 2s:4x12,256 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B101 2s:2x4,32 W G - - -",
    "B102 2s:2x4,32 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B103 2s:2x4,64 W G - - -",
    "B104 2s:2x4,64 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
    "B105 2s:2x4,256 W G - - -",
    "B106 2s:2x4,256 W G - - - / W T - - - / W - T - - / W - - T - / W - - - T",
};
static int num(const char*& s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }
/* the DMA of a block: - | 6:<words> | 2:<size>x<blocks> | 2b:<words> a burst | 2c:<d>,<w>,<words> chopped, windows 2^d words and 2^w cycles | 4:<size>x<blocks> | 0:32x1 a luma table; two with + */
static const char* channels(const char* s) {
    ch1 = ch2 = -1; go[0] = go[1] = 0; int k = 0; int two1 = 0; for (const char* p = s; *p && *p != ' '; p++) if (p[0] == '1' && p[1] == ':' && (p == s || p[-1] == '+')) two1 = 1;
    while (*s && *s != ' ') {
        if (*s == '-' || *s == '+') { s++; continue; }
        const int c = *s++ - '0'; const char m = *s == ':' ? 0 : *s++; s++; uint32_t a = num(s), b = 0, d = 0; if (*s == 'x' || *s == ',') { s++; b = num(s); } if (*s == ',') { s++; d = num(s); }
        if (k) mode2 = m; else mode1 = m;
        madr[k] = (m == 'r' ? (uint32_t)dbig : m == 'k' ? (uint32_t)(dbig + 256 - (c == 6 ? 1 - (int)b : (int)b)) : m == 'a' || m == 'h' ? (uint32_t)(dbig + 256 - d) : m == 's' ? (uint32_t)dbig : c == 6 ? (uint32_t)(dlist + a - 1) : c == 1 ? (uint32_t)mout : c == 0 ? (uint32_t)(two1 ? mpad : mquant) : m == 'l' ? (uint32_t)dnode : (uint32_t)dsrc) & 0x1FFFFFu;
        if (m == 'h' || m == 's') { uint32_t* const p = m == 'h' ? dbig + 256 - d : dbig; const uint32_t st = m == 'h' ? b + 1 : d; for (uint32_t i = 0; i < a; i++) { p[i * st] = (b << 24) | (i + 1 < a ? (uint32_t)(p + (i + 1) * st) & 0xFFFFFFu : 0xFFFFFFu); for (uint32_t j = 1; j <= b; j++) p[i * st + j] = 0; } }
        if (m == 'l') for (uint32_t i = 0; i < a; i++) { dnode[i * (b + 1)] = (b << 24) | (i + 1 < a ? (uint32_t)(dnode + (i + 1) * (b + 1)) & 0xFFFFFFu : 0xFFFFFFu); for (uint32_t j = 1; j <= b; j++) dnode[i * (b + 1) + j] = 0; }
        if (c == 6) { bcr[k] = a; go[k] = 0x11000002u; } else if (m == 'r') { bcr[k] = (b << 16) | a; go[k] = 0x01000200u; } else if (m == 'b' || m == 'k') { bcr[k] = a; go[k] = 0x11000001u; } else if (m == 'c') { bcr[k] = d; go[k] = 0x11000101u | (a << 16) | (b << 20); } else if (m == 'l' || m == 'h' || m == 's') { bcr[k] = 0; go[k] = 0x01000401u; } else { bcr[k] = (b << 16) | a; go[k] = c == 1 ? 0x01000200u : 0x01000201u; }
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
    printf("\nbus/bus-rowlist\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xC00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. The most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    for (int i = 0; i < 256; i++) dsrc[i] = 0;
    for (int i = 0; i < 1536; i++) dbig[i] = 0;
    const uint32_t sdel = r32(0x1F801014u); w32(0x1F801014u, 0x220931E1u);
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
    ch1 = ch2 = -1; w32(0x1F801014u, sdel); w32(0x1F801814u, 0x04000000u); w16(0x1F801DAAu, cnt); w16(0x1F801104u, m0); w32(0x1F801824u, 0x80000000u); w32(0x1F8010F0u, dpcr); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nbus/bus-rowlist: Done.\n");
    for (;;) VSync(0);
}
