/*
 * bus/bus-freshlist - 400 fresh random blocks beside a GPU linked list (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. Judge day's blocks are seen; a rule found on them counts once it holds on blocks nobody has looked at (experiments/clockmap/dmaerr).
 * WHAT. bus/bus-freshlist' harness, words and output; the blocks by its own draw with another seed (mkfresh.js). HELD OUT: read the totals, not the blocks.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-freshlist --quiet=6000`.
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
    "B001 2l:2x4 C - T G lB / W lA sS u lA / W t - lP -",
    "B002 2l:4x12 W lA - lA G / W sP - b u / W sB lB lA lA / W lS u - - / C u - sA lA",
    "B003 2l:5x4+6:16 C I lB sA sA / W G u sB - / W - - H -",
    "B004 2l:3x5 W sA sB - G / C lA - sB lA / W sA lG - - / C lA lA lA lA / W lS sS - b / W u lB lA lD",
    "B005 2l:3x4+6:16 C lG lD G H / W lA lA lB lA / W u b u - / W - sA t - / W sB - u u / C lA - - b / C lB lP T lG / C - lG lA lA",
    "B006 2l:3x0 C - - lB G / W lA sA b t / W - - - lA / W - - sA lB / W lA sB sS -",
    "B007 2l:5x4+6:16 W b lA G T / C - H - t / W sA b - - / W sB u sB lA / C lA - - lB / C lB - u lB / C T u u -",
    "B008 2l:6x5 W G lS - - / C lA - u - / C sA T - lB / W sP sA lA I / W - u sA lB / W t lG b - / W b lA - lA",
    "B009 2l:6x5 W sA - G lB / C - - - - / C u I sA - / C - u lA - / W - - lA lA / W lB lA lB - / W I - b sA / W lB - lA sB",
    "B010 2l:6x0 C lB lA lA G / W lB - - b / C - - lB sA / W u sD I -",
    "B011 2l:1x4 W lA lA G lA / C u - - lP / C lB sB lB lG / C t lA lA - / W sA u sA - / W sA sB u lB / C lR T lA - / W lB lA lD -",
    "B012 2l:8x5 W - - lA G / C lB sB - lA / W lB sS sS sB / W sA sB u - / W - lR sB - / W - lR - -",
    "B013 2l:5x1 W G lD sP - / C sA - T - / W lA lA lA - / W lA lA - sS / C b u lP - / W lA - lG - / C lB T sA sB / W u lB T u",
    "B014 2l:6x1 C lA lA G b / W - b lA sA / W - b - lB / W lG sA lA - / W lA - - - / C lB sD - u",
    "B015 2l:7x1 W - - sP G / C sA - sA lS / W lD lA u sA / W - sB - lA / C sA u - -",
    "B016 2l:6x4 C - - - G / C b lA - - / W - u - -",
    "B017 2l:6x0 C lC G - - / C lS - - lA / W - b lA sA",
    "B018 2l:3x1 W lA lB lA G / C - lA b sB / C u lS sB lS / W - - lB -",
    "B019 2l:3x0 C G - - - / C lA - u u / C - - lS lB",
    "B020 2l:6x1 W - lC b lC / W G - lA sA / W - - lS - / W sB sP sB sA / C - I lB sP / C b - lB lB",
    "B021 2l:6x0 W G sA - b / W - lA lA b / W lA - sB b / W - lA lS lB / C sB - - -",
    "B022 2l:1x1 C - sP G lS / W u lR - - / W - - - u / W u lB sB -",
    "B023 2l:3x9 C sA sP G - / W lA sD lA u / C u lA b - / W u lG lA - / W - t lA sP / C sA lA - T / W u lA - lA",
    "B024 2l:6x0 W b lA u G / W - - - - / W - lB u lB / W - lB - sB / W - lA lG b / W sA - sA -",
    "B025 2l:5x5 W sB G sB - / W lA sA I lA / W T sA sA u / W sB - lB sD / C - u sA t / W sA - lA u / W lB sA - b / W lA lA t sA",
    "B026 2l:1x1 W - - lA G / W lG lA lS - / W sS u - - / C u lB - sB / C b u lA u / C - sA lA lA / C lA lG - - / W sA lA - sP",
    "B027 2l:3x0 C lA sB lA - / W G - b lA / W - - lB -",
    "B028 2l:4x9 C - lA lB T / W G T b - / W - I - lA",
    "B029 2l:5x4+6:16 W lA G t - / W - - H u / W lB lB u T",
    "B030 2l:4x0 W - lA G - / C - - sA T / W sA lA u u / W b - - t / W lG lA - b / W sA t lB sA",
    "B031 2l:8x4 C G lA lA - / W lA - - - / C lA u - u / C - lB - sA / C - lS - b / W sP u u T",
    "B032 2l:4x9 W G sA lA - / C - sB lS sB / C lA lA T - / C lA - - sB / W sA t b - / C u lA sA u / W lA lG b - / C b lA - lA",
    "B033 2l:7x1 W - - G - / W - - lA T / W lA lS T lB / C lA lA I - / C - - - lB / W T lB lB lA / W lA lB - lG / C sA lB - -",
    "B034 2l:1x1 W G - sA - / W sP lA sA T / C - - sP lB / W lS lC sA lA / W lA b sA sD / C lS b - lA / W lB - lB lA / C t - lB lB",
    "B035 2l:3x4 W t T u - / W G - lG u / C - lA - lG",
    "B036 2l:6x5 W b G lP b / W u T lA T / W lB lA u - / W sA lS - - / W lA - - b / W - u lG sA",
    "B037 2l:6x9 W - G lA b / C sB - - lB / C t lA u b / C - lA - lA / C lS lB - lA / W sB - - lA",
    "B038 2l:1x5 W - sA - G / W - sA sA lA / W sA lA sB sA",
    "B039 2l:2x9 C - - sA G / W T - u lA / C - sP - sB / W T I lA sP",
    "B040 2l:8x5 C lA u - u / W G b lA sA / C - - b T / W - lC b - / W b u - - / C lA u lA - / W sS sP - lB",
    "B041 2l:6x4 W lA b G - / C t - lA lA / W lB sB u - / W u sA u - / W sS - lA - / C - sB lA lA / W lA - lA -",
    "B042 2l:2x5 W sA G - - / C lA lC lD lA / C lB lA lA sB / C lA sA u - / W - u u - / W sB sA - -",
    "B043 2l:3x12 W G - lA - / W lA T lA lA / W sA lA lS sA / W lA lA T lP",
    "B044 2l:6x0 W G sA lS - / W u b - - / W lA lA t b / W I - lB lP",
    "B045 2l:4x12 W lA b G sB / W - sA sP lB / W sA sA - lA / W lB sA - -",
    "B046 2l:7x12 W lA b - G / W u I - - / C - t lP lB / C sS - lR sA / W lA T b - / W - lS lA lG",
    "B047 2l:2x0 W - sA lA G / W sB lB lP - / W lA lA - - / W - t u lB / W u lA lS -",
    "B048 2l:3x12 W - lB lB G / W u lS - sA / W lA sA - - / W - sA lG lA / C lS - lA -",
    "B049 2l:8x0 W G b lB - / C b lA sA - / C - lA sA - / W lA - - - / W t lB u lG / W - lA lA lA",
    "B050 2l:5x4+6:63 C lB - G - / W - - H lA / C - lA sP -",
    "B051 2l:4x4 C lA lC - u / W G sA sB lB / W sD lB - sB",
    "B052 2l:5x1 W G lB u - / W sB sA u T / C lC lA lA - / W u lB lA - / W lS lS u lA / C - lC - lA",
    "B053 2l:6x9 W - G lA - / W T - lA lA / W lS b T T / W lA b lB u / C sA lB lA sB / C - T - lA / C - lA lA lA / W sA sA sA sB",
    "B054 2l:6x4 W - b G lB / C - lA lD T / C lA lB lB lG / C lG lG lB sA / C sA lR b - / W - - lB lA / C sB lB lA -",
    "B055 2l:7x9 W b sA - lG / C G u u - / C sA - - lB",
    "B056 2l:5x0 W - lA G - / W u lA - lA / W lB u lA lB / C lG u - lA",
    "B057 2l:5x5 W lC lS G - / C - lA lC - / W - T sA sA / W lB - - lB",
    "B058 2l:8x0 W lA t G b / C - sA - u / C - lB u sP / W lC - sS lR / W lA lA lA lA",
    "B059 2l:2x4+6:63 C lA lS G H / C - sA - lP / C - - - lA / C - lB b - / C lA lA - T / W - lP T lA / W lA sA - lA",
    "B060 2l:6x12 C lA - T G / W lA lA lA sA / C sB T lA T / C sA - b sA / W lA lA lB lA / C lG - u u / C sB sA lA sB",
    "B061 2l:2x4+6:63 C - t lA G / C lA b H - / W lA T lA lD / W b lA - - / W I - T - / W sA u sA - / C lB lP - - / W lR - - lA",
    "B062 2l:1x12 C lA - - - / C G lS - u / C - - u -",
    "B063 2l:5x4+6:16 W lA G lA - / W H lA - sA / C u lA lG lA / C u - sB - / W sA - - lB / W lB sB - lA / C - sA T -",
    "B064 2l:3x4+6:16 C t lA lG lR / C G lA - b / W H sB - sS / C sS - lB - / W b sP sP u / W - b lA - / W sS - lA lA / C - sB T u",
    "B065 2l:6x12 W sA lA u - / W G lA u lA / W - t lC - / W - lA - - / C b lB lB lA / C lA - lC lA",
    "B066 2l:4x12 W lG G t t / W sA u lB - / C b lB lA sB / C t - lA b / C u lR lA lA / W - - lA sS / W - lA u lG",
    "B067 2l:8x1 C - lA sB sA / W G lA lA b / W - lS - sB / W - sA b lB / W - u lB b / W u sB lA - / W lD - u sB",
    "B068 2l:6x0 C - G lA - / C - lB lA - / W lP - lA lA",
    "B069 2l:3x4+6:16 W G lA lA - / W H T lG lD / W lA lS - sB / W sA - sA sA / W - - sD lC / W - sA lB u / C t - sP T / C lA - lS -",
    "B070 2l:2x5 W - sA lA lB / W G lA u sA / W - sB - - / W lP u lG sP",
    "B071 2l:4x4+6:63 W sA G lA lA / W lB lA H sA / C T - - b / W lB b - - / W - sS - sA / W sA lA lA - / W sD u - -",
    "B072 2l:4x1 W b G - - / C - lA I u / W b sA b lB / C T - lA lB / C lA sA - b / W - sA lS u / W sB lA lB - / W - - lS sB",
    "B073 2l:5x1 C sA t lS G / C lA lB b - / C - b - b / C - b - lB / W lA - - -",
    "B074 2l:5x9 W lS - sB lP / W G sB b - / C u sA - lA / W u lB T lB / W lA - sB lB",
    "B075 2l:3x0 W lA G lS sA / W lP lA lC - / W lA u - -",
    "B076 2l:3x9 W b G sA lA / W sP lG - lA / C lA u lA lA",
    "B077 2l:2x4 W lA G lB sA / C lS - T - / W - - lS sA / C - - lD lB / W I t - sA / W - - - lP",
    "B078 2l:1x4 C lA G - - / W lS lD t u / W - b - lA / W b lA u - / W lB sA lA sA / C - sA - lA",
    "B079 2l:3x5 C sA b lR u / W G u - sB / W lA lA - - / C b sA - sB / W b lA - - / C sA sA - lA / W lB b lA lA",
    "B080 2l:5x4+6:16 W - sD lD G / W sA - H sA / W T - lC - / C - - u lG / C sA lA lA lA / C - lA lA lS / W - - lD lA / W lA lA lA T",
    "B081 2l:4x4+6:16 W - - G H / C sB lA u sA / W b sA sA - / W lG lG - -",
    "B082 2l:3x4 W - lB u G / C u lS lB lD / C lD - - lB / W - lD sA - / C sA - sB b / C - lA lP -",
    "B083 2l:7x9 C lA G sD sP / C sD sB T - / W - lA lA - / C - u - u / W - lA - b / C - - sA -",
    "B084 2l:8x9 C - - b G / W lB - sA sA / C sS b - lB / W - u lA lB / W - lA sA lA / W - - sP sS / W lB - lB - / C lG lA u lB",
    "B085 2l:3x0 W G lG lR sP / W - lA - sA / W sB lB - t / C u - - T",
    "B086 2l:6x9 C G lA b u / C t u u lA / C b lA lA u",
    "B087 2l:2x12 W sA G - sP / W - sS sA lC / C T lG - - / C - lA T sA",
    "B088 2l:1x5 C sS lB - - / W G - T lA / W lB b - -",
    "B089 2l:4x4+6:16 C - G - - / C b lA b H / C sA lA - -",
    "B090 2l:4x12 C lB u u sB / C G - - - / W T sP lA sS / W u lA lA t / W lB lA - lA / C sA - lB sP / C T T lB - / W u b u -",
    "B091 2l:4x5 C G lA - t / W - lA sA sA / W lA sA sB sP / W sA lA - lA",
    "B092 2l:5x12 W sA lA sD - / C G - lA - / C - sB - sA / W sP I lR - / C lA - u lB / W u T - - / C - b - - / C - sA - lB",
    "B093 2l:7x5 W G - - sP / W - lA lA - / C lA u lB lD",
    "B094 2l:1x5 W - - sD sB / W G - T u / W lB - lB -",
    "B095 2l:7x9 W G lB lA - / C lA lB sB - / C sA lA - - / W b - b - / C - lA lA lA",
    "B096 2l:2x4 W sA T G lA / W - - sB - / C - sA t - / C sB sA sA - / C lS - - - / W b - - u / W b lB - T",
    "B097 2l:7x12 W - G b - / W lA b u - / W u - lA sB / C - lB - u",
    "B098 2l:3x4+6:63 C t I - G / W H b u lA / W sA u lA lR / W t b lA sA / C T - - lG",
    "B099 2l:1x0 W - G sA T / W - lS T u / C - - - lC",
    "B100 2l:8x1 C lA lG G lD / C lA lG lG sA / W - sD sA - / W lA - - lB / W u sA I sB / W - sD lA lA",
    "B101 2l:5x4+6:63 C - lA - G / W sA sA H b / C - t - u / W lA sA - u / C - u lP sA",
    "B102 2l:3x5 C lB G sA - / W sA lA sA - / W lA T T -",
    "B103 2l:8x12 W lA G lA u / W - lA T - / C - sA - u / W sA T - lB / C T - - - / C - lB - lS",
    "B104 2l:3x4+6:63 C G lA H lA / W - lA u - / W u - t lR / C - b - sS / W sP - - - / W lB - lG sB / C lS I - lD",
    "B105 2l:5x0 W - G b - / C - - sB lA / W - u - -",
    "B106 2l:5x12 C sB lA - G / C sA lA u b / W u t - - / W lD u lP lA / W sS T sD lA / W - u sA lB",
    "B107 2l:5x9 C G - - lB / W lG b - sS / C sA lR lB lB / W lA - sD u / W t sA - -",
    "B108 2l:3x4+6:16 W lA b lA G / C lB lB - lA / C H - - -",
    "B109 2l:2x4 W sA G - b / W lA lA lB lB / W lB - - - / W - lA lA sS",
    "B110 2l:3x5 W lA sB - - / W G - sB lG / W sA u b - / C lA lA sA - / W lA lB - -",
    "B111 2l:8x1 C sA T - G / C - lA - - / W lA - lB lB / C b - sA - / W lB - sA sA / W - lA lA - / C - sA - lA",
    "B112 2l:1x1 W lB G sA - / C lB sA lA lS / W - - - T",
    "B113 2l:8x5 W lA - u G / W sA sB lA - / W lB lA T -",
    "B114 2l:7x12 W G lC - u / W lA sB lD lG / C sS - u - / W T - sA sS / W sS lA sA -",
    "B115 2l:5x9 C lA sB G lR / C u sA lA b / W lA u - - / W lB - lA b / W - lB sA lC / W sA - b T / C T T lB - / W sA b u sB",
    "B116 2l:3x12 C G sA sA sA / W b lA b - / W lB lA - t / C sS lA sB lA / W lA lA b lC / W lG lA - lD / C b lA sA sA / C - sA - sS",
    "B117 2l:2x12 C b - - G / W t - lB b / W lA - - -",
    "B118 2l:6x9 W lB G - lB / W - - lA T / W lA sA lS lA",
    "B119 2l:6x4 C lA - b lG / W G - - I / W - - lP lB / W u lP - lA / W sB lA b sA / C sA lB - b / W lC u lA lA / W - lG lA u",
    "B120 2l:5x5 C G lG T b / W lA T lD sA / C lA - T - / C lS lA b - / C u b sB lA",
    "B121 2l:3x4 W - - G lA / C T - lP lA / W - sD - lB / C lA lA - T / C sD - lA sA / C sB sA lP sB / W - - sA lA / W sA - sB -",
    "B122 2l:8x0 C G b - lA / W lA u T sA / W sA u sA u / C T lA - u / W sB - lB sB",
    "B123 2l:7x4 C - G lA b / W u lB - lA / W b - t lA",
    "B124 2l:2x9 C lG lA G lB / W - - lB - / C u sA lB - / C u - lA sA / W lB lA b sB / W lB t sA lA / C T - - lB",
    "B125 2l:6x4 C G lA u - / W lD lA lB b / W u sD lB sB / W - - - u / W lB u b - / W lA u b T / W - u - - / C T - lB sS",
    "B126 2l:3x9 W - lA T b / W G - lA b / C sA t - - / W lB lA - sA / C T lC - sA / W sA lG lA lD / C lA b - - / C - lR - sA",
    "B127 2l:2x4+6:16 C lC u G H / C u T - sB / W lA lA lA - / C b - - u / W lA u lA lA / C lG sS T -",
    "B128 2l:4x5 W lB lA - - / W G t - - / W b lC lB - / W u b - - / W sB lS - sA / C sA - sD t",
    "B129 2l:7x4 W lA lA lA G / W - - - u / W - - - lB / C sA I u lB / C b sS lB lA / C - lS lC lB / C - b - lB / W u lA sA lA",
    "B130 2l:8x0 W sB lA G lA / W lA - lA - / W - - lA - / W u lA lA I / C b sA b - / W lA sA - lS / W sA b sS -",
    "B131 2l:4x0 C lA G b - / C u lA b lR / C u sB lR - / C u u u - / W sA - - sB / W lA lB lB b / W - - - t / W - - lP -",
    "B132 2l:1x0 C b sP G t / W - lA lB u / W - lA - b / W sB - - - / W sA - lA -",
    "B133 2l:5x4+6:63 W - T G - / C H sB lB b / W - sP - -",
    "B134 2l:1x12 W - - lA G / W lC u b - / C u sD lA lA / C u sS u sA / W lD t I u",
    "B135 2l:8x1 W lD b - lB / W G t - lB / W lB sA T u / C sB - sD -",
    "B136 2l:6x0 C - G lB - / W sB lA lG sA / W lA sA sA - / C lA sB sB sP / C lA - - - / C lB sA - T",
    "B137 2l:1x0 W - t lA G / W sB b lA lA / W lA b lA - / W lA - lA -",
    "B138 2l:3x4+6:63 W lA - G b / C lA - H lA / C I b - - / W b sS lD lB / C u T - lA / C T - lA lA / C - - lC u / C lA - u lR",
    "B139 2l:8x5 C - G lR T / C sB lA lA sD / C sB lC T - / W - lD - sA",
    "B140 2l:7x9 W lA G sA sA / W sB T sA lA / W sD - u b / W lS sA - -",
    "B141 2l:3x4+6:16 C lA G lB lA / W - - lG H / W u lG b lA / W - b lA u / W u lB sB -",
    "B142 2l:8x12 C lA G sB lB / C sA lA sA u / W lS u sP sA / C lA sA lA lA",
    "B143 2l:6x4 C lA sA G lA / C u lA lG u / W - lA u u / W lP t lC sA / W lB - u - / W lP - b sD / W lA sA lA lB",
    "B144 2l:8x5 W - G lS lA / W sD lA sA sA / C - u lA -",
    "B145 2l:3x4+6:63 W lA G - - / W sA - sA H / W b lA - sA / C lA - u sA / W sA sA - b / W sA u u lC / W u - lR lG / C lA - - lD",
    "B146 2l:7x4 C sB - - G / W sP lA t - / W T - u - / C lB - sA lD / C b - - -",
    "B147 2l:6x5 W b sA lC lD / C G sA lC lA / W u lB - b / W u lB lR sA / W lB lB u -",
    "B148 2l:5x1 C G lD lB sA / W T t sA lA / C lA lA u -",
    "B149 2l:3x4+6:63 C lA G lA - / W u - sA H / W lA - u lS",
    "B150 2l:8x4 W - G lA - / C u lA - - / C - sA u -",
    "B151 2l:6x0 C lB G - u / C sS lA sA lA / W lA sS sA u",
    "B152 2l:1x9 W lG - b - / W G lB u sA / W - sA u lG / C sB u lB lB / W lA - I sB",
    "B153 2l:6x12 W lA lA sB - / C G sP u lA / W lB I - - / W lA u lS b / C lA sA b lA / W lA lA sA sA / W u lA sA u",
    "B154 2l:2x5 C - - G lC / W lB lB t b / C - lA lR - / W sA sS u - / W u sP - lB",
    "B155 2l:4x12 W G lA sA sA / W - - u sP / C lB sB u lB / C - - sB lA / W sA u b - / W lB - u u / W - u lA u",
    "B156 2l:2x0 W sA b - G / W lA T - b / W lA sA b lD / W - I b - / C - lB lR - / C lA lB sA lG",
    "B157 2l:2x5 W lA t - G / W - - sA b / W sA lB I lA",
    "B158 2l:3x9 W lB u lR G / C - - - - / W lA sB lA sA / W lS lA b lA / W lB - sB sA / W lA sP b sA / W - u sA - / C - lA u u",
    "B159 2l:7x0 W - - b G / C - sA sB T / W sA lB u - / C b u lA - / W T sA sA sA",
    "B160 2l:2x0 C - sA - G / W sA lA I - / C sA - - - / W - - b - / W - - - lA / W - - - b / C T - lA - / W lB - - sA",
    "B161 2l:4x9 C sB lA u G / W I lA - lB / C lB lA lA b / C - - b - / W - lB T lG",
    "B162 2l:6x12 W - T G lA / C lS lA - lG / C u T - u / W I lA u lP / W sA sA sB - / C sA - - sA / W lG b - -",
    "B163 2l:2x5 W lA lC G lR / W - - lA sA / W lA u lA sA / W - lA - lA / W sA I - T",
    "B164 2l:4x4+6:63 W lA - u T / C G lA - - / W lA - H lA / W u b - lA / C - - u lA / C - T I lA",
    "B165 2l:6x0 W - G lA lS / C lA lA lA - / W - lA - lA / W I lA sA lA / W lB b lG -",
    "B166 2l:7x12 W G - - - / C sD T - - / W lB b sA sA",
    "B167 2l:7x0 C G - lA I / W lA sA lB - / W sA lA sB lB / W lA - b - / C - lD lB sA / C - lA T - / W - lB sA u / C u - sA -",
    "B168 2l:5x5 C sA lB u sA / W G T sB u / W lB lA - lB / C - - lB - / C u - lB lA",
    "B169 2l:7x9 W - G - - / W - - - sB / W lA sB - - / W T sA lS -",
    "B170 2l:1x4 W G lA sA lB / W - sS u lB / C t lA - lB / W - b lA sP / C sA lB - lA",
    "B171 2l:2x4+6:16 W G sP t lR / W u H b sA / C lA - lA - / C - lA b t / C lA lA b - / W lS b T - / C - - - -",
    "B172 2l:2x4+6:16 W lA G T - / W sB u H u / W - u sA lA",
    "B173 2l:4x9 C - - lA G / W lP u u sP / W sD u lB - / C sA b - - / W sA u b - / C - - lA sA / C lB sA b - / C - b T u",
    "B174 2l:3x4+6:63 W - - sA lB / W G lA - lB / C - H lA sD / C - sA lA u",
    "B175 2l:2x4 W sA - lS - / W G - sB lA / W - lA u lA",
    "B176 2l:4x0 W lG u G - / W u - lA sA / W lB u lA T / C sB lG - sB / W - sB u lA / W lR sA u lG",
    "B177 2l:5x0 C lA lB G - / W lB lB lA sA / W u - T lB",
    "B178 2l:3x4+6:16 C lB T G lG / C u H lA - / W - u lB t",
    "B179 2l:6x12 W sD lD sD G / W - u - sA / C b sP - - / W lA - - b / W sS u lA - / W - lA sB u / C - - - -",
    "B180 2l:3x12 C sA G lA lA / W lA sB lA u / W - lA lB - / C - u - t / C sB u lP lB / C lA lA u - / C T sA u T / C lA - sA u",
    "B181 2l:7x5 W sB b G - / W lA sB u lA / W lS lG lA - / W - lB lA lA / C lG - lR lD",
    "B182 2l:2x4+6:16 W lA lG G T / C H T T sA / C sB u b u / W sA lB - lP / C - lB lA lB / C - lP T - / W - sB lA lB",
    "B183 2l:4x9 C G lB lA lA / C lA - - T / W lA lS - lA / C lS u sB - / C b T lG lB / C lB sA lA sA / C sB sA lA sS / W - sA - lA",
    "B184 2l:8x5 C sA sB - G / C lA u u sA / C b - sA - / W lR lB - T / C - sA lB sA / W sA lA sB u",
    "B185 2l:6x9 W b lA G lA / C u - - lG / W u u - lA / C b - b T / W I T b sB / C b lB I t",
    "B186 2l:6x4 W - sA lD G / C - - - lC / W - b - lB / C u sB - u",
    "B187 2l:4x4+6:63 W lG u lG G / C sS sB u lA / W H u - u / C - lB - u / C b - - sA",
    "B188 2l:7x1 W sD G - t / C sA lA lA - / C - - - b / W lA lG t b / C lA - - sA / C lA - b sS / W lA sB - sB",
    "B189 2l:6x4 W lA - lS G / C u T - lB / W lB - - -",
    "B190 2l:3x4+6:16 W lD - sS G / C H lS T sA / C sS sB sB - / W lA T sS - / W - u T -",
    "B191 2l:5x0 W sA G lG b / C - lS - b / C sA u b - / W u lA u lA / C sD u - lP / W sA - b t / C lA lA lC lB / W lB t u lS",
    "B192 2l:1x4 W T sA G - / W sA lA sA - / W T lA lA lA / W lA lA - - / W b - u b / W lB T lB u / W - lB lB sD / W lA sS - lA",
    "B193 2l:7x4 C - - lA sA / W G sA - t / C lB - lG lA / W - lB sA lA / W lD lG - - / C sA lB sA sD / W lB lP sB -",
    "B194 2l:7x5 C - G T sA / C sS - u - / C - b - sB / W - u - - / W sA - b sA / W - - - - / C sP sB - sP",
    "B195 2l:4x5 W sA - T - / W G lA sA u / C sP sA sA t / W I - lC lA / W - lA t sA / C T - lG sA",
    "B196 2l:4x5 W b sA G I / W lA u sA - / W - u lC - / W lA - - -",
    "B197 2l:5x4+6:16 C lA G lA lS / W lC H lB u / C lB b lA - / C lP sS lB b / W u sD t b / W - - lA - / W sA b - lA",
    "B198 2l:2x4 W - - G T / W lA t sA - / W lS lA T u / W b sS u - / C - - lB - / W lA lA sA - / W u - T - / W lA - u lA",
    "B199 2l:1x12 W G sA T - / C - - - sB / W - lA u lB / C sA - sS lA / C - - - sA",
    "B200 2l:5x9 C t lB lB G / W - - sA lA / W b u lA lR",
    "B201 2l:6x0 C lA b lB lA / W G - sA - / C lA - I - / W sA - - - / W - u lC lA / W lD lA lA sB / C - u - lA / W u lS sP lA",
    "B202 2l:2x5 C lA sA - - / C G sP lG - / C lB lA lA - / C - - - lA / W t sS sA -",
    "B203 2l:7x0 C lA lP - lS / W G b - u / W T - - u",
    "B204 2l:5x4+6:16 W b G lC b / C H u b T / C sA lA - sA",
    "B205 2l:6x12 W - lA - G / W - u - - / W sB - - b / W - lA t -",
    "B206 2l:6x4 W - - lA u / W G lA lG lA / C - - - - / C lA - lA lA / C - sA lS - / W - sB sB sA",
    "B207 2l:3x0 W sA G lA - / W sA lA u b / C lA - sA - / C u - lC sA",
    "B208 2l:7x9 W - T lR - / W G u b - / W sA lA - - / C lA u u sP / W sP sA lA u",
    "B209 2l:8x1 W - lA G lA / C - lB T lD / W sA lA - lR / W lA - lB sB / C - lB lB lA",
    "B210 2l:7x5 W - lA lA sA / C G - - sA / C b - - u / C b lA sA -",
    "B211 2l:7x4 W lA G - lA / W b I - u / W u sA lS sA / W - lS sA lA / C - lG - - / C lB sA lA u",
    "B212 2l:6x0 C lB - lA G / C - lA lB u / C - lA - - / C sA sA T t / W sP - - u / W T b lS - / W - lA - b / C lB - I -",
    "B213 2l:3x5 C T lS t lA / W G sP lP lB / W u - lA lA / W - - u u / W - sA sA - / C lA lA lA b / W - lA - lG / W u - sB t",
    "B214 2l:5x9 W sA - G lA / W lB - lS lA / W lB T lR lA",
    "B215 2l:7x0 C lP lA G sA / W u sA T u / C - - b T / W - lA lB u / W - T - - / W - lB sP u / C - b - u",
    "B216 2l:4x5 W lB G - - / W sA I - lA / W lB lA - lA / C b u - - / W - sD - sA / C - u - sB / C - sD u u",
    "B217 2l:8x12 W - - t sA / C G - lB - / C - lC sA sA / W u lA sB lB",
    "B218 2l:8x4 C T G lD u / C lA b sB sA / C lG - lC sA / C - b u lA / W sB lA - b / C sA sA b - / W lA - lA sA / W u - lB sA",
    "B219 2l:5x0 C - - sA G / W lB lA sS b / W sB - lB lB / W T lA lS sB / W u lD lA b / W - sA u u / W I - u -",
    "B220 2l:2x12 W G lA lA - / W sD lB lA b / W u lA - - / W - lP sB lA / W - - lA lS / W sA lB b lA / W sA sB lA b / C - u u -",
    "B221 2l:4x0 W - lG - G / C sB - lG - / W sA lB sB u / C u u sA lS / W lD lA - lB",
    "B222 2l:2x1 W b - b G / W lS b - u / C lA u u - / W lB sA - sA",
    "B223 2l:6x4 C lA - lB lA / W G sB sA - / W - lB - sA",
    "B224 2l:2x1 W - sA G - / W b sA - lB / W lB sA lA - / W T t sB - / W lA b sB sB",
    "B225 2l:2x5 W sB - T G / W lB lB sB lG / W sA - lA T / W lB u - u / W - sA - lB / W - T u T",
    "B226 2l:5x12 C - lA b lA / C G lA t sA / W - - lP lA",
    "B227 2l:1x9 W lA lA G u / C lR lA lA lA / W - - lA sB / W - lR sA lB",
    "B228 2l:1x4 W sA sB lA G / W b - lA u / W sB - - -",
    "B229 2l:5x9 W sA lA - lS / C G t u - / W u T sA u / W lA lA - - / W b sD u b / C u lG - - / W I - u sA",
    "B230 2l:7x0 W G - lB lA / C u lG sB - / C T - lA sA / W u lA lA u / W - u - b / W lA - - sA / W T lB lA - / W u lA u lA",
    "B231 2l:5x4+6:16 W T sA lA G / C b lA H - / C lA lB - lA",
    "B232 2l:1x9 W G sA b lA / W lA lA lB lA / C u - lB sA",
    "B233 2l:3x12 C - sA lA lG / W G - lA u / C sA - - T / W - lP - - / W u u - sB",
    "B234 2l:2x4+6:63 W G - - lA / C sP b H lA / C - lG sA - / W - sB lA sB",
    "B235 2l:6x9 W lB - - - / W G lS lA - / C sA - sA b / C lA lB - - / W - u - -",
    "B236 2l:3x5 W - lA u G / C sA sS sS b / W u - lA lA / C lR lA lA lS",
    "B237 2l:8x4 W b lA sA G / W - sA sB lB / W lA lB - u / C b - - lB",
    "B238 2l:1x9 C G lA - b / W lA lA lB u / W lA - lG lG / C - - u - / C sA - - lB / C lA - - sA",
    "B239 2l:5x12 W sA G lA lA / W lA lA - lA / W lA lA - lA / W - - - lB",
    "B240 2l:2x9 W sA lA lS G / W - lA lA b / W lA lA - lS / W lA lB - u / W - - u lB / W b lA - u / W T sP I sA / W - lA t sA",
    "B241 2l:1x12 W - T lG - / W G u sA lA / W lA sA sA -",
    "B242 2l:3x1 W - lA sA - / W G - b lA / C u - - - / W T sS lS lB / W u lB - sB / C lA t lA - / W - lA lA -",
    "B243 2l:4x1 C lA u sA T / W G lC lA b / C lB lB u lC / W T lD lB - / W - - - - / W lA - - - / C lS lC lA sB",
    "B244 2l:3x5 W b lA lB G / C u lA b - / W u sA u - / C lB lA - lA / C u sB lA sA / W - sB lP sB / W b lA T lA",
    "B245 2l:7x4 C T G sA - / W u - sB lA / W sA sA - lA / W lA lS lA lB / W lA lA I sA",
    "B246 2l:8x5 C lA G sA lB / C sS lB - - / C - sA lB lA",
    "B247 2l:2x12 W sA sA lA T / W G - lA lA / W - - - lA / C u - - t / W b - - - / C - - b - / W - u - -",
    "B248 2l:6x1 W - lA lA - / C G lA lS lD / W - sP - sA / C lA lA u lB",
    "B249 2l:4x9 C sA I G - / W - lA sA - / W - lA t b / C u - lA - / W sA - - - / W - lA sA sS / W - lS lA lA",
    "B250 2l:6x1 C sA sA lB - / W G lB lB lA / W - lA sA -",
    "B251 2l:6x1 W - - G - / W b - T u / W lA - u lP / W - - - u / C b sA - lB / C T - sB lA",
    "B252 2l:3x4+6:63 W lA - G H / C u lA - lA / C - - - u",
    "B253 2l:5x4+6:16 C G - H - / C lP u lG T / W lS - - - / C - lA lG - / W sB T lA lA / W lA lG u - / C u T - u",
    "B254 2l:7x0 C lA lB G lB / W sA sA lB b / C - T sA sA / W lP lA T u / C u - lR - / W sA - sA lA / C lP sA sA - / W lA sA sA -",
    "B255 2l:7x0 W lA t G - / W lA T lA - / W sS lB lA - / W - u sA sA",
    "B256 2l:1x12 C - G lA - / W - u sA lA / W - b - lA / W sB lA lB -",
    "B257 2l:2x4+6:63 W sP I - lB / C G - lA - / W lA - H lS / C - - u -",
    "B258 2l:3x12 W lB sD G lP / W sA - lA lB / W t - lB -",
    "B259 2l:2x4+6:16 C - - sB sA / C G sA lB lA / C H - T - / W lA sA sA sB / W - lB sA u / C - lA b - / W lA lA t lA",
    "B260 2l:4x5 W lA lB G sA / C u lA - sA / W - - lA - / C sD - lA -",
    "B261 2l:3x0 W sA G lA - / C lA T lA - / C - u sB - / W u sA T lB / C - lP sB - / W lA t u lA / C T sA - -",
    "B262 2l:7x1 W sB - G lB / W sA - sA u / W u lA sD -",
    "B263 2l:4x12 W - sA G - / W lA lA sB lA / W lA - sA lA / W lS - - lP / C lB u u - / W u - lB lS",
    "B264 2l:1x12 C lA u G sB / W - sB - lC / C u T lA u / C sB lA sA sB / C sA sD u T / C lA - b u / C u t t lA",
    "B265 2l:5x4+6:16 W lR G u lA / W u T sA H / W T lA sB u / W b lA - -",
    "B266 2l:6x1 W lA G - - / W b sA lA sD / W sA b u sA / C lA u lA sA",
    "B267 2l:3x4+6:63 W sB t t lC / W G sB b H / C - lA sP - / W - sA lA sP / W T sA u lA",
    "B268 2l:2x4+6:63 W G H sB t / C - - sA - / W - sA - b / C - lA lG lA / W u lB - t / W lA T - -",
    "B269 2l:5x1 C sS - lA - / W G u b lG / C u sB - sA / C u lB u -",
    "B270 2l:7x12 W - sA - b / W G - lA u / W lA - I lP / C b sA - lB / W - - b - / W lA - - - / W u sD u sA / W - sP sA -",
    "B271 2l:7x4 C lB lB - G / W sA lA - - / W b sA sD - / C lA lA - t / W lP - lR - / W lA u - - / W - lA sA b / C u lB u u",
    "B272 2l:5x1 C - G T - / W b lA b lA / W sA lA T u / W - lB lD lA / W sD - - - / W sP sP lA -",
    "B273 2l:6x4 W - sA G sA / C lA sA T b / W sA lA - lA / W lA lA b - / C T - lA u",
    "B274 2l:3x5 W - sA sA G / W b sA - sA / W b - - lA / W I lG sS lA / W - lB - sD / C u u I t / C lB b - - / W - b - u",
    "B275 2l:7x0 W b lA G - / W lB lA b - / C lC lB - lP / W - b lA - / C sA b sA b / W T u sD sB / W T sS - lA / C lB sA lA lA",
    "B276 2l:3x4+6:16 C lA t - G / W t - lA - / C u H lB - / C - T - lA / W t - - u",
    "B277 2l:8x1 W G sA - T / C b - lA lB / W sA sA lB - / W lR sA - -",
    "B278 2l:8x0 C G T lB lA / W lA lB lA sA / W lG lA t sD",
    "B279 2l:4x4+6:63 W G - b lB / C H lG - sA / C - - lR lB / C lA lA lB lA / W sB lA lA sA / C lA sA lB lS",
    "B280 2l:2x4+6:16 W sA sB - lA / C G b H lA / C lD - lA b / W - lA lA lA",
    "B281 2l:1x5 W - G t sB / W lB I - - / W - - lA lA / W - b lA - / C lC lA u lA / C T lA T b / W - b - sP",
    "B282 2l:8x4 C sA lA - G / C lA - lP T / W lB - - u / C lA t sA lS / C - T sA -",
    "B283 2l:1x1 C lB - G u / W - - lA lB / W lA - t - / C - sB lA sP / W b sA t T / C lG lB lA - / C lA - T -",
    "B284 2l:6x0 W G lB - b / C - lB t sA / W b sA sP lA / C lC - sA - / C sA - lP - / W - lB lA -",
    "B285 2l:4x4+6:63 W - T - b / C G sB lB H / C b sA b T / W - - - - / W sA lA - u / W lB - lS lA / W lA - lA lB / C lS - - -",
    "B286 2l:5x9 W - lC G b / W lA sA - - / W sA - - - / W T b sA sD / W lA sB lB t / W lG sB - lR",
    "B287 2l:3x4+6:16 W G sA lA H / W u - b - / C - - - b / W lA lA - lB / C - T lR -",
    "B288 2l:3x4 C - lA lP G / W lC - sS - / W - - - lA / W lA - lA - / W t - lA u / C lA lA - u",
    "B289 2l:8x12 W G sB t - / W sA lA sD lA / W lA - sP b / C lB u lA - / W u lA lA u / C lA lG - - / W - b - T / W - sA sA -",
    "B290 2l:8x12 C sA - T - / W G sA - lA / W lA sB T T / W b T lA sA / W - lB - - / W - lB u lB / W sP lG sA lA / W - - - sS",
    "B291 2l:6x5 C - sA - G / C lA lA lA lA / C T - u sB / C sA - - sA",
    "B292 2l:4x4 C lA - lA G / W T sA t u / W - sB - t",
    "B293 2l:4x4 W lA G sB lA / W - - lA - / C lA lA - sA / C - sB sA - / W - b lA - / C T lA - -",
    "B294 2l:3x4+6:63 W - lA G lG / W sA sA sA sB / W H sB - -",
    "B295 2l:3x5 C sA - lC lB / C G lA lA sA / W lA - u sB / W I - T T / W b T lB - / W sA lB lA sP",
    "B296 2l:3x4+6:16 W lA lA u b / W G lA lS sB / C H sB sA - / W - - - - / W u lC lB -",
    "B297 2l:8x1 W G b - lA / W - sA lA sB / W sA lB lA sA / W - lA sA sA / W lB t u sA / W lA u lA lA / C t - b t / W lA lA - sA",
    "B298 2l:1x12 C lD G lA - / C lA - sD sB / W lB b lB lA / W lA - - b / W - sB - lS / W b - - u / W - - - u",
    "B299 2l:2x4+6:16 C sA lB sB G / C lS sP b t / W t H lP T / W b lP lA sA / C lA lA lB sB / C sA - T lB",
    "B300 2l:1x9 C t - - G / W - lA lB - / W - sA lB lA / C lA - lB sA / W b sA sA lB / C u sB lA lD / C lA u lA lA / W lS sA - u",
    "B301 2l:6x4 W sA G lS b / W - b sA sA / W sP - lA lS",
    "B302 2l:6x12 W sB G lP lA / C u T - lA / C I lA lA lB",
    "B303 2l:8x1 W - - lG G / W - lB - - / W u lB - lA",
    "B304 2l:4x4+6:16 W G H lA - / W lG lA lB - / W sB sA sP -",
    "B305 2l:7x4 C sP G - T / C - sA lB T / C u sA - lA / C sB - lA lB",
    "B306 2l:5x0 W lG lA sA lG / W G lA - lB / W lA - sB - / W sA - - -",
    "B307 2l:3x5 W - sS G lA / W - - sA - / W lA lB lB sP / W - - b - / W sD I sA - / W sB b - sA",
    "B308 2l:5x4+6:63 W - lA sP lA / W G - - - / W H - lB sA / W sA - - T / C sA lA - sA / W u sB - lA",
    "B309 2l:6x12 W lA lB G lS / W lA lA lA - / W u lB lA lA / C t b lB lS",
    "B310 2l:3x1 W - G sA lS / W - - - lA / W lA - lC - / C u - - lA / C - - T lA",
    "B311 2l:2x9 W - G b sB / W sB - lA - / W sD T u lA / C sB - lG u",
    "B312 2l:5x1 W sA - G T / W t sA lA u / W lB lA sA u / W - u lS lA / W lB sA - lA / W - lG - u / W lA sA sB sA",
    "B313 2l:2x12 W t - lB - / W G - b u / C lA - sD lA",
    "B314 2l:5x5 W lA lG G - / C - - - b / W - sB lA - / W u lD - lA / C lA lA u lB / W - u - sB / C lS u b lC / W sA u u lB",
    "B315 2l:5x0 W sB sA G lA / W t - lG u / W sA sA u -",
    "B316 2l:3x1 C - T G - / W - b - sA / W - - I lA / C lD - lS lA / W lA - u b / C lA lA - sD / W u - - lA / W u t lB -",
    "B317 2l:2x1 W G lG lA sA / C lA lA - lA / W - u lA - / W lB - lB sA / C lA b lB lA / W - - u -",
    "B318 2l:4x4 W - - lB G / C - sS lA lR / C u - - lG / W - sS sS sB / W sA sA - - / C - u T T / C lC sA sA - / C lC u sA lC",
    "B319 2l:4x5 W lA lS - lA / W G b u lA / C - - - u / W lA - lA - / W t - T lB",
    "B320 2l:3x0 C lB - G sA / C lA sA sA u / W - T lB u / C b sA - - / W - - - - / C lD - u lB",
    "B321 2l:3x12 W b sA - lA / W G lA sB - / C lA - lA T / W lA b - sA",
    "B322 2l:4x9 W - b G sB / W lA b T lA / C lB T sA lA / C lS sB sB t",
    "B323 2l:3x9 C lA - - u / W G lA - sA / C - u b - / W u sP - lG",
    "B324 2l:6x0 C - lA G - / C lB lB T lA / W sA sB lB sA / C lB u - lA / C u u - sB / W lA lB - lG / C - sA lB lB / C T lA lC -",
    "B325 2l:3x4 C - sA lA - / C G - - - / W - - u lA / W lA lA lB lA / W lB lB u - / W t lA u sP",
    "B326 2l:1x0 C G sB lG sA / C sA sS - sA / W - lD T - / C b lA sB b / W lA - - I / W sA sA T sA / W - - lA u / C lA sA - lD",
    "B327 2l:4x1 W G sA lR b / C lB - sA lA / W lA - b lA / W - sA sB - / W T sA - - / W lA u - - / C lA sA - -",
    "B328 2l:1x5 W lD - sP lA / W G b lA lC / C lA I - t / C - - lA u / W sA lA sA sA",
    "B329 2l:1x5 W lB T T b / C G T lA - / C u - - lS / W T lA - sA / C sA u - -",
    "B330 2l:1x5 W lR u lS G / W lA lB lB - / W lA b - sD / C lA - lA - / W lA t lB I",
    "B331 2l:2x4+6:16 W lA G H lA / W - lA - lC / W - lA - lA / C sB - sA sA / W u b u u / W - - lA sA / W sS - - sA",
    "B332 2l:1x9 C sA lA - G / W - sA lP - / W lA b - lA / C - lB t - / W sB u u lB / W lB - - -",
    "B333 2l:8x9 W G sB lA lB / C lA u sD lB / C u u - lC / W - - lB - / C u - lA lB / C lC lP u u / C lA - u lA / W sA lP lA -",
    "B334 2l:6x4 W G lA lA t / W sP - - lB / C sA b sS - / W - sA T - / W u sA b - / C u lD T -",
    "B335 2l:2x9 C lB - G - / C lG lR sD lG / C lB - - lR / W - u lR lA / W b sB sS lA",
    "B336 2l:5x5 C - G lA - / C - - - - / W - sD lA sA / W - - - sB / C I sB - b / W - lS - u / W T lB lB -",
    "B337 2l:5x12 W lA lA lG - / C G - sD - / W - b lG lG / W lG - - u / C lB I I b / W lG - lG - / C sB - sP - / W u - lA -",
    "B338 2l:6x12 W - G - - / C sA - T b / W u u sA - / C lP T lB t / C u sP lG u / C T sA lA t / C t lS lB u / C - - sB -",
    "B339 2l:8x5 W lA - sA G / W - - - - / W lP b - - / W - sB sA - / W - - sB lB / W sB T - lA / C b sA - - / C - lA u -",
    "B340 2l:7x5 W G - sB - / W lP I - b / W - t lP -",
    "B341 2l:3x12 W I lA G - / C u - lA lA / W lA lB - u / W lA lA lR -",
    "B342 2l:3x4+6:16 W lA sA G H / C - - - lB / W u sA b - / C lA lA b u / W - sB t lG / W - - lB - / W - lC lS lB",
    "B343 2l:8x0 W sB sA - lG / W G u lA u / W lA - u lA / W lA b - - / W u - sA b / C - lA lA u / C - - lA sA / W sA t - t",
    "B344 2l:5x12 C G lA sA lB / C sA b - - / W - I lA - / W - - - - / C b lA - t / C I b lA - / C u lA u I / W - sA - u",
    "B345 2l:5x12 W lA T sA G / W lA - - u / W - - lG lA / C - - lA lA / C - - - lA",
    "B346 2l:4x12 W - lA G u / C sA - lC T / C lA lG - - / W lB T - sS / C lA T - T / C u u sA lA / W - sA - u",
    "B347 2l:6x4 W G - - - / W - - lA b / C sB lS lG u / W sB - lC lR / W - lP - - / W u sA lS sA / C lA u - -",
    "B348 2l:1x5 C sP lA u lA / C G u - b / W lA lC b u / C lA sA I - / W lS u sA lA / C - - - lB / W b - - sA / C b lB u lS",
    "B349 2l:1x12 W sB G sA - / W - sP - lB / W u lG - lB / C lA T - lA / W sP lD lS b / C - lG b - / W u sA - T / W - - - lA",
    "B350 2l:2x1 W lA G - - / W t u lA - / C lA lC t b / C lA lP sB sA / W - sB lG u / C T lA sA lA / C lB u - sB",
    "B351 2l:2x9 C - b G T / W I b sA b / W lC lA - sA / C lS - lA u / W u lA u t / C - lA lA lA / C sD u sD - / C - lB - lA",
    "B352 2l:5x12 W lB G - lA / W lA lC b t / C - sB sA lA / W sA sD u lA / W u lA - b / W lB lP - - / C - lB - lA",
    "B353 2l:8x0 C G sP b - / C sD lA - lA / W lS lA u lA",
    "B354 2l:7x5 W lB lA lA G / W sB - - - / W - - u lA / W - sB sA lB / W - lA sA lA / W T lB - lB",
    "B355 2l:8x4 W lA lA I - / C G u t - / C u lP - lA / C lA u I b / C - T b - / C - lB - lA",
    "B356 2l:2x0 W lD G sB sA / W b - - lA / W lA sD lA - / W lA u - lA",
    "B357 2l:7x1 C - lA lA G / W lA T sD lA / W - sA lA - / W lA b sB sA",
    "B358 2l:5x5 C sB - - lB / W G - lA lB / C - - - lA / C sP lA lS lA / W - lG lA b / C lB - - sB / W sS - - lA",
    "B359 2l:5x4+6:63 W - - lG sA / W G sA sA b / W H lB lA - / C - b sB - / W I sA - sA / W - - lP - / C - u lB sA / W lA - lD -",
    "B360 2l:8x4 C sB lA lG b / W G sA lB sD / C T u T lA / W - u b lA / C - - lB sA",
    "B361 2l:2x4+6:16 C - t sP G / C lA - - lA / C H sA sA - / C u T lA lB / W - lR T lG / W lB lA lD - / C sA u sA t / W - - - u",
    "B362 2l:8x12 W lA G u - / W lA - lB - / W - b u lB / W - lS lB - / C lR lA - T",
    "B363 2l:1x12 W - lA - lA / C G lS lA u / W b - lB lS / W - u u - / W u b lS sA / W lA - sS lA / W - - sA sA / C u b lC -",
    "B364 2l:1x12 C sS lC G lA / W lR lD lA b / C - lA sA lB / W u - - - / W - T lA - / W - - b - / C b - lA lA / W lA lA sB -",
    "B365 2l:1x1 W - - G b / C - sB - t / C lA lA - sB / W T lA u - / C lA u lS - / W lC T b lB / W - sA - - / W u lC sA lA",
    "B366 2l:7x0 C lC - sA - / W G sA lB lA / C lB u - - / W - sS sA t / W lP lA - -",
    "B367 2l:5x9 C G - lG lA / C u lA sP - / W - - u - / W sB - lC lB / W lA lG lA u / C lD T u -",
    "B368 2l:3x4+6:63 W - lA - - / W G lA - lA / C lA lA H - / W lA sA b lS / W sA sB u sA",
    "B369 2l:2x12 W - lA lB - / C G lG - lA / C lA lB lR lA / C - lS lA b / W lC lA - lB / C u lA - lA / W - sB lA -",
    "B370 2l:6x1 C - t T G / C sB t u sD / W t - u sD / W b t u lA",
    "B371 2l:5x0 W G sB sB - / C lA lA - lA / C b lA u lR / C u - sA T / C lA lB - sB / W sD u - lD",
    "B372 2l:1x9 C lA lA - G / C - sB lG sB / C - lA u T / W - - lA - / C sA sA lB - / W - lC sP - / W lD I sB u",
    "B373 2l:2x12 C sA b G - / C - sB - lA / W - sB - u / W sA - - lA",
    "B374 2l:8x1 W b - - G / C lA - lA - / W lA - T b / W sP - sA lS / W lA u T - / C sA - lA -",
    "B375 2l:7x0 W G - lA lG / W sA - u - / C lA u sP - / W lS sB T - / W lA lA b lA / C b u u u",
    "B376 2l:5x12 W G lA - sA / W - - lA lB / W sD lA - - / W lA lA lS u / C lA lB - u / W lB - sS lB",
    "B377 2l:5x12 C lA G u lA / C lS T sA t / W T sA lA - / W - b t b / C - - - - / C - lG sA lA",
    "B378 2l:5x4 W - lA lA G / W lB lB sA lA / W - lA - T / W u - b lR / W I - - lA / W lA lA T - / C lA - u u / W lA - - lA",
    "B379 2l:6x4 C G lA sB - / W u lA sA lB / W lA u lA lA",
    "B380 2l:1x0 C T - T - / W G - lB u / W u - - - / C lA u sB sS / W u lG - b / W lP - - lA / C lA b lA lS",
    "B381 2l:3x12 C lA b lA u / W G lR - b / C - b - - / C - - u lA / W lC - lG lA / C lA sA - sA",
    "B382 2l:8x0 W lA G t lA / C T - b - / W - lB lA lR / W b - T lR / C lA lB lA sB / W - - - - / W lC t - lP",
    "B383 2l:2x0 C - - lA G / C sB - u sD / C lA lS lC lB / W lA - sB T / C lA lA lA - / W b lB sA b / C T u t b / C - - I lA",
    "B384 2l:5x4 C - b - G / C T - - lA / C lA T lG -",
    "B385 2l:4x1 W G sA sB sD / C - lA sA - / W lA - lA -",
    "B386 2l:7x0 W lA u G sA / C b sA - sA / W lS lB lB - / W T - lA lC / W lA sA - lA / W - lD sA lA",
    "B387 2l:2x12 W t lA sD u / W G lA T u / C lS lS b sA / W b u I t / W - lB - -",
    "B388 2l:2x1 W - G lA - / C lA sB lA b / W - lA - lA / C - - lA sB",
    "B389 2l:7x5 W - sB - b / C G lG lB lA / W - - lB u / C b - - lA / C lC sD T sA / C - t sS lA",
    "B390 2l:6x5 W - G sA lD / C lA u - T / W - lA lA lA / C b lB sA u / W - - - - / C - lA T u / W sB lA sA - / W u - - lS",
    "B391 2l:3x4+6:16 W sA T - G / W H lA b lA / W - b - u / C lA b sA sA / C - lA sA sA / W - - - lS",
    "B392 2l:7x12 W b lA G u / W lA lA lC lA / W sA - u - / W sA - u u / W T lG lD T / W lR - - lA / W I - b - / C u - lA lA",
    "B393 2l:2x12 C lA G - t / W u lA lS - / W lB b - - / C b u sD lB / W - sB u lA / W lA - - lC / W sA u - sA",
    "B394 2l:6x1 W G lA - lA / W - sA - T / W - - T lB / W lB lA lR I / W lC b - lA / C u T sP - / C lB sA - lS / C T sA - lA",
    "B395 2l:8x12 C - b lA G / W t lA lS u / W lB lB - u / C - lR - - / W - lA - b / C lA - lS lA",
    "B396 2l:8x5 W b lS G lA / C - - lA - / W sA T lB lA",
    "B397 2l:3x4+6:16 C lA lB lB - / W G - sS - / W H - u sB / W u u u u / W lG lA u -",
    "B398 2l:5x5 W lA sB - G / C b lD - lA / C lA lD sA u / W lB - lB lG / C u u u -",
    "B399 2l:3x4+6:63 W G lA u lB / C sS H lD lS / W sB lB I lA",
    "B400 2l:3x12 W G - - lA / W - sA - lA / W lA lB t - / W u T u sD / C t sA - -",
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
    printf("\nbus/bus-freshlist\n");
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
    printf("\nbus/bus-freshlist: Done.\n");
    for (;;) VSync(0);
}
