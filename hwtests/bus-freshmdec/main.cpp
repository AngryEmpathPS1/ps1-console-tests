/*
 * bus/bus-freshmdec - 400 fresh random blocks beside the MDEC's two channels together (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. Judge day's blocks are seen; a rule found on them counts once it holds on blocks nobody has looked at (experiments/clockmap/dmaerr).
 * WHAT. bus/bus-freshmdec' harness, words and output; the blocks by its own draw with another seed (mkfresh.js). HELD OUT: read the totals, not the blocks.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-freshmdec --quiet=6000`.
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
    "B001 1:32x1+0:32x1 C - lA G b / C lA - - H / W sA b sB lB / C lP lA lA u / W - lS b lA / C lB lA - - / C - sA - b / C sA - u lB",
    "B002 1:32x1+0:32x1 W lG - lR G / C lB sA lA lB / W H lA sA - / W - sA u u",
    "B003 0:32x1+1:32x1 W - lA G sG / W H sB b lG / W sA lB lA lA / C lA lC - T / W sA lA lA lA / W lB lA T u",
    "B004 1:32x1+0:32x1 W lS sA G H / W sB b - b / C sB lB sB sA / W sA lA - - / W - - sB u",
    "B005 0:32x1+1:32x1 W - - G H / W - t b lB / W lP lS lD lB / C - - sB lB / C u - - - / C lA - - sB / W lA - - T",
    "B006 0:32x1+1:32x1 C G - H - / C - - lB lA / W - lA b - / W - t lA lA / W - lA lG lR / W lB sA - u",
    "B007 0:32x1+1:32x1 W sS - lA lB / C G b u lB / W u lA H sA / W sA u u sB / C - b - u / C T sA u - / C - lA lA - / C lD lC - lA",
    "B008 1:32x1+0:32x1 C lG b T sA / C G - u - / W H t lA - / C u u T lA / W lA sA b u / W lA lS - lB / W lA b lA - / W lB - lA -",
    "B009 1:32x1+0:32x1 C b sA G - / W sA H lA - / W lS b lS sA / C lB u lA sA / W - sA u u / W T sB lB lA / C u - - lS / W - u lB -",
    "B010 1:32x1+0:32x1 W t G lA H / W lA T lB sA / W lR T - lG / W b lA - lD / C u T u lB / W lA lA - lA / C u t b T / C lB - - -",
    "B011 0:32x1+1:32x1 W lA G sP sA / W - sA H lG / C - lA lA b / W sB - lA - / C lB lA u lB / C lB - lD sB",
    "B012 0:32x1+1:32x1 W sB G - lA / W sB u H u / W sB - b lB / W - lB - - / C lA lA sB sA",
    "B013 0:32x1+1:32x1 W lA lG G H / C - sA sS - / W sB lA b T / W b - u u",
    "B014 1:32x1+0:32x1 W lA u - u / W G b u b / W - H - b / W lA u lA lR / W lA - u u / C - sA t T / W lB sA T u / C T lA - lA",
    "B015 1:32x1+0:32x1 W G lB H sA / W lB u u - / W sG lA u - / W lS lA t sB / C u u - - / W lA lA t sA",
    "B016 0:32x1+1:32x1 C sG - sA lB / W G - H b / W lA - lA - / W sB lB lB - / C u - lA -",
    "B017 0:32x1+1:32x1 W lB - lA G / C u lA sA b / W - H u - / C sB lA - u / W lA - lR - / C u sB - -",
    "B018 1:32x1+0:32x1 W - b lD lA / W G H - lA / W b - u sA / C lB - - sA",
    "B019 1:32x1+0:32x1 W lA lA lP G / W sB H u - / W lA lD - lA / C t lR sA -",
    "B020 1:32x1+0:32x1 W - G sA sA / C lS H t lA / W lA sG T - / C b lA - b / C lS u lG - / C - sB u - / W I - lA lA",
    "B021 1:32x1+0:32x1 W - G H lS / C sA b - sA / W - u - I / W sA u lA u / W - u u - / W sA lA - I / W lA - - b / C T - lB lS",
    "B022 0:32x1+1:32x1 C b lB - G / C - sA lA lR / C H lB sB - / W lB lA - sA",
    "B023 0:32x1+1:32x1 C - - G sA / W lA lP - H / W lP sA sB lA / W - - lA -",
    "B024 1:32x1+0:32x1 C lB G - - / W H lS - sB / W lA - - lB / C lA I b u / W - - b - / C - lA - I",
    "B025 0:32x1+1:32x1 C sB lA sG - / C G - - - / W lG lB H -",
    "B026 1:32x1+0:32x1 W lA - - G / W - H T lA / W lA - sB sA / C - - u b / W t sA lB sA / W lA lB lG u / W lA - T - / C - - T -",
    "B027 1:32x1+0:32x1 W G H lA u / W lA sA - sG / C - lD - -",
    "B028 0:32x1+1:32x1 W sA - lA b / W G - lB lB / W - H - - / W lD - lA u / W lA - sS T / W lG lB lB sA",
    "B029 1:32x1+0:32x1 W sA G lA lA / W H lB b - / W - sA - lP",
    "B030 0:32x1+1:32x1 W G I H b / W - sB sP lB / W - - lA u / C u lG lA u / C sG b - lB / W lS lC u u",
    "B031 1:32x1+0:32x1 C b - lA G / C lA - H sA / W b t b lA / C T lA u lS / W - T sA - / W T lA lA - / W - t u lA",
    "B032 1:32x1+0:32x1 W G sB lB H / C T lA u lA / W - - lA lB",
    "B033 0:32x1+1:32x1 W - - - - / W G lA lA H / W b lS u lP / W lB lB sA lB / W T lA - u / C lA T t -",
    "B034 1:32x1+0:32x1 W lA G u - / C b lR T H / C - lG lA sG / W - - - sA / W - b sA - / W - lA lA u",
    "B035 1:32x1+0:32x1 W G - - lA / C sA H lR sA / W - T - lA / W sG sA sA T / W lA - - - / W - sA - b / C - lP lA - / W sA sG u u",
    "B036 1:32x1+0:32x1 W lA - lA sS / W G lA lD - / C sS H lA u / C - lG lC -",
    "B037 0:32x1+1:32x1 W lB lB G lA / C H b lD lA / W sB lA T sA / C - lP - sA",
    "B038 0:32x1+1:32x1 C lA t lR u / W G T H lB / W b sS lG lA",
    "B039 0:32x1+1:32x1 W b G - t / W sS sA sB H / W lA lB lB sA / W - sB u lA / W lB t lA sG",
    "B040 0:32x1+1:32x1 C - lA lA G / C sB lA lA u / W H sA b u / W b lB sP lS",
    "B041 0:32x1+1:32x1 W sA G lB sS / C sA u sA H / W sP lA sA - / W u lA T - / C - lA - u",
    "B042 0:32x1+1:32x1 W b - G H / W lA sA u - / C I b sA - / W lA lD b lA / W sS lP u T",
    "B043 0:32x1+1:32x1 C G - b lB / W u lA H - / C lA lA lA lA / W lA - u - / W lC lB sS T / W sA lA - lG / W sA sB - - / C lB - lA sA",
    "B044 0:32x1+1:32x1 W lS G u H / W lA - sA - / C sA sA lB - / C sB b - T / W lA T u - / W lC - b sA / C sA - lA lC",
    "B045 1:32x1+0:32x1 W - G lB - / W t H - lP / W sG lA - lS / W u lC sP - / W sB - - - / W lA - - -",
    "B046 1:32x1+0:32x1 W G - H lA / W lA - lB sS / W lC lA lA lA / W u sG - b / W - - sA - / C lB - lB T / W - b lB -",
    "B047 1:32x1+0:32x1 C G - T b / W H - lB lG / W - sS lA lB / C b - sB lA / W b T - -",
    "B048 1:32x1+0:32x1 W lA u G lA / C u sB H u / C lB - T lB / W b - lA lA / C - sB - - / W sA b u lB",
    "B049 1:32x1+0:32x1 W lS G H - / C lA lA lA lG / W u sB - lA / W lA b u lA / C lA u u lA / C - lA lB I / W - lA - - / W T lA - -",
    "B050 1:32x1+0:32x1 C - G lG sA / C H lS lB b / W - sB - - / C sG b - -",
    "B051 0:32x1+1:32x1 W lP b sA G / C t u u sB / W H b sA lG / C - b sA - / W lA I lA - / C - - I lA",
    "B052 0:32x1+1:32x1 C lD u b T / W G lA lA H / C sA - - -",
    "B053 0:32x1+1:32x1 W I G - lA / W b H lA - / W - sA sB sB / W b lA u -",
    "B054 0:32x1+1:32x1 W lA lA sA sA / W G - u H / C - sB sA sA / C u - lC u / C sA b - -",
    "B055 1:32x1+0:32x1 C T - sS - / W G lA - sA / W H sA sA - / W - lA - -",
    "B056 0:32x1+1:32x1 C lA G - - / W H sA lA lB / W - - u - / C b lB T sA / C - - u lA / W sG T - sA",
    "B057 1:32x1+0:32x1 W - sB G lA / W lB u - lB / C H - lS sA / C - sA lB sS / C lS b sS - / W u lA - lA / C b - sA -",
    "B058 1:32x1+0:32x1 C lA - u sB / C G lA lP - / C sB H lA sA / W sA - lA sA / W - sA sA - / W u - lS sB / C - lG sA lA / W lA lA lA -",
    "B059 1:32x1+0:32x1 W - - G lA / W sS b lA H / W lA lB - lA / W - t b sA / C lR b - lG / C sA - lR - / W u lS lB u / C - - sB -",
    "B060 0:32x1+1:32x1 W b - T - / W G - - sA / W lA lB H sA / C b lD sB lG",
    "B061 0:32x1+1:32x1 W sA sG lA G / C H lS lG sB / W T u b lB / C sP u u lA / W - - T u / W u - u I / W b sA u - / W b lA lA T",
    "B062 0:32x1+1:32x1 W b t b G / C - lA H b / W u lA sA - / C sB lP - lB / W lC - - sB / W sA I sB u / W - - u lB",
    "B063 1:32x1+0:32x1 W lA sA lA - / W G b H - / C lC lC b sA / C lA lR sA - / W lC lB lA -",
    "B064 0:32x1+1:32x1 W lA lC G b / W - - H lA / W t u - lB / W - - lA b / W - lB u - / W - - lA - / C T - - - / C - lA lP -",
    "B065 0:32x1+1:32x1 C G lP H T / C sA sA sA - / C b lS u -",
    "B066 1:32x1+0:32x1 W lA lB G lB / C H - sA - / C sA - lA - / C sA lA b sP / W - sA lB -",
    "B067 1:32x1+0:32x1 C sB G lA - / W - H - u / C sG sB lC - / W T sA sA -",
    "B068 0:32x1+1:32x1 W lA sA - G / W sA - - u / C lA H sA u",
    "B069 1:32x1+0:32x1 W lA u - - / W G - sA lB / W - - H u",
    "B070 0:32x1+1:32x1 W lA G b sB / W lB lA H b / C sB lA lR b / C - T u sA / C - lA u lR / C - - - u",
    "B071 1:32x1+0:32x1 W G lB u lA / C - I H - / W sP lG - - / C u - lA T / W I - - -",
    "B072 0:32x1+1:32x1 W lA G lB - / W sA H u u / C - - - - / W - u u b / C lA sB u u / W lA - lA -",
    "B073 0:32x1+1:32x1 C lA G lB lA / C H - lB lA / C lA lS b u / W u lS lB -",
    "B074 0:32x1+1:32x1 W - G lA lA / W H - sA - / C - lP - -",
    "B075 1:32x1+0:32x1 W lA - sA - / C G - - - / W H u lA -",
    "B076 0:32x1+1:32x1 W T G H lD / C t t lS b / W t u sG - / W b u lA sA / W - sA - - / C lR - b T / W - u lA - / C b sA - -",
    "B077 0:32x1+1:32x1 C lA G - sA / W u H b lA / C - t lA - / C lB t u - / W u lD sG lB",
    "B078 0:32x1+1:32x1 W lA sB sA G / W - lB lA H / W sA - b lD / W lA lA lA lA / W lG u T lP / C sA - u sA / C - lG - lD / W - lA sB sP",
    "B079 1:32x1+0:32x1 W - T - G / C lD H b sA / W sA lA lG u / W - lA - lB / C sA sA - u / C - - lB u / C lA lG lB lS",
    "B080 1:32x1+0:32x1 W G - lA lA / W H - - sA / W - lA sS lA",
    "B081 0:32x1+1:32x1 W lA u lA u / W G sA lS lA / C sG H - lD / W - lA - I / W lA - T - / W lA lA - I",
    "B082 1:32x1+0:32x1 W b - sA G / C sS b - H / C lA - - lA / C b u u u / C lA lA - - / W lB sB sA lA",
    "B083 1:32x1+0:32x1 C G I - H / C u sA lA lA / C sS u - -",
    "B084 0:32x1+1:32x1 W lA lA - - / W G - - lA / W H T - lA / C b t lA sA / C t u lD u / C sA sB - lA",
    "B085 0:32x1+1:32x1 W lB b G lG / W sB - H sA / W b u - sA / C T - lA u / C t lA b - / W b - - u / W lA b T u",
    "B086 0:32x1+1:32x1 W sA - G sA / W lA H lS u / C lP b sA - / W - - lG sB / W lB lS sA sG / C u - u lA / W lA - T sA / W lA lA - T",
    "B087 0:32x1+1:32x1 C lA lA - G / C - lC H lA / W - - lR sA / W - u - lA / C b lR lG lA / C sA - - u / W b sA lR -",
    "B088 1:32x1+0:32x1 C b G sS - / W sS lA lS H / C lR sA sA u / W sA lB - sA / W lA u sA T / W lA sA sB -",
    "B089 0:32x1+1:32x1 W - lA - - / W G lG lA lC / W b lA H sA / W lB b lB - / W - lC - -",
    "B090 1:32x1+0:32x1 W - b - G / C T H sA - / W lA lA lB lB / W lA lA u sA / C sA lB b - / W lA sA sA lB / C sA lA lA lB",
    "B091 1:32x1+0:32x1 C G sA b H / C - lA - u / W sA T - u / W - lA - lB",
    "B092 0:32x1+1:32x1 W - G lA lA / W H lB b lA / W - - lS lA / C lD lB - - / C sB lA lA lA",
    "B093 0:32x1+1:32x1 W lA G lA T / W lS H b - / C - u - sA / C - sA lB b / C - sS lA - / W - - lA lS / W u lB lA - / C lA lA - lD",
    "B094 1:32x1+0:32x1 C lA lA lB G / W - sA H lA / W lA - - sB / C - u b lA / W lD lA lG lA",
    "B095 1:32x1+0:32x1 W G I lA sP / W lA H - - / C lA lG b lA / W lA lS lB u / W lA - lA - / W lA u lA -",
    "B096 1:32x1+0:32x1 C sA - G - / W - lA lS H / C lA u - sA / C sB - lA -",
    "B097 0:32x1+1:32x1 C lG - G - / C - lB lA - / W H lB sA sB",
    "B098 1:32x1+0:32x1 W G - - - / W - - H lA / W sS b t sA",
    "B099 1:32x1+0:32x1 C - lB - G / C H - lA T / C lS u lA sP / W - lA - lB / C b lB b sA / C b u lR -",
    "B100 0:32x1+1:32x1 C G - lA lA / W sA H - - / C - lS - - / W lA lS lB -",
    "B101 0:32x1+1:32x1 W G lA - lB / W H T - lA / W lA b - lB / W I - lA t",
    "B102 1:32x1+0:32x1 W - lA G sA / W H u - sA / W - T - -",
    "B103 1:32x1+0:32x1 W G lC H I / C - lA b lC / C sA sA - - / W lC lR b sA / W sA - sA t / W lA lA - lA / W lB lA sA lA",
    "B104 1:32x1+0:32x1 C lA lS - lS / C G - H u / C T - lG sA / C lA - lA -",
    "B105 0:32x1+1:32x1 W sP sA sA - / C G sB - sB / W sA H - lA",
    "B106 0:32x1+1:32x1 C lA - sA G / W lP - H t / C - t lS -",
    "B107 1:32x1+0:32x1 C G - - H / W - lA - - / W lA sS u lG / C lA - sA lD / W lA sB lB u / C sG sA - lP / W - u T sA",
    "B108 1:32x1+0:32x1 W - t - - / C G sA t H / C lB sA sA u / W sB sG - u / C sB lA - lA / W sA - - lA / C lR - - - / C lA lB sA -",
    "B109 0:32x1+1:32x1 C lA sB - G / W lC H T lB / W - u - lA",
    "B110 0:32x1+1:32x1 W - b - G / C lA T lA b / W lA H - -",
    "B111 0:32x1+1:32x1 C T T G lA / W H sA lA lA / W sB sA lB - / C lG lA lA - / W sG sP sA - / C sA b sA sA / C lC b u lA / W sA - sA -",
    "B112 0:32x1+1:32x1 C - G lS u / W b lA H lA / C lD sA lG lA / W lA lB sA - / W u - u sS / C u sA lG - / C - u lA -",
    "B113 0:32x1+1:32x1 W lA sA G sA / C H u b lB / C b u b - / C sA - - - / C lA lA lA sA",
    "B114 0:32x1+1:32x1 W - lA G lA / W lA - H b / C - sA - -",
    "B115 1:32x1+0:32x1 C sA lA G sP / W H lC lG sB / C - - lA T / W - u b - / C b lA lA sA / W lA lA b T / W - t - -",
    "B116 0:32x1+1:32x1 W lA G H - / C sA - lA lB / W lA - - u / C lS - sB lA / C lS - - -",
    "B117 1:32x1+0:32x1 C lS sA G sB / W lA b H sA / C lB lA b - / W - - lS sA / W u lD - sA / W lA u - lG",
    "B118 0:32x1+1:32x1 C b G - H / W sA - lA lA / W lA lB - sA / C sA lA sB - / W b lG - lB / W - T T sP / C - sP - T / W lS lA lA sP",
    "B119 0:32x1+1:32x1 W - G lB - / C H lA - u / W u u lA -",
    "B120 1:32x1+0:32x1 W lA T lA lB / C G lA u H / C u u u -",
    "B121 0:32x1+1:32x1 W G - lA lR / W I T H sA / W b lD sA lA / W lA - lA - / W u sA u lA / W b lB sA lA / C sA - sA lA",
    "B122 1:32x1+0:32x1 W lA - G u / W sA - H lA / W lA u lB - / W lA T sG T / W sB lA - -",
    "B123 1:32x1+0:32x1 C G - T lA / W H - u T / C lP u sG - / W - - - lD",
    "B124 0:32x1+1:32x1 W - lA G b / W H - - sA / W sB sP T lA / W - - - lB / W - lA sA lA / C u lD - u / W lA b - lA",
    "B125 1:32x1+0:32x1 W lA lB - G / C - lA H - / C - - lA t / C lA - sA - / C u u u -",
    "B126 1:32x1+0:32x1 W G - lA - / W H T u - / W lA sA T lA",
    "B127 0:32x1+1:32x1 W - lA sS lA / C G - H u / C - - lB lA / W - - T t / C - b - lA / W - sB lB - / W T - - sA",
    "B128 0:32x1+1:32x1 C lA - b sB / C G sS H lA / C b - b - / C - sA u lA / C sB - b sA / W sA - lA lA / W sA - sA u / W - lA lA lA",
    "B129 1:32x1+0:32x1 W lA G b u / W lP u - H / W b lA - t",
    "B130 0:32x1+1:32x1 W t G lA - / W - b H lB / C - - lA u / C lP - lD - / W u sG b lS / C - lA u lA / W lA - lA T / C lB lB lA lR",
    "B131 0:32x1+1:32x1 W G - lB sA / W sA H - sA / C u u - - / W T - sA sA / W u lA lB sS / C - sG u u / W - lG - lA",
    "B132 0:32x1+1:32x1 W lA G sA sA / C lP sB H sP / C sA b lB sB / C b - lB lA / W lA - u b / W T lA lB lA / C lS u lD lB / C b - - -",
    "B133 1:32x1+0:32x1 W sA sB lA G / W lA lA H - / W lA b u I / C sA u u lA / W T lA lA lA / C lA u u lA / W sA - - -",
    "B134 1:32x1+0:32x1 C lA - G sA / W H sA u - / W lA lA lA -",
    "B135 1:32x1+0:32x1 W lA G - lA / W H sA lD - / W I u lA sA / W u lA lB u / C sA sP b lA / C u - - - / C - lA - lG / W sA - sS -",
    "B136 0:32x1+1:32x1 C - sA lA sA / W G lB H sA / W b lA u T / W I - lA - / W sB sA lR lA / C T - - - / C - u - b / W sP b sB sP",
    "B137 0:32x1+1:32x1 W - lA - G / W lB b sA - / C lB H lR u / C - lB T T / C lS sA lA u",
    "B138 0:32x1+1:32x1 W T - - G / W lR sA - H / C u u u u / W - - - lA",
    "B139 1:32x1+0:32x1 C sA lA G lA / W - lD lA sA / W H - sA u / C - lG - lA / W - - - T / W lA lC - lA / W sG lA sP lG / W lA u lG lB",
    "B140 0:32x1+1:32x1 W - sP - G / C lA - T - / W H - lA b / W lB lA lA - / W lA T T lB / C lA t - lS",
    "B141 0:32x1+1:32x1 W - G sG lA / W lA lB sB H / W u - lA lB / C lB - lD b / W - b - - / C I - - - / W lR - - b / C lR u sA -",
    "B142 1:32x1+0:32x1 W lA lB G lA / C lA - - t / W H b I lB",
    "B143 0:32x1+1:32x1 W lA sB b G / C b sA H sA / W - lA lA lB / C - t T sP / W T lR lR - / W - - - -",
    "B144 0:32x1+1:32x1 C b - lB G / W lA t lG lB / W H - lD lA / W b lB b - / C - lP - T",
    "B145 0:32x1+1:32x1 C - - - G / W lB - H - / W sA lA T lB / C b sA - sA / W - lS - u / C T sB lB u",
    "B146 0:32x1+1:32x1 C sS lA lA G / W lA lA sA - / W u H sB - / W lA - - T / W lB lA - T / C - - - - / W - - - lA / W - u - -",
    "B147 1:32x1+0:32x1 W sA G - - / C - lA H sA / W - - - sB",
    "B148 1:32x1+0:32x1 W - - lC t / W G lA H - / W lA - sA lA / C - t sA T / W b u - t / W b - lC sB / W u sB lA -",
    "B149 0:32x1+1:32x1 W lC G lA sA / C b lA H sA / W lB b - lA / C - lA t lA / C - b sB sG / C lA lG sB u / W - b lB lA",
    "B150 0:32x1+1:32x1 W G lA H lB / C lA sP lA sA / C T - lA u / W - lA sA b / W - lB lB - / W - lA - t / C b I - lA",
    "B151 1:32x1+0:32x1 C sS lA G - / W lB b - b / C H sA - - / C lD lA - - / W u T lA lG",
    "B152 1:32x1+0:32x1 W lB - lA G / W H - lA sA / W - sA lA lA / C lA lA - lA / C - - - u",
    "B153 0:32x1+1:32x1 C b sB G lS / C H - T lA / C sA lA lP -",
    "B154 1:32x1+0:32x1 C - - lA G / W sA H u sB / W u sA sP b / W sA - lA - / W - - sB sA / W lA lB lG sA / W sB lA - sB",
    "B155 0:32x1+1:32x1 W G lA - - / W sP lB H - / W lA - sB lA / W - - - -",
    "B156 0:32x1+1:32x1 W lB sA sB G / C lP sP sP sA / C H lA lA T",
    "B157 0:32x1+1:32x1 C lA T lA G / C lA H lA lA / C lA - lA u / W lA lB - -",
    "B158 1:32x1+0:32x1 W I G I - / W lA lA H sA / C lS lA - u",
    "B159 1:32x1+0:32x1 C sA G H b / W lA u sB - / W lA lA - sA / W u sA - - / W sA - lB T",
    "B160 1:32x1+0:32x1 W - G - lA / C b sP sA H / C lA lA lG lA / W sB - - lA / W T T - sA / W u - lB u / C lA - lA -",
    "B161 0:32x1+1:32x1 W G - - lA / W sA H sB sA / W lB - lA b / W lS I lA sA",
    "B162 0:32x1+1:32x1 W - b - lA / W G lA sA - / C lR b H I / W I u lA sA / C sA - u lA / C lB lA u - / C lB - sA lB / W - lA - lB",
    "B163 1:32x1+0:32x1 W G sP sB H / W - I - - / W - sA lA - / C b lD lB -",
    "B164 0:32x1+1:32x1 C - G sP - / C lA b lA H / W T sB lB lA",
    "B165 1:32x1+0:32x1 W lA G T H / C - lG - lR / C b lB T - / W lD - - lR / C lA u - lA / C - lD u lP",
    "B166 1:32x1+0:32x1 W lA - - b / W G lS lG b / W sB - H lA / W - - lA sA / C lR - u T / C - - - lB / W lA - lC lA",
    "B167 1:32x1+0:32x1 W G lB - sA / C lS H - - / C T u sB lA",
    "B168 0:32x1+1:32x1 C lA sA lG lB / C G b lA - / W H lG lA lB",
    "B169 0:32x1+1:32x1 C G lA H I / W u sA lB lA / W sA b sB lA / C sA sA - lA / W - - - u / C - b u T / C - T lB lA / W sA lA u -",
    "B170 1:32x1+0:32x1 W G lA u b / C lA H b lA / W - - - lR / C - lA b sA / C lR lR T lA / W sA - lS T / C - T - b / W sG sB - sB",
    "B171 1:32x1+0:32x1 W G - H lB / C T sA lA u / C lA - b lB / W - lA - b / C - - - - / W lC lA - I",
    "B172 1:32x1+0:32x1 C lA - G - / C - H lB - / W - - - lB",
    "B173 1:32x1+0:32x1 W lA T G u / W sG lA u H / C - - lA - / C I - - u",
    "B174 0:32x1+1:32x1 W b lA G b / W lG u T - / W H sA lS sG / C - sA u u / C sA sA lA b / C sB sA u sG / C b - b - / C sB - lA sP",
    "B175 1:32x1+0:32x1 C lS - lA G / C H - - b / C - - lA lA / W - - sB lR",
    "B176 1:32x1+0:32x1 C b G - H / C lG sA b lS / W lP u u lA / C - lA lA - / C - sB sA lA",
    "B177 1:32x1+0:32x1 W - lA sA G / W lG sA lA sA / W lA H sB - / W - - lB u / W sB - lA lR / C - b lA lA",
    "B178 0:32x1+1:32x1 W lA lA - G / C sB H sA u / C - sB T u / W lA b sB lA / W lA lB lA lA / W - lA u -",
    "B179 0:32x1+1:32x1 W G - H lA / W lA lA - T / W lA - - - / C - - - lA / C lR - sA lB / W t lS b - / C - sA sB - / C I - lA -",
    "B180 1:32x1+0:32x1 W lA - - T / C G lA u - / W H - - lA / C lC - - lA",
    "B181 0:32x1+1:32x1 W lA sP G - / W lA lB H t / W lR t - -",
    "B182 1:32x1+0:32x1 C - G - - / W sB lB sA H / C lB sG - lA / C - - - lA / W - u - -",
    "B183 0:32x1+1:32x1 W sP sA lR G / C lA H - - / W - t T lB / W sS lA lD -",
    "B184 0:32x1+1:32x1 C G lB sA lG / W lS H lA lA / C - b - - / C sA - T sB / W lA - - u / C lA u u lA / C - sA - lC",
    "B185 1:32x1+0:32x1 W - - - lC / W G t lA H / W lA - - - / W u sA u - / W - T lA u / W lA - - T",
    "B186 0:32x1+1:32x1 C lA sP G H / W sA lA lB lB / W - b T - / W lA u lA sB / W - b - sA / W - - - lG",
    "B187 1:32x1+0:32x1 W G sA lS H / W b u sA sA / C sS u sA - / W lP T lA I / W sA T u lA / W sB lA lG lA / C lA lA u sA / W - t - -",
    "B188 1:32x1+0:32x1 C lA u sB - / W G - H lG / C sB lB sB lA / C - lA b lA / C u lB - - / W - sB lA sB / W lB sA lB - / W u - T lB",
    "B189 0:32x1+1:32x1 W lB - G - / W lP u sA H / W - T - sA / C T - T lB / C sA lG - lS",
    "B190 0:32x1+1:32x1 W sP sA G H / C lB - lA u / W - b u lB / C lA b - u",
    "B191 0:32x1+1:32x1 C lA lA - G / W T u lA lR / W H lA u - / W - u lB T / W lD lB lB -",
    "B192 0:32x1+1:32x1 W b T u sB / W G T - u / C - lA H - / W - - u - / C u u lA - / C lA - lB - / W - u - sA / W u lA lA sB",
    "B193 1:32x1+0:32x1 C lA lA - G / W lB lA H u / C b lB lA -",
    "B194 1:32x1+0:32x1 W lA - G lA / W H lA lA - / C lA b t lA / W lA sB lA u / W - b sA sA / C sA u - -",
    "B195 0:32x1+1:32x1 W G H lA b / W sB u - u / C lB - sA lS / W lC - u sA / W u lB - - / W T lR - -",
    "B196 1:32x1+0:32x1 W lA sG - G / C sB lA T - / W H lA b u / W - T b sA / C lG T lA sA / C sS b lA u / W u sP T -",
    "B197 0:32x1+1:32x1 C sB sA T G / C lA H sP sA / W sS lA u u / W b sS T lA / W - b lS sA",
    "B198 0:32x1+1:32x1 W lD G T - / C - - H sA / C T - sA - / W sG lS sP - / C sB - - lD / W T - - - / W - lA sA -",
    "B199 0:32x1+1:32x1 W lB sA lA - / C G - t - / W b H lG u / W u lS - lA / C - lA sP lG / C lB - sA lA / W t b lA lA",
    "B200 1:32x1+0:32x1 W lA - G sS / W H lC lG u / W sA sA - -",
    "B201 1:32x1+0:32x1 W sS lB G H / W sA - lA sA / W u lS - -",
    "B202 0:32x1+1:32x1 W sA - sA G / C - lS - sB / W - H T u / C sB - - lS / W - - - -",
    "B203 1:32x1+0:32x1 C lA u u G / C H b lB lA / W b u lG lA / C sB lB t sG / W lA - - - / W T sA u -",
    "B204 1:32x1+0:32x1 C lA - G sA / W H - - - / W - - - -",
    "B205 1:32x1+0:32x1 C lB sB lD sA / C G lA H lA / W lA - lA sA / W - lA sG b / C sB - b - / W - - lR lB / C - - lR - / W T T - sB",
    "B206 0:32x1+1:32x1 W lA - G lA / W H u lP - / W t - sA lA / W t t - -",
    "B207 1:32x1+0:32x1 W G T lA H / W b I lC - / C u lA sA T / W sA b lA u / W lA lC - t / C lB - - u",
    "B208 0:32x1+1:32x1 W G H t - / W - - sA - / C sG - lA - / C T T lB sA / C - - - b / W sS b - - / W - lA t - / W lA sB lA lA",
    "B209 0:32x1+1:32x1 W - - - G / W - - H b / W - - lA - / W - - - lA / C - lB lA lA / W lA T - - / C b - - lB",
    "B210 1:32x1+0:32x1 W lB lA sB G / W - lA sG lG / W H - u - / C - lA - T / W lA u lB sA / C I - lA lA / W - - lA lA",
    "B211 1:32x1+0:32x1 W - G sB b / W H t sG - / C - lB lA - / C lA lB - -",
    "B212 0:32x1+1:32x1 W - lC lC G / W - t H - / C lA - I - / W b - lA b / C lA b - lA / W lP lA sA sA",
    "B213 0:32x1+1:32x1 W sB b G lB / C lD sA H lS / C - T - u",
    "B214 1:32x1+0:32x1 C lA G b - / W sG lA lA H / W lA - lA u / C u T - -",
    "B215 1:32x1+0:32x1 C lA u G - / C - - - t / C H lA sB sA / C lA u lB sA / W - u lA lB / W b lA - -",
    "B216 0:32x1+1:32x1 C lA lA - lA / C G u u sA / W lA lB H sB / C sA - sB - / W T lR lA sA",
    "B217 0:32x1+1:32x1 W lA b - G / W - b - lA / C H T u lC / W - sA lD lA",
    "B218 0:32x1+1:32x1 C b lP lG u / C G sA sB T / C H sB - lB / W - I - sA / C - b sS lA / W sB lA lA lA",
    "B219 1:32x1+0:32x1 C - b - - / C G lA t lA / C sA H lB sB",
    "B220 0:32x1+1:32x1 W T G - u / W H lA lS u / W lA b sG u / W - sB t - / W lA b u - / W - - sA lA / C lA sB lB -",
    "B221 0:32x1+1:32x1 W sB sA G lA / C H sG - lB / C sB lC lB u / W - u sP - / C lA b sA - / W sA lA lA -",
    "B222 0:32x1+1:32x1 W G H b t / W T - lA b / W - - sA lR / W u b lS lC",
    "B223 1:32x1+0:32x1 C - G lA H / W lB u lA lA / W - - - lA",
    "B224 0:32x1+1:32x1 W - sA - G / W - sS sP - / C lA H - lB",
    "B225 1:32x1+0:32x1 W sB G H sB / C lB - sB lA / C lA u I lB / W lD - u sA / W lB sB - - / W u - sG lA / W sB lS lA lA / W - lS - lA",
    "B226 0:32x1+1:32x1 W T sA G H / C sA lA b - / W - - lA - / C sB t lR b / C u - u sA / C lA lB - lG",
    "B227 0:32x1+1:32x1 W G lB - u / W H - sG sA / W u b sA sB / W - sA - u / W b lB b - / W sB I - -",
    "B228 1:32x1+0:32x1 C b T G H / W sA - lA lA / W - - - -",
    "B229 1:32x1+0:32x1 W lA sB lC lA / C G lA - b / W H - lA lA / W lA lA sA -",
    "B230 1:32x1+0:32x1 W lA - sA u / W G - lA H / W - lG lB u / W lB sA - sA",
    "B231 1:32x1+0:32x1 W G - H sB / W T lB - sA / W sB - lA lB / C u - b lA / C sA lA lA lS / C lP sA u - / W b - - lA / C b - lD lB",
    "B232 1:32x1+0:32x1 W T G sS - / C H b lB u / C sA b - lA / W u lB sB lA / W u lB - - / C lA - b - / C - - - -",
    "B233 1:32x1+0:32x1 C b G - lA / W u H lC sS / C lG lS b lD / W u - b lB / W sA - sG lD / W lA lB - lA / C - - - -",
    "B234 0:32x1+1:32x1 C lA G lA sA / W H - b lP / C lS lC lA lB / C - sA sG b / C T lA - - / C lB - b lB / W lA - - sA / W lB - t -",
    "B235 1:32x1+0:32x1 W - lB lB G / W T b - b / C sA H - - / W sA u - - / C lB sB u - / C b - u - / W lC lA - T",
    "B236 1:32x1+0:32x1 W lA - G lA / W u sA sA H / W sP u lA lA / C sB - sB lA / W - sA b T / C sA - t -",
    "B237 0:32x1+1:32x1 W G - lR - / C b - H sA / C - sG sA - / W - lA lB lR / C - lA u T",
    "B238 1:32x1+0:32x1 W T T lA G / C - sA H - / C t lA lA lA",
    "B239 0:32x1+1:32x1 W - G - - / W sA H sA t / C lA lA sA u / C b - sA b / C u u lB lD / C - lB b - / C lR - lA lA / C lB b lA -",
    "B240 0:32x1+1:32x1 C T T - lA / C G sB u H / C - - lA T / C - lA t u / C - - sB lA / W T lS lP lA / C lA b - u / W lA u sB sB",
    "B241 1:32x1+0:32x1 W sB G lA u / W lG T H sA / C - - sB I / W - I lA - / C lA u u - / C - - lA b / C - b sA lS",
    "B242 0:32x1+1:32x1 W lP sA G u / W lA T I - / C H lA sB lA / W b - u lA / W lB sA u lA / C sA u sA lA / W lB - b sB / W - lB - -",
    "B243 0:32x1+1:32x1 C G lA - - / C lA H u lB / C - T - T / W lR lB T sA",
    "B244 0:32x1+1:32x1 W lA u - G / W t - - - / W u H sA lA",
    "B245 1:32x1+0:32x1 W - G H b / W lA lA lA b / C u T lA - / W - lA lA T / W u lR u - / W u t lA lA / C lS - u sB",
    "B246 1:32x1+0:32x1 C G sA lA u / C sA H T sG / W - - T - / W - sA lA u / W u u lA u / C lB sB T lA / W - - u t / C u lA sA t",
    "B247 0:32x1+1:32x1 W - G H sB / W lA u sB u / C lB b sB T / W sA sG lR lA / C lC - sA I",
    "B248 0:32x1+1:32x1 C lA t - G / C - t lA b / C lG H I b / W - - - lA",
    "B249 0:32x1+1:32x1 C sP lA sA lA / C G sA H sA / C u lB T T / C lA - lA u / W lR lS lA -",
    "B250 1:32x1+0:32x1 W sB sA - G / C lA - lA - / W b H sA - / W u sB u - / C sA - - lA",
    "B251 0:32x1+1:32x1 W sA t G lG / W H u - - / C - lC b - / W - - lP b / W - sA b T / C - lA lA - / W sA lB sG u / W u sB T T",
    "B252 0:32x1+1:32x1 W b G H sA / W lB lD lA sB / C t sA lA u / C sA lA u lB / C u - - - / W b - t -",
    "B253 0:32x1+1:32x1 W - lA lA G / C sG - lS lA / W - H lA lB / C - lB u -",
    "B254 1:32x1+0:32x1 W sA G - lA / W lA - lA H / W lS lA sA sP / W - lA - sG / C lB sA u lD / C lA - lA I / W sA lA - lA",
    "B255 0:32x1+1:32x1 W lP - b lB / W G lA b - / C sA lS H t / W sB u sB lA / W - - - u",
    "B256 1:32x1+0:32x1 W G t - - / W H lA - - / C - lB sS - / C u sG lB lG",
    "B257 1:32x1+0:32x1 W - - lA G / W - H u u / C sA t lS lD / C sA I sG sA / W - u lA lS",
    "B258 1:32x1+0:32x1 W lP G sA H / W - sA sB u / W sA - - sG / W sB sS - lA / W - lB - - / W lA b sG - / W - lA - u",
    "B259 1:32x1+0:32x1 W lA lB - - / C G H - lP / C lA sA - - / C u lD sA u / W lB u lA lA / W u - lB lA / W - lB sA I / C - lA lA lR",
    "B260 1:32x1+0:32x1 W G - lA - / W H u sA - / W - sA - lA / W b T - lB / W b sA lA lC",
    "B261 1:32x1+0:32x1 C sP lA G - / W lA lA lC H / W b u sS lA / C u u u lB / C - lB sA lA / C sA lB - -",
    "B262 0:32x1+1:32x1 W sA - lA G / W b - H lA / W lA lA sB - / W b sB lA lD / W lR u u -",
    "B263 0:32x1+1:32x1 C - sB G sB / W - - H lB / C - - u lA / W - lB sB u",
    "B264 1:32x1+0:32x1 C - G H lB / C sA - T b / C - - lR sP / W lA - - lB",
    "B265 0:32x1+1:32x1 W G - H sS / C lA - u t / C sA sB lB b / W - u - lP / W u b lG u / W - b - lB",
    "B266 0:32x1+1:32x1 W b lB G T / C H sB - lS / W - lA lB lA / W lA b sB T / C lB u - b / W lP t u lA / C lA T T lA",
    "B267 0:32x1+1:32x1 C lD u - G / C - H - lA / W lA sS lA - / W t lA lA lB / C lB lC - - / W lA lB T b / C lA - T lA",
    "B268 0:32x1+1:32x1 W - b - - / C G - - - / W H lA I - / C lA - - sA / C lA sB - -",
    "B269 0:32x1+1:32x1 C sA G H - / C lB lA sG sP / W - lA lA sB / W - - - b / W u lG - sG / W lA sB b - / W - lG sA lA / W - b T lB",
    "B270 0:32x1+1:32x1 C G lB H sA / C - sA sP u / C lB - - u",
    "B271 1:32x1+0:32x1 W T G lA - / W t - H - / W b - sB sA / W - sB u - / W - sA sA sA / C lB sB lA - / W sB lS sB u / W - b sB u",
    "B272 1:32x1+0:32x1 C lA u G u / W lA lB H u / C b u u lD / W lS - lA lC / W - sA lA u / W sB lB sP lS",
    "B273 1:32x1+0:32x1 C lA lA b G / W lA b sB H / C - u - - / W u sA - b / C sG b lA T",
    "B274 0:32x1+1:32x1 W lA lA lB - / C G sA - H / C lB - sP - / C b sA u lB",
    "B275 1:32x1+0:32x1 C sS b sP G / C sB b H - / C - - lA - / W T sB lD - / C lA lA lC T / C lS u - lC / C - lB lA -",
    "B276 0:32x1+1:32x1 C G - lA lS / W - lA H - / C b lA lA - / W u - lC sA / W lC lA - - / W lA u lB sA / W - lP lB sP",
    "B277 0:32x1+1:32x1 C - lA - - / W G sA lA - / W lC sA H - / C lB sA - lA / C T - lA I",
    "B278 1:32x1+0:32x1 C lA sB - b / W G lS sP - / W H - lG u / W - b lA sA / W b T lA lB / W - sB - lR / C u lA - -",
    "B279 0:32x1+1:32x1 C lA lA G lB / C H - - lC / C b lA sA u / C u lG lS - / W lA - - - / W sA b lB - / W u - lA lA",
    "B280 0:32x1+1:32x1 W - G lS - / W H b - lA / W I lA lD sB / W - lA b u / W lA - u sA / W t u lA lA",
    "B281 0:32x1+1:32x1 W lA - sB G / C lA lB lB u / C H - u u / C lG - - lA / C - - u b / C u b sA lA",
    "B282 1:32x1+0:32x1 C lS b G H / C - lA sA - / W u u - lA / W u - lB sP",
    "B283 1:32x1+0:32x1 C lA - T G / C H lA lA b / W - - lA u",
    "B284 1:32x1+0:32x1 W lA u lA - / C G lB H - / W u - I - / C sA lA sB u / W sA lB T lA / C t - - lR",
    "B285 1:32x1+0:32x1 C lA b G sB / W b sG I lA / W H u u T / C sP lA u - / W lB t - T / W lA u lA - / W lA sB - u",
    "B286 0:32x1+1:32x1 W lA lS sB G / C H sA lA sB / C I lA sA sA / W sB T - - / W - lG - sG / W - lP - - / W T lB u u",
    "B287 1:32x1+0:32x1 C G I b t / C u H - - / W - - sA - / W lR - lA lA / C sG - b lA / C lB sA - lA / W lB u - lA",
    "B288 0:32x1+1:32x1 W sB G - sA / C H sG lA sA / W lD - u - / C - T sB u / W - sA sB sB / W - lD - -",
    "B289 1:32x1+0:32x1 C lS G sB lA / W b H lG lA / C lB sA - - / C lP lS - sA / W lA sP - -",
    "B290 0:32x1+1:32x1 W - - lA t / W G lB H - / W b lA u sA",
    "B291 1:32x1+0:32x1 W - lA G lA / C - - lA H / C lA - lP u / W b - lG lB / W lG lA lS sB",
    "B292 1:32x1+0:32x1 C G sA H lS / W - - lA - / C T T - -",
    "B293 0:32x1+1:32x1 W G sP T H / W lR u u - / W - lA - sA / W - - t lD / C b - u u / C u sA lG - / W - sA u T",
    "B294 0:32x1+1:32x1 W G - H b / W lA T sA - / W - - - sA / W sS u lA lA",
    "B295 1:32x1+0:32x1 W lA G lA H / C lA sA lB - / W - sA lD sA / C T sA - lA / C sB - - lG / W - t b sP / W lA lA - -",
    "B296 1:32x1+0:32x1 C lA - lA lR / C G lR H - / W u lA lA b / W u - - lA",
    "B297 1:32x1+0:32x1 W lP G - u / W - H - u / C - - lA - / C u lB lD sA / W sS - lA sB",
    "B298 0:32x1+1:32x1 W lR lS G lC / C lA u b lG / W H - lA u / W lA lD lB - / C I - sA -",
    "B299 1:32x1+0:32x1 W lA b - G / C - lA lA lB / C H b u b / W - - lA lA / C lP lA u b / C sB T b I / C sA lA - T",
    "B300 1:32x1+0:32x1 C T G b lS / C sB - - H / W lR I - - / W lB - lA sA / W - sA lB sB / C - - u - / W lA t - - / W lB u - u",
    "B301 0:32x1+1:32x1 W G H lA sA / W T T - lA / C - u sG u / C sA lG b lC / W lA b lA -",
    "B302 0:32x1+1:32x1 W lB G lA - / W H - lS - / W lA u - - / C lA - lS lA / W u lR u lA / C b lA lA - / C sS b - lA",
    "B303 1:32x1+0:32x1 W lA - lB lG / W G lA lC u / W lA H lA sA / C - - - lA / W I - - lA / W lA - sA lA / W - - lA lA / W t - sA sA",
    "B304 0:32x1+1:32x1 W G lA - lA / W u H lB sA / C - b lA lD / C u sA sB sB / C lA - - sA",
    "B305 1:32x1+0:32x1 C sB - G H / W lA u - lA / W - - - lC / W T t lA sA",
    "B306 1:32x1+0:32x1 C sB b lA G / C u sB sA lA / C u H u lA / W lS b u lA / W t lD lA lA / C u sB u lB / C u u t lA / C - u - lB",
    "B307 0:32x1+1:32x1 W lA sB sB - / W G b lB H / W - u - - / C - lB u I / W I - - T / W - - - lA",
    "B308 1:32x1+0:32x1 W G - lA lA / W H u t b / W u - sG sB / C lA - lB sA / W sA b lA sA / W - u u sG",
    "B309 1:32x1+0:32x1 W sS G lB H / C - sS sP - / C - - - lA",
    "B310 0:32x1+1:32x1 W b lB sA G / C sA u sA - / C H sA T - / W u lB b T / C lB lR - u / C lB lA I lA / C lA - b sB / C lA - I -",
    "B311 0:32x1+1:32x1 W - lG - G / W T - - lB / C lA H T u / W - sB lA sA / C b - lP T / C lA lB - -",
    "B312 0:32x1+1:32x1 W - sA G lA / W - sA u t / C H T lB -",
    "B313 0:32x1+1:32x1 W - - lA G / W u - - - / W T H - t / C sB lS lA -",
    "B314 0:32x1+1:32x1 W lA - G T / W sA H lA - / C sB b lD T / C lA - - lA / C - b sA I",
    "B315 1:32x1+0:32x1 W - sB G lA / W - - H b / C lA - sG - / W - lG lA lB / W sB b lA -",
    "B316 0:32x1+1:32x1 W sB b lA G / W sA lR - H / W - lS - sB",
    "B317 1:32x1+0:32x1 C G lA lA - / W b H lB - / W sA b u lA / C sP t lB u / W sB sG sS b / W - b lP lS",
    "B318 1:32x1+0:32x1 W lA sB G - / C lA lB - - / C H sA lA u / C - lA - sA / W sG - lA sS / W - lS lB b / C u - lB sG",
    "B319 0:32x1+1:32x1 C lA u - G / W sA lA lB lA / W H lB - sA / C lA lA sP - / C sG - lA lA",
    "B320 1:32x1+0:32x1 W lS lS G H / W - - sA - / W - lA lB lG / C b I - b / W sB - sA -",
    "B321 0:32x1+1:32x1 W sB G - lA / W - I H sA / W - sA lA sA / W - T sB sB / C - - u lA / W sG b T lR / W sB - lA sS",
    "B322 1:32x1+0:32x1 W G H - - / W lP u sA lB / C lA lG lA -",
    "B323 0:32x1+1:32x1 C sB G lA u / C sB H lB lC / C - lA lA I / W - lA T sB / W lA b u lA / W lA - - - / C sA b lA u / W lB lB sG -",
    "B324 0:32x1+1:32x1 C - lA sA u / C G H lA - / W lA b lC sA / C - u sA lG / W - sS T sA / W - sB u lA / W lC b lA sA",
    "B325 0:32x1+1:32x1 C lA G H lA / W - u b lA / W sA u lA - / C - lD lD - / W lA sG u lA / W lB sB lA - / W lB sA - lG / W u - sA lA",
    "B326 1:32x1+0:32x1 W lR - lR - / W G lG b - / W T H sP t / C sA - lA - / W b - sA T / C - - u lA / W lA b u lA / W b - lB lB",
    "B327 0:32x1+1:32x1 W lA sA sA G / C u lA lS H / W sA t u lB / W lB - - lA / W lA lB u u",
    "B328 1:32x1+0:32x1 C - sP lA G / W u H sA b / W lS sA - lB / W - - - T",
    "B329 1:32x1+0:32x1 C lA - G H / W - lA - u / C sA - lA u / W b - sA lG / W lA b sB lA / W - T u - / W lA - lA - / W u - - T",
    "B330 1:32x1+0:32x1 W G T b u / W H lA lA I / C lA sA lB - / W b sG - -",
    "B331 0:32x1+1:32x1 W sB lB G - / C lA u u H / C u lA - u / C T T - lA",
    "B332 0:32x1+1:32x1 W lA T u - / W G sA - H / W T lA u sA / W lB - - lA / W - lA - - / C u b u -",
    "B333 1:32x1+0:32x1 W - b G lA / C H - lB T / W lA - b - / C sA lG - b / C lA - lA sG / W lB u lC - / W T b lA sB",
    "B334 0:32x1+1:32x1 W lA - G sA / C - H lA - / W - lA u - / C - lB sB sA / C lA lA lA u / C b - b - / W lD - - -",
    "B335 1:32x1+0:32x1 C lA b T G / C u lR lA sA / W b H sA lC / W lA lR lA sB",
    "B336 0:32x1+1:32x1 C lA lP sA G / W sS lA lC sG / W sA H lA - / W lD lA T sP / C b - sA lA / W sG T u -",
    "B337 0:32x1+1:32x1 W lB G lG - / C lS sB u H / C - - u - / W - sB - -",
    "B338 1:32x1+0:32x1 C - lA lA G / C u b u H / W lA - lA - / W - u sA t / W lA lA - lA / C lA lB lD -",
    "B339 0:32x1+1:32x1 C - lB G - / C H sG - lD / C - sA lA lA / C lR sA T sA / C - lA sA lA / W lA u lA lA / W u sA T - / W - - u u",
    "B340 1:32x1+0:32x1 W lA G lS I / W sA - lB H / C u lA b sA / W sP - lB u",
    "B341 1:32x1+0:32x1 C - lB lB G / W - H - - / W - lR - lA / W - lR lB sP / C lA - lB lA / C lA u u lA / W lB sS u lA",
    "B342 0:32x1+1:32x1 C G sG lA lB / W b H b - / C - - sA sB / C lB lB - sA / C - lA lA sG / W lA - - u",
    "B343 0:32x1+1:32x1 W lB G - H / W lS lA - T / C - lA u - / W - sA - - / W - - - - / W sA u u -",
    "B344 0:32x1+1:32x1 W lA lA lA G / C lA H lA lB / C - lS T b / C u - - u / W lG - u -",
    "B345 0:32x1+1:32x1 W - - G b / W H lA sA - / C sA sB - - / W sB lA u - / C u lA lD - / W - lA u u / C - lC I -",
    "B346 1:32x1+0:32x1 W lA G T sB / C - H lS u / C lA - lA sA / W lB b T lA",
    "B347 0:32x1+1:32x1 C b lD - G / C H - b sB / C lB lA sA u",
    "B348 0:32x1+1:32x1 C G lA H lA / W T - lA sA / W lP lA sA -",
    "B349 0:32x1+1:32x1 W - - lA G / W b sA H lA / W sA - lA sA / W - b - - / W sA - - lB / C b - lA lA / W I lA - sA",
    "B350 1:32x1+0:32x1 W - lA u sB / W G u H lC / C lD - T sB / C b lB sA - / W - sB - -",
    "B351 1:32x1+0:32x1 W - - b sA / W G - lR H / W lA T lA sB / W sG u - lR / C - sA - - / W - sA - sA / W lA - - lG / C sA b lC lA",
    "B352 1:32x1+0:32x1 W - lA lA - / W G u lA lA / W - lA H - / C lA lP - lA / C lA lA - lA / W u sA lB sA",
    "B353 1:32x1+0:32x1 W sA G sB t / W - sB H - / C b sA - - / W lD - - lB / W lB b sG - / C - - t - / W - sA - lA / W lA lA lC u",
    "B354 1:32x1+0:32x1 W lA u G - / C sA sA - lA / W H lS - u / C u u - - / C sA sA lA - / W - b - lG / C - u lA lA",
    "B355 0:32x1+1:32x1 W G lA - - / C H lA - sS / C sS u lB - / W sA - lP lB",
    "B356 0:32x1+1:32x1 C lA - - - / W G u sA - / W - sB H lB / W lA b sA sA / C - lA lA lA / W lA b lG sA / C lA t lA b / C sA lB lA lA",
    "B357 1:32x1+0:32x1 W lB - lR G / C sB - lB H / W sA - - lG / C T u u sA / C - lA lB lA / W sA lA - -",
    "B358 0:32x1+1:32x1 W lA lA u t / C G - T sA / W - sA H lA",
    "B359 1:32x1+0:32x1 C lA G - u / C H lA T I / W lB lA u lB / W sG sA lS - / C b lA - - / C u I - sB / W sA sA sA T / C sA lA sA t",
    "B360 0:32x1+1:32x1 C - lG lC G / W H lA lA u / W sA lA lA -",
    "B361 1:32x1+0:32x1 W lB lA sA - / W G lB t lA / W - T H - / C sA sG lS - / C lA - lB lD / W sA - u lG / W u lA sP u / W lA lA lA -",
    "B362 1:32x1+0:32x1 C lA G sB t / C H t lA - / C - lA - lA / C sA - - -",
    "B363 1:32x1+0:32x1 C lS - - lS / W G H T - / W lG lA b t / W - - lS u / W - - - lA / W u - T -",
    "B364 1:32x1+0:32x1 C G H lA lD / W - T sA lB / C - b - lB / C - - - lA / W sB t - b / W sA lA T - / C lA b sA lA / C lA t lB lR",
    "B365 1:32x1+0:32x1 C G sA - lA / W - - H u / C lB - - - / C lA b u u / C lB sA u lA / C sA - T sA / W - sA sA u / W - sA sA -",
    "B366 0:32x1+1:32x1 W lA sA G H / C lA - sP sA / C lS b - lA / C - lA - lA / W lA u lA sA / W b - b lB / W I - - u / C u sA - sA",
    "B367 0:32x1+1:32x1 W G lA sA H / C sA - b sP / W T sA b sA / W lB lG lS lA / W - u lA lG / W u sA sS -",
    "B368 0:32x1+1:32x1 W - - lA G / C - lA - - / C - H u lB / C sB - lA lA / W sA u - u / C u b sA -",
    "B369 1:32x1+0:32x1 W sA I G - / W T u sA - / C H - - lB / W lA - b u / C - lR lA lR",
    "B370 1:32x1+0:32x1 C - lG lB G / W - lA u - / W - H lA - / W T - - T / C - lB sA - / W - lA lA u / C sS lA u T / C lA - u lS",
    "B371 1:32x1+0:32x1 W G H sA - / C sA T lA sG / W u lB u u / C b sB - lA / C lA b - -",
    "B372 0:32x1+1:32x1 C - - lA G / W lA b - - / W lG H lB -",
    "B373 0:32x1+1:32x1 W lA sB lG - / C G - H b / W - - b lA / W lB sG lA lA / C lA b T u / W sB lB lA lA",
    "B374 1:32x1+0:32x1 W G H - - / W - - - - / W - - sA T / C - lA - -",
    "B375 0:32x1+1:32x1 W sA G - - / W - H lB sA / W lA b - u / C lD lA - sA / W I lB lB lA / W sA - sA lB / C - b lA lA / W lA lA lA lB",
    "B376 0:32x1+1:32x1 W lA b G H / W lA sB - sA / W - lB lG sG / W lA - b - / W sA - lR sS / W lB lG lA lG",
    "B377 0:32x1+1:32x1 C lA G I lA / W u - lA H / W sG sA u b / W u - lA u / C lA u u -",
    "B378 1:32x1+0:32x1 C sB lA G sA / W sA H u sB / C b lA - lB / W - - u -",
    "B379 1:32x1+0:32x1 W G lB sB - / W b H sG - / W - sA u lA / C u - lB -",
    "B380 1:32x1+0:32x1 W sA G - H / W lB b - lS / C lA - - b / W lA - - lG / C - lS lB b / W sA sA u - / C - - lA sB",
    "B381 1:32x1+0:32x1 W lA - sA G / W I H - - / C - t - sA / W u - lA - / W u - - lA",
    "B382 0:32x1+1:32x1 W lB - G - / W lA - lA H / C - - b lC / W u lA - sB",
    "B383 1:32x1+0:32x1 C - - - - / C G H sB - / C T u sA - / C lA lP lA - / C u lB u -",
    "B384 1:32x1+0:32x1 W - b lA T / C G H u lG / W lC - - - / W - lA - T / W - lB u lA",
    "B385 0:32x1+1:32x1 C lA G - - / W - lA H lP / W b lA lA u / W lA - - u / W lA - lS lD / W lA sA I T",
    "B386 1:32x1+0:32x1 W - lA sA G / W - sA sP H / W sS - u u",
    "B387 1:32x1+0:32x1 W lA G H lA / W lA u lA sA / W u T lB u / W - - lB - / C - - - lA / W sA lB sA sA / C - lD u lA",
    "B388 1:32x1+0:32x1 W lR G lR - / W - H - b / W - lA lB lB / W T - sA - / W sB - sA sA / C - sG - sB / W sP lB lA u",
    "B389 0:32x1+1:32x1 C lA G - sA / W sS sP - H / C - lB sA lG / W u lA - -",
    "B390 1:32x1+0:32x1 W b lA lB G / W - H lA b / W u b t lC / W sA - T T / W lA lA sA lA",
    "B391 1:32x1+0:32x1 W sA I - G / W - sP H u / C - b - u / W lB lA u u / C b T lA sB",
    "B392 0:32x1+1:32x1 W G - lA b / W H - u lD / C u - lA lR",
    "B393 0:32x1+1:32x1 C lA G lA H / W lB - - sP / C lA lA lB lA / W lC lB - - / W T lA lA lA / W - lS sG u",
    "B394 1:32x1+0:32x1 C - sB lC lA / W G sA u H / C lA - lA b / W lA u sB lA / W lB sA - - / W lA - lC lA / C lA u b lA / W - T lS lS",
    "B395 0:32x1+1:32x1 C b - G lA / W b sB lA H / W sA sA lA - / W u sA u - / C b - - t / W - lA u lB",
    "B396 1:32x1+0:32x1 C lB - b t / W G b - b / W - - H u / W sB - u T / W sA u lG lD / W lB sA t u",
    "B397 0:32x1+1:32x1 W G lS b - / C H - u - / C - lA u lD / C lB sB lA - / W lA lA sA -",
    "B398 1:32x1+0:32x1 W G T H - / C sB sB lA u / W - lG u lB / W lG lA u sA / W - b I -",
    "B399 0:32x1+1:32x1 W - sA T u / C G sA sB H / W sA sA sP lP / W - - - u / W sB sS - u",
    "B400 1:32x1+0:32x1 W b lA sB t / W G - lA - / W I b H - / W - - - sB / C - - - lA / W lB lS lA u / C - - - - / W sA sA - sA",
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
    printf("\nbus/bus-freshmdec\n");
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
    printf("\nbus/bus-freshmdec: Done.\n");
    for (;;) VSync(0);
}
