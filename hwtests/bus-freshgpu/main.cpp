/*
 * bus/bus-freshgpu - 400 fresh random blocks beside GPU blocks, bursts, an OTC, or GPU blocks and an MDEC channel (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. Judge day's blocks are seen; a rule found on them counts once it holds on blocks nobody has looked at (experiments/clockmap/dmaerr).
 * WHAT. bus/bus-freshgpu' harness, words and output; the blocks by its own draw with another seed (mkfresh.js). HELD OUT: read the totals, not the blocks.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-freshgpu --quiet=6000`.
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
    "B001 6:32 W sG lA T G / W b - lG u / C lC sA - lA",
    "B002 2c:2,3,32 C lA sA G - / W u b lB - / C T lA - b / C - - u t / W u - lA lB / W sA sB u -",
    "B003 2:16x4+0:32x1 W lP u G sA / C - lB b H / C lA u lA T / W b sB - lA",
    "B004 2c:3,5,32 C - lA G sA / W sA u - - / C - lB sA lB / W - - sB u",
    "B005 2:16x6 W lA lB lB sS / W G lB sA - / C u lB u T / W - lR lA u / W lB u lA sA / W u - lA lS / W sA lB - t / C T sS - sD",
    "B006 2:16x3+1:32x1 C G - H - / W lR sB - sA / W lA sA lC lS",
    "B007 2:16x2 W - - G lA / W lA lA lA T / W u lS - b / W - lB lA lA / C lA sA lA lA / C lC b sB sA / W T b sP u",
    "B008 2:16x3+0:32x1 W lA lA G T / C sB lA - lS / W H lA sA u / W - lB lB u / W - u lA -",
    "B009 6:63 C lA sD G u / W lA - - - / W u lA - - / C - lB lA sG / W - lS sB sB / C - - T - / W sA - - lS / W sB lA - I",
    "B010 2:16x1 C - lB - G / W - lA sA T / C sA lA sB -",
    "B011 2c:2,3,32 W lS T lA G / W - - - - / W u - lR lS / W - t - lA",
    "B012 2:16x2+0:32x1 W G T sA H / C - - T lD / C lP - lG lS / W sB sB - - / C u u - -",
    "B013 2:16x5 W lA sA sP - / C G lA sB lA / C u lR lB - / W lA sA lA lB",
    "B014 2:16x4+1:32x1 W sA sA lA G / W lA H - u / C b - t - / C sA - u I / W lA t sS lA",
    "B015 2:4x5 W - sS - G / W b - lA lA / C - t lB - / W t - lR -",
    "B016 2:16x3 C - - lA G / W - b lA u / W lA lA lA sS / W - - - - / W - b t sD / W b sA sA u",
    "B017 2:16x6 C I u lB lA / C G t u sB / W lD u lB lB / W lB u - - / C lP lA sB - / W lS T lA sA / W lA - sB lR / W - - lP -",
    "B018 2:16x3 W b lA sA b / W G u lA - / W lG lA lB u / C u - lA - / W sP lG - sB / W - b sA - / C lG - b - / W sA sB sA T",
    "B019 2:16x6 W lA sB lA u / W G lS - sA / C lA - lA - / C - sA - - / C lS lA lC sA / W lA - - lB",
    "B020 2:16x5 C sB G - - / C lS - u lB / W - - sS lA / W sA - lB lB / W T - lA lA / C - - sA lS / W - I sA lA / C lA - - u",
    "B021 2:16x6 W G lA u - / C sA b sS lG / W lA - lG lB / W - sA sB -",
    "B022 2:16x5 W G - lA u / W sA lB sB lR / W - lB b lB / W - lB lA sA / C T - lS lB / C lC - - lB / C lP - lB -",
    "B023 6:32 W lA sA G - / W - sA sA - / W lA lA sA sG / C u sA lA sA / W lA b lA - / W sA sS lB b / W sA - - lA / C - T u lA",
    "B024 2:16x2 C sB sA lA G / W lB lB lB sA / C lC u lB lA / W lA - - u",
    "B025 2:16x3 W G T lB sA / W b sA sB sB / W lB sA b lA / W - - T u / W sA lA u lA / C - - lA - / W u I sB -",
    "B026 2:16x4+0:32x1 W - - G - / C - H - t / C lB - - lA / W lB lB lD - / C - - sB -",
    "B027 2:16x2+1:32x1 C G H - - / C sA b lS - / W t b lP u / W b - lA lA / W T sB sA lA / W - lR lB - / C lA lA - lB / C b - - sB",
    "B028 2:16x5 C - G - b / C lB - lA - / W - - sA T / W lS lP - lD",
    "B029 6:8 W lS G - - / W lA u u - / W - lA - lA / C - - - lG / W sA sA - -",
    "B030 2:16x2+0:32x1 W - lA lB G / C - H - lR / W u - T - / C - lA - sA / W lG - lA t",
    "B031 2:8x6 W lA u G lB / W lD u t - / W b lR lB -",
    "B032 2:4x4 W G sA lA - / W u - lA lA / C lB b lA u / W - - lA -",
    "B033 2:8x4 C G lA lR T / W lA u sA - / W lA I u T",
    "B034 2:16x3 W G - T sA / C b - sA T / C T T lA u / W lS - - b / W - sA lG sA",
    "B035 2:4x4 C sA G lA lA / W sB - - lA / W sA b u - / C b - lB -",
    "B036 2:16x2+1:32x1 C lP - G lB / W H T sA sA / C - - - lB / W b - sA b / C sB b u lA / C - lB - -",
    "B037 2:16x4 W T G lA sS / W lA lA - lB / C lA - lB u",
    "B038 2:8x3 C G - lB lA / C lA - - lA / C lA lB sB lR / W - lA lS - / W T T - -",
    "B039 2:16x3+0:32x1 W lB G sA H / C - sA - sB / W T lB u - / C - b T lB",
    "B040 2:16x4 C lB G sA - / W - - lB lA / C lA sA lA lS / C lA T lA I",
    "B041 2b:100 W - lR sB G / W u - - sD / W sA - sA sB / C - sA sA - / C T lB lA - / C - lA lB lB / C lB b lA lA / C lB - sA -",
    "B042 2:16x1 W - - G t / C - - - sA / W sA - lB lA / C sB b lR sB",
    "B043 6:8 W b lA lA G / C lA lS sA - / W u lA b sA / W - b sA lA / W I sA lA - / W - b u sA / W lB b - sA",
    "B044 2:8x4 C G - lA sA / W - lB lS T / C b - u sD / C u - u lB / C lB sA sA t / C lD lA lA sA / W lA sA t -",
    "B045 2:16x3 C sA G - b / W lA lA lB sD / C sB T lB lA / W sD lA - lB / C b sB sA u / W lS - u -",
    "B046 6:32 C I T G u / C - u - lA / W sA T T sA / W - sA - - / C - sA - lA / W lA sA u b / W sA - lA lA",
    "B047 2:16x4+0:32x1 W - G t lB / W lB lB H T / C u - lD - / C - lA - T / W - - - lA / W lS lC - - / W lA lA - lB / W sA sA lB lB",
    "B048 2:16x6 W G - - - / C lA T - sA / W lB lA T u / C lA sP - lA / W sB lD - lA",
    "B049 2:16x6 W t lB sB lB / W G lC lP lA / W sA u sA T / C b - - u / W lA b lR sA / W lA - sB lD",
    "B050 2b:200 W G lA - lB / W u - lB b / W - lA u lA / W b - sA - / C b sA - T / W - b - lC / W sS u T - / C b - - sA",
    "B051 6:200 W lA - - lB / W G t - - / C u lA lB lA",
    "B052 6:32 C - lA T - / W G - lB lB / W - - - lB / W sB lP - lA",
    "B053 2:16x6 C lA sA G sA / C lA - u - / C lA u T lG / W - lA sB lA / C lA - - lA / W lA - - lA / W - lA sA - / W lB - lB -",
    "B054 2c:1,5,64 C G lA T lB / W lB lA - u / W lA lC sA lB / C t lA T - / C b sA lB b / C T - T sA / C - u sB lB / C sB - lA -",
    "B055 2:4x2 C b sB G sB / W lB sB lA - / W lS - - lR",
    "B056 2c:3,4,64 W lA lA - lD / C G lA - lB / W u sA - -",
    "B057 2:16x4+1:32x1 W b - lG G / C lA - lA lC / C H lA u lD / W sB T - u",
    "B058 2c:4,4,32 W G sB lA u / C lA I sA - / C lA lA lA - / W lA T b sB / W u sP T - / W lA sB sA lA / W T lB lA - / W b - u -",
    "B059 2c:3,6,16 W b lA G - / C - sB lB u / W lB lA T lA / W sA lB lA t / W - u lA sA",
    "B060 2:16x2 W b - - G / W lA lA lA lA / W b - - lA / W lD - sA u",
    "B061 2c:0,4,16 C T - G sA / W lC - lA - / W sA lB lA sB / C - sB t t / W sA sB sB - / W sA lD - sB",
    "B062 2c:4,0,64 W lA - lA G / W sA lB - t / C lA lA u lA / W lA - - - / W - - - -",
    "B063 6:100 W lA lA u G / W - T sA lA / C lG - - - / C - lA - lA",
    "B064 2c:1,1,16 W lA sS G - / W T lG lA lA / W lA lB lG sA",
    "B065 2:8x5 W lA G - - / W - - lA u / W lA sA lG - / C b lA T - / W lA lC sA sB",
    "B066 2:16x2+0:32x1 W lB - G u / C lA sA H lA / W u u lG lA / C - lA lA - / C lA lA u sA / W - lA - lA",
    "B067 2b:200 W sS G lA lB / C lG - lG u / C - - u lA / W - lP sB lS",
    "B068 2b:100 W sP G lA sA / W sA lA lP - / C u t sA u / C sA lA lP lA / C lA u sD u / C lA sA - b / W - b sA u / W - - - sB",
    "B069 2:16x3+1:32x1 W sB t G sA / C sA lA H sA / C sA - - - / C lB b - lB / W - b lP lA / C b lS lA lC / W lP u lG sA",
    "B070 2:4x5 W G sA - - / W lA lA - lA / C lA T lP lA",
    "B071 6:8 W lA lB G lG / C - lG - - / W - sA b T / W - sA b - / C lB - b - / W u - - u",
    "B072 2:16x3+0:32x1 C lR - G sA / C H lA lA lB / C u sP - - / W - t - - / W - - lS lS / C sA - lS sS / W - - lB -",
    "B073 2:16x2+1:32x1 W sP G T - / W b H lA lP / W lA lA lG I / C - t sA - / W u T t - / W - lA - -",
    "B074 6:200 C lA - G sA / W - - T - / W sA sA lA -",
    "B075 2:16x4+0:32x1 W - - lA - / C G t H sA / W - lS sB -",
    "B076 2b:16 C G - - T / C lB lA lB - / W u b - - / C lA lA lA sB / W lA - b lA / W lB T - sA / C sA sA u b / C T - lA u",
    "B077 2:16x3+1:32x1 W lS b G sB / W u H - u / W b - - - / C lB - sA lS / W lD lP b lB / W - - lA -",
    "B078 2:16x3+0:32x1 W sA lB lA b / W G lA - lA / W H lB - - / W lA sA lC lA / W lA - - - / W - lA lS lA / C lB sA sA lA / W sA lG - lB",
    "B079 2c:3,4,16 W - G - lR / W lB b - lR / W sA - - lA / W - sS sA sA / W sB - - lA / W lB - lB lA / W - u - lA",
    "B080 2:16x3 W lA lA u G / W - u - lA / C lB lA t t / W lA - u b / W lB u u sA",
    "B081 2:16x3+1:32x1 W t lA lA G / C lA lB u H / C T - lB lG / W lA - lB lA / C lS sA - sB",
    "B082 2:16x4+1:32x1 C lA G t H / W lA sA u lD / C - - lA -",
    "B083 2b:100 C G b t lB / C - lA - - / C - - - sA",
    "B084 2:16x4+1:32x1 W G T lA b / W lD lA H b / W - lA u - / W lA - u T",
    "B085 2:16x4+1:32x1 W lA lA G b / W lG - - sA / C H lB T -",
    "B086 2:16x3+1:32x1 C - lA G H / C lA - sA lA / C lA sA - -",
    "B087 2:16x3 W - I b G / C - lA lB sA / W lA lA - -",
    "B088 2:16x3+0:32x1 C sP sB - G / W lA lA lR lB / W H - sA lG / W T - - - / W - lA lG - / W lB lD u -",
    "B089 2:8x3 C sA lA - G / W - lA T lD / W - sB lA - / C lR lA lA lG",
    "B090 2c:4,0,32 C G - sB b / W - lA sB - / W T T - -",
    "B091 2:16x6 W - b sA I / W G lA lS lA / W sD lB - lA / W lA sA sD - / W - sA lP u / C lS - - sA / W lG sA lA - / C sS t sB lA",
    "B092 6:8 W lA lA u - / C G sA - - / W lB lA lA lA / C - lC u -",
    "B093 2b:16 C I u b lC / C G T lB - / W lA sP - lB / W T - - sS / C sA - - sP",
    "B094 2:8x4 C lA u lB lR / W G lB - - / W b sA - lB / W - lA u lB / W sA sP sP t / W lA - b sA / C - lA - -",
    "B095 2:16x3+1:32x1 W - - - - / C G lA H I / W lA lA u -",
    "B096 2b:16 C lA lB - G / W - lA T lB / C lA lA - - / C - lC sD t",
    "B097 2:16x3+1:32x1 C b - G b / C sA lP - sB / C H - - u / W u - lA sB",
    "B098 2:8x6 W - lB - G / W b - sB lS / W sA - - - / C - T - sA / C u lG - lA / C lA sA lP - / C sA lA lB sB",
    "B099 2:16x6 W b G lA sB / C sB - sA u / W sB u - - / C - lA u I / C - u T lA",
    "B100 2:16x2+0:32x1 W lA - T - / C G lG lA T / W u H - sB / W b lG lA lB",
    "B101 2:16x2+1:32x1 W G lA t T / C H u lA lA / W b lA sB lA / C - - - lA / C lS - lA - / W lA lA u u",
    "B102 2:16x4+0:32x1 W lB lB lB G / W - lA H sA / C - lB u u / C lS lB - lG / W lC sA sA -",
    "B103 6:8 C - G - sA / C - lA lA lA / C sA T - -",
    "B104 2:16x4 W sA lA G lA / C - u - b / W lA u lA - / W lS - u - / C sB lA sS t / C lA sP u - / C lA lA u sB",
    "B105 2:16x4 C G - - lA / W - sS - u / W b - - lB / C sA - lA sB / W - lA - -",
    "B106 2:16x2+1:32x1 W G I sB lC / W - - H lR / W lB lA sB sS",
    "B107 2:8x6 W T - - - / C G b lA lR / W lB u t lA",
    "B108 2:16x1 C lD T G lA / W lA lA - u / C - b u - / W lB sB - - / C I - lA - / C u - sB - / C - sA lA -",
    "B109 2b:100 W - lG G sB / W sS - - b / C - - sA lR",
    "B110 2:8x5 W t lP lD T / W G sA sP - / W - lB u - / W - - u lD / W b lA lB lA / C - sB u -",
    "B111 2:16x5 W lC lB t - / W G lB lA b / W T lB b - / W u u T - / W u b lA -",
    "B112 2:16x5 C lA lA G - / W lA sA sA lD / C u b - T",
    "B113 6:16 W - lA I G / C u - sA T / C b - - T / C - - - lD",
    "B114 2b:40 W - G sA lA / W lB T - lB / W - sA sA - / W sA lA - lA / W lP lA lA lB",
    "B115 2c:3,2,64 C sA b sB lA / W G lB sS u / W - lD - lA / C sD - T sA",
    "B116 2:16x2+0:32x1 W - G lA lA / W - - lC H / W lB - - lA / W sA - I lA / W lB lB - -",
    "B117 2:16x4+1:32x1 W lA sB lC G / W u H - lA / W - T - sB / C sB lG lA lA",
    "B118 2:4x2 C G lA - - / C - - lA sA / W - lB lA - / W - - - t / C - lA lB lA / W - sS lA lC / W sA lB lP sA",
    "B119 2:16x6 W lA lA - G / W sD u b u / W - lB sD u",
    "B120 2:4x5 W lA G b - / W u - - sA / C T sA lA lC / W T lA - sA / C lA b lG -",
    "B121 2b:16 W - - G sA / C lP lA lA lA / W lA - sA sP / W u u - - / W sP sP - u",
    "B122 2:16x2+0:32x1 C lG - G - / W H lB u u / C - T - - / W sA sA lP b / W u - - sA / C lG u b lA / C - u - -",
    "B123 6:200 C - - G lA / W b - b lA / W lA - b lA / W b - b - / C - sD sB lC",
    "B124 2b:100 C lA G - lB / W lA T lP sA / W u - - b / W sA - - b / W lS b - lA",
    "B125 2c:3,1,32 W sA b T lA / C G t sB lA / W - sB b - / W - sA lA - / C - - sA -",
    "B126 2c:2,2,16 C G sA - lA / W lB u lA - / W sA - b - / C u lB lP b / W - u - - / W - T - -",
    "B127 2:16x2 C T I lP G / W lA b - - / W lG lA T sB / C u - - lB / C u b lA - / W u lA lA lR / W sD sB b u / W lB - lA lB",
    "B128 2:8x2 W - - G - / C sS sD T - / W u - lD sA / W - b - lB / C - b - lG / C b t - T",
    "B129 2:16x1 W sB sA - G / W lR lB lA u / C lA t lA - / C lA u - u / W u u lA lS / C lA lC lA sA / C u - u lP",
    "B130 2:16x4+0:32x1 W lG lS - u / C G u u H / W sA sP sB - / W lG lB - T / C sA sP u lA / W lA lA - lA / W u lP lA lA / C lA lA T -",
    "B131 2:16x1 W sB - b G / C lA lB lA lA / C lB - - u / W - - lB - / C b sB - T / W lB b - lB",
    "B132 6:63 C - G lD - / W lG - sA lS / C lA lA sA lB / W lA sA sP u / W u sB lA lA / C sB sB b sA / W sA sP - -",
    "B133 2:16x2+1:32x1 W lA G lP lA / W - T T H / W sB lB sA lC / C sA sB b sA / W sA t sA - / W u - lB t / W - lS - -",
    "B134 2:16x4+1:32x1 C lA - sB sA / C G - b H / C t t u lA / W sA - - sA",
    "B135 2:4x4 W G sA lA sA / W - sA lA - / W sA u - - / C lA b lB - / C b - lA -",
    "B136 2:16x3+0:32x1 W G lA sA - / C H lP lB - / W - T sA b / W t t - - / C I lB lB - / C - t - lA / W - - sA lA",
    "B137 6:63 W - G lC u / C - sB lB lA / C lD u lA lA / W b - - - / C u - - - / W sB sA lA lA / W lA lB T lA / W - - - -",
    "B138 2:16x4+0:32x1 C G sA H sS / C lC - u T / W - t u lA / C lB T u lA / W lC lB I u / C b - lB sA / C lA b u - / W lA - T lB",
    "B139 6:100 C - T - G / C u - I - / W u lB - - / C u sA - - / C - sA sB u / C sA lA t - / C lA lB u T",
    "B140 2:16x3 W b sD G - / W lA b u I / C - sA lB lG / W u sA lA - / W sA lB - u",
    "B141 2:4x4 C G sD lA sD / W u - u lA / W sA lS - - / C u - - - / W - u sA sD / W lA lA lA lR",
    "B142 2:16x2+1:32x1 W sB lA u G / C - u u - / W H u - sA / C lB lA b lA / W - - lB T / W - u sA lA / W lC - lB b / W lA - lC lA",
    "B143 2b:40 W - G - lA / W t sA lA - / C lA lA - lA",
    "B144 6:8 W - b - lS / W G - sA - / C lA b lA lA / W T b u - / C lA u - lA / C - sA lA lA / C u u sA -",
    "B145 6:32 C - - G - / W sA lA - b / W sA sA b sA / W sP u u lA / W - lA - - / W u - lA -",
    "B146 2:16x4 W lA sB u G / W sA u sA sP / C - I sA lA / C T lA u - / W sA sD u sA / W lB b - I / C sA u lA lP / C T lG - -",
    "B147 2:16x3 C G lB lA lA / C T lA sB lP / W sA - lA u",
    "B148 6:32 W - sA - lS / W G b - sA / C lB b - sA / C - lB t lA / C u lA - u / W lA b lS T",
    "B149 2:16x4+1:32x1 W lA lA sA - / C G - b lA / W T H lA sA",
    "B150 2:16x4+0:32x1 W lA G - H / C lB lA lB lA / C lA lC lA sA / W b - - t / C lG lA lA lS / C lA t sB lA / W sB - sA - / C sS lA lA -",
    "B151 2:16x3+1:32x1 W - t lA G / W - - H - / W sB T sA - / C lR T - lA",
    "B152 2:4x2 W G lA u - / C u - lC - / W - lG lA sA / W lP b lS - / W - sA - u",
    "B153 2:16x3 C lG lA b G / C b lA lB t / W b - sA - / W sS sA lA b / W lA - - lB / W b lB lA sA / W sB u lA lA",
    "B154 2:16x4 C G sB lA lA / W - lB - t / C - lA sB -",
    "B155 2:16x2+1:32x1 W - lA lA lA / W G u H lB / C lB lA t lP / W - - u u / C lA T - T / C u u T lA / W - lA lA lA",
    "B156 2:16x4+1:32x1 W G H sB b / W lA u lB - / C lS u sA T / W - b sA sB / C - sA u T / C lA sA lA - / W lR lA t -",
    "B157 2:16x4+1:32x1 W sA G H sA / C lA lA u u / W u sA T lD / C b u - - / W sB - - sB / C lA sB - b / C lB - lA t",
    "B158 2:16x4 W lA G lA - / W lS sA lA lA / W sB b - t / W - sD T -",
    "B159 2:16x4+1:32x1 C lD - G lB / C - - u - / C H sA lA - / C lB u sA - / C - lA lB -",
    "B160 2:16x4+1:32x1 W lB T u lA / W G lB - lA / C H sA I lA / W - - u lS",
    "B161 2c:2,1,64 W b sB sA G / C - - sB lR / C lA - lA sP",
    "B162 2:16x2+0:32x1 W G sA H - / W lA u lA lA / C sA - lA t",
    "B163 6:100 W lB sB G - / W - b - - / C sD b lA lA / W - lA lA - / W sA - lC sA / C - u - lB / C lA sA - I / C - sD lA lA",
    "B164 6:16 C lB lB G lA / W lA - - - / C sA - sA sA / W lB lR - u / C lG - sD sA / C b lR lA sA / W lA u sB b / W - lA lA -",
    "B165 6:16 W lS - - G / W sA sA u u / C lS u lB sA / C sB - lA u / C - T sA lG / W sA b - - / W lA lA - - / C lB lD - -",
    "B166 2:16x3+0:32x1 W lA G T b / W H - lA - / W - sA T lA / W lB u lB - / W - - sA u / W lA lA - sA / W t lA - - / C lS - lB t",
    "B167 2:8x2 C T - G lA / C lA - - u / W - sD u - / W lB - lS - / C lA lA lA -",
    "B168 2:16x2 W G - sA sA / C lA lA - u / C - sA - lB / C T sA sA t / C sD - T lS",
    "B169 2b:100 W G - - t / W b sB lB lA / W - b lB - / C lR b lA sA / W lR - lB b / W - b lA lA / W T u lA lA / C - - - -",
    "B170 2:16x3 W T G lG - / C - lA I lP / W sA lB - lA / W lA b - -",
    "B171 6:200 C G lR b lP / C T - - - / W t b - - / W lB u lA -",
    "B172 2:8x5 C - t G lB / W lA sB t lB / C lA lD lA - / C lA u sB lA / W u lA lA lA / W - - I lA / W sA u sA -",
    "B173 2:16x6 W T G - sA / W - - - sA / C T sB - sA / W I lA b lA / C t - lA b / W lB sA lA - / W - lA sA lR / W - sA lB sA",
    "B174 2:16x2 W - lA G - / W u - sA lA / W sA lA - b / W lG lB lC b / W - lS - lA / C - - - -",
    "B175 6:63 W b sA sA G / C - lB u b / W sB - - lA",
    "B176 6:32 W - - sA lC / W G T lA lD / W lA lB lB lB / W sA sB lA u / W lA sA - T / W lS lP lG sA / W sP lB u -",
    "B177 2:16x4+0:32x1 C sS T lA lR / W G - lA u / W H - - - / W lB T lA lD / C u sA lB lA",
    "B178 6:63 W - lG lB G / C - - sA sD / W sB lB - lA / W - lC lA - / C u b - lA / C lA lA lA - / W - - sA lA",
    "B179 2:16x2+0:32x1 W lD G - lB / C lB H - b / W sA lS - sA / W u - - - / C - lA lA u",
    "B180 2:16x6 W lA sB lA G / W lA lA - sS / W - lA - lA",
    "B181 2c:0,1,32 C lA G lA sA / C - u T u / C t - b u / C b - lS - / W lA lA - - / W lA T b u / W sA lB - -",
    "B182 6:16 W lA u - G / C lA - b u / C sA - sB u / C - lA - sP / C lA - lD T / C T - - lA",
    "B183 2:16x3+1:32x1 W G - lA H / W lA lP lA b / C lB - b u / C sA - I lA / W lP - - t / W - - - lA / W t sA sA sB / C lA - lA sA",
    "B184 2:4x4 C lD - G lR / W lB - lA u / W - lA lA - / C sA sA T sA / C lG lA - - / W b T - - / W lG lA - lA",
    "B185 2b:100 C b lA - G / C sB - lS - / W sA sA lB u",
    "B186 2:16x2+0:32x1 W - I G b / C H T - lA / W lG lB sA u / W - lA lA lR",
    "B187 2:16x2+0:32x1 C sS G H - / W - sB lA lA / C t - lA u",
    "B188 2:16x2+0:32x1 C - lA T sB / W G lA lA lA / W H - lA sA / W - lA lA - / W - I lA sA / C sB b u sA / W lG lB lB t",
    "B189 2:16x1 C lA G u lA / W - lB sA T / W - lB lB I / C u - u lA",
    "B190 2:16x3+0:32x1 W G - t sA / W - t H lB / W lA lA lA u / C u - u lA / C b sB lA u",
    "B191 2:16x5 W lP lA b - / C G - - sA / W sS lB sA sA",
    "B192 2:16x3+0:32x1 W lB G - - / C lB T H - / W T t sA sA / W b T - sA / W - lA - -",
    "B193 2:16x2+0:32x1 C sA - G H / W lA lA lB lG / W lB - lC lA / W - sA - - / W lB lA sA - / W - - - sA",
    "B194 2:16x3+1:32x1 W - G lB sB / C b lA - H / C b lG sA - / C lB sB lA sA",
    "B195 2:16x2+0:32x1 W t - G - / W lA lA sB u / C H - u lB / W - lA - sA / W sA - lR lA / W lA lD sA lA / C I u lB - / W lB lB - lA",
    "B196 2:16x5 C lA lA - G / W - - - I / W lG sB - lG / C sB lB lA lA / W u u lB lB / C b sA - lA / W - u - - / W lA - u -",
    "B197 2b:100 W sD lD sA lA / W G sA sA - / W - lA lA sA / W lB - lB - / W sB - T - / C - - lA lB",
    "B198 2:16x4+0:32x1 W - b G H / W sA lB - lA / C - - - sB / W - T u sA",
    "B199 2:16x3 W T G sA lP / W - b - u / W u lA u lS / C lA lP lS b / W - - u t",
    "B200 2:16x2+0:32x1 W lA sA lA G / W u lG H - / W b lA lG lA / W u lB lC b / W - b u - / W lC - - -",
    "B201 2:4x1 W sA - sP lB / C G u lA - / W sA T sA sD / W - - - lA / W T - u -",
    "B202 2:8x4 W sA - - G / C sA lB - u / W u u u -",
    "B203 2:16x3+0:32x1 C lA T lB G / W lS H lA lC / W lB lA - - / W sA - lA -",
    "B204 2:16x2+0:32x1 W G lD - H / C - - u b / C - lA - sB / W - - - lC / C lR - lA u",
    "B205 2:16x2 C t lB G lA / W lA lA - - / C lB lB lS b / W lB lA lA lG / W lA lD u - / W lA - lS lB",
    "B206 6:63 W G b - lA / C lA lR lA - / C b - - sS / W b sS - - / C u lR lA lA / W b lB - lD / C lS u lA - / W sA sA lS -",
    "B207 2:16x5 W lA - G T / W sA lA - lP / W - lS b - / W - lG u sA / C lA lS - sA / W - lB - lA / C sB T - u",
    "B208 2:16x2+1:32x1 W G H lC b / C u - - lA / W sA sB lA lA / W lA lA t sA / C - lB lA - / W lD lA lA sB",
    "B209 2c:3,6,16 W - lC - lS / C G - lS b / W u lC - u / C lA - lG lA",
    "B210 2b:40 C G lA - - / W sA - - T / W sP sA t - / C - b T u / C lB - lA lR / C - u sB lA",
    "B211 6:200 C - lA G b / C T lA sB - / W lA lB - u / C lB sD sA sB",
    "B212 2:4x1 W sA sA lA G / W - lA - t / W lS - sA sS / C lA sB b - / C u sD - -",
    "B213 6:63 W - G lA u / W u - - lA / C - sA - sA",
    "B214 2:16x4+1:32x1 C G lA u t / W sA - H lA / W lA - sA t / C lB T - - / W u lD - - / W lS lA sA - / C sA - - lA",
    "B215 2:8x2 W G - - lA / W lA lA sA u / C lA lA lA lA / C lG sA - lB / W lA lA lB lG / W b lA - u / W lA - lG lA",
    "B216 2:16x3+1:32x1 W sA sB G H / W - b lA lA / C sB sA sA lB",
    "B217 2c:0,4,64 W lA G lA lA / W lB lD - lA / W - T u - / W - lA lA -",
    "B218 2:16x4+1:32x1 W sA - lB - / W G lG u lB / W H sB - - / W sA sS u sB / C lD b - lA / C lA - sP sA / C lB T - lS",
    "B219 2:16x2 W sA - G lA / C lA lA b - / C lB sA sA - / C sA u u sA / W sB - - lA / W b T lA -",
    "B220 2c:0,3,32 C lA sD sA G / W lA u lC - / C - - T lG / W lA lB sA sP / C - - - lA / W T - u - / W b sA sA -",
    "B221 2:16x3+0:32x1 W - - b lA / W G H - I / W lS lP T lA / C b - - T / W - sA - lB",
    "B222 2b:16 C - T u G / C - - lA lS / W lS T - - / W lG - - sA / C lA lA lA -",
    "B223 2b:200 W G T sB b / C lD sB sB lA / W b lA lG - / C sA sB lP sA / W b - - - / W lA lA lA sA / W sA lS - lA / C - sB t sA",
    "B224 2c:3,5,16 C G sB - lG / W sB b - u / C u lA lA lB / W - - lA u / W - lB lA sA / W lA t sA lB / W - b - sB",
    "B225 2:16x4+0:32x1 W - lB G - / W - lB - sA / W H u lS b / W lD - - b / W sB lA - lA / W sS lG lA - / W - u - u",
    "B226 2:4x1 W lA sP sA G / W - T - u / W - - lG lB / W - - - lA",
    "B227 6:16 W lA u sA G / W lD lA lD - / W lA sB b lA / C - lS - sS / C lA lA lB u / W lA lA T - / W sG sB lB u",
    "B228 2:16x4+1:32x1 W - lA - b / W G H lS t / W sA - sA lB / W lB - - lG / C - - u lA / C lA - lB - / W lD b lS lB / W - b sA -",
    "B229 2:16x4+0:32x1 W - - lB G / W H lG sB lA / C lB - lA lC / C sB lA lA sA / C lA sB sA sA / W lP lA I u / W lA sB u lA / W u lA t -",
    "B230 2b:200 W b G - lA / W lA lS - b / C lD b sA - / C I T sP lS / W t lA b lA / W lA sA sA I / W lA lC - - / W - - - lA",
    "B231 2:16x3+0:32x1 C sA G lC lG / C H sA - - / W lA lB - lB / C - - - - / W - - b - / W sA sA u u / C lA u lA - / C - - - lA",
    "B232 2:8x3 W G lB - lA / W - lB - lA / W sA lA sA - / W u lB sA u / W lA lB lB sA / C b u T b / W sB lR - -",
    "B233 2:16x3+0:32x1 W lA - lB - / C G lA sA H / C lA b - I / W lB - b T / W lS lB u - / W lA - sB u",
    "B234 2b:40 C lA G lB sD / C lA sA - lB / W lG sA lP - / W sA u sA sB / W - lA I - / W - - sA - / C T T - I",
    "B235 6:16 W G sB lB lA / W sA sB sB lS / C - - lB lB",
    "B236 2:16x4+0:32x1 W G lB H - / W - sB - b / W lG lA u sB / W sA lB lC lA / W lA - lA lG / C lA u - - / C sP lB u sS / W - - sB sB",
    "B237 2c:0,0,32 C G - - lA / W - lG sS lA / W b - lA u / C sB T t -",
    "B238 6:63 W G lA - lA / W u lA T t / W - lA lB -",
    "B239 6:200 C lG lP G - / C sB - T lA / C lA - - sS / C sB - - lG / W u sA b lC / C sA lA u u / C u lC sB lA / W sA u - u",
    "B240 2:8x2 W lB G lB sB / C b - - I / W lA u sA u / W - lA b - / C lS - - u / W - - - - / W - lA lB lB / W - - u u",
    "B241 2:16x4+0:32x1 C - - - - / C G H lA - / C - sA - u",
    "B242 2:8x1 W G lS b lB / W - lS lR lA / W - - b u / C - T lB lB / C - u u - / C sA lA - - / W - lA lA - / W - b lG lG",
    "B243 2c:0,3,16 W - lC G sA / W lA - lA - / W sA lS - lA / C sA - u - / W lA lB - lB / W - - lB u / C lA lB lA sA",
    "B244 6:100 W sS lA sD lR / C G lS - sA / W sA lA - lB",
    "B245 2:16x3+1:32x1 W G - - b / C H sA sB sA / W lB - - lC / W - sA - t / C lA - - u",
    "B246 6:200 C G lA lA - / C sA lA lA sA / W sB sB - lB",
    "B247 2:8x3 C b sB - sA / C G - lA u / W - - u T / W t t - lB / W - - - u / C lA lA sB lA / C t sA - lA / C sA - - lA",
    "B248 2c:0,4,16 C lG - - lA / W G - T b / W lG - lA sB",
    "B249 2:16x3+1:32x1 W - G sA H / C - I lD lR / C u lB - T",
    "B250 2:16x3 C lA sA lA G / W - sA b sA / W b - u u / W lB lB - b / W lA b lA - / C sA sB u u / C - - sB lS",
    "B251 2c:4,5,32 C G lS - - / C - u u lA / W u lR b - / C lA - lA lD / W - lB lC sA / C u - sA u",
    "B252 2:4x1 C sD G lA u / W lA - sA lR / W u lB sP sB / W - lG sA I / C sA sB - lS / C T lA sA lA / C lA - lA u / W lA sA t -",
    "B253 2:8x2 C G sA lA lB / C b lA sA lB / W - lA - - / C b - - -",
    "B254 6:200 W lA - lP u / W G T u - / C - lC sB - / W lA T - u / W - u sB lC / W - - sA lA / W u - T - / C lA - lP -",
    "B255 6:63 C G sG - lS / C sA lA - u / C - - - sA / C - u b sA / W sA - - T / W lA lD lA - / C b T sA sA",
    "B256 2:16x3+0:32x1 C G - lB sA / W H - lB lA / C lS lA sA u / W - lG - - / C u u - -",
    "B257 2:16x2 C lA lA sS G / W - lA sA sA / W - u lA -",
    "B258 2:16x3+0:32x1 W lD - lB G / W - T lA u / W H lA u u / W - sA - lB / W - b u lA / C u u - b / W sA - lA sA",
    "B259 2:16x2 W sA G sA sA / W lA b - sA / C lA sB u sB",
    "B260 2:16x4 W G - lR T / W u - - lA / C - b u - / W - t - lA",
    "B261 2:16x4+0:32x1 W - lA lA lA / W G lA u lP / C lA - H lB",
    "B262 2:16x3+1:32x1 W - lA lA G / C - - sA lA / C H - sB lA / W - - sP - / W u lS sB -",
    "B263 2:16x3+0:32x1 C lA - G - / C - b - - / C H lA lA lA / C - - - - / C - - - u / C lA - sA lA",
    "B264 2:16x1 W - - G b / W lA lG lA - / C sA lA lA lA / W lB sA lA lA",
    "B265 2b:16 W lA G u lB / W - lA - lS / W lS u - - / W - - u T / C sP sP - -",
    "B266 2:16x6 C lB sA b u / W G lC - - / W sA lB T lA / W - lA sA lA / W - sA - u",
    "B267 2:16x2+1:32x1 W sA lG G H / C lG t - b / W lD - sB T",
    "B268 2:16x2+0:32x1 W lA - - G / C lA H b lG / W T T - sA / W lB lA u lA / W - lA sS lG / C lA - - t / C lA lP lB lA",
    "B269 2:16x6 W G b - sA / W - - lA lA / W lB sB - - / C lA lP lA lA",
    "B270 2:16x2+0:32x1 W - - G T / W H lA t sA / W u sB u lA / C lD u b sA / C - - - sA",
    "B271 2b:40 W lA G - sB / W - lG lB - / C lA b T - / C - lA b sA / C sA - sA b / C lA lA lA lS / W - u lB sB",
    "B272 2:16x2+1:32x1 W G lA b H / C - lB lA sS / W u - - lA / W b lA lA lB",
    "B273 6:200 W - G lB lA / W T lA u - / W sA - u lB",
    "B274 2:16x5 C b G lA u / C sA u - sA / W T - t -",
    "B275 2:16x6 W lA - lA G / C sA lB - lA / W - u - sA / W b - lA -",
    "B276 2:16x6 W b G sA b / C lS - lA lA / C lA - u - / C b u sB -",
    "B277 2:16x3+1:32x1 W G t lA H / W lA lD - sA / W sA lC lA b / C - lR u - / C sB u - lA / W lA lB - lB / C sB b t -",
    "B278 2:16x3+1:32x1 W lB - G u / C I - H lB / C - lA T sA / W sA - T I / W T lG lA lB / W - sA lA lB / W - lA b T / C lA lA sA u",
    "B279 2:16x1 W - lA - G / W lR - - - / C lA T u t / C sA - b - / W - T b sB / W lS u - lG",
    "B280 2:16x5 C sA lA G lB / W - sA lB - / C sD lA lG b / W t lP lG - / W - - lA lA / W T lC lA lB",
    "B281 2:16x3+0:32x1 W b G - b / W sA H - - / W - lP sA lR / W u sB - sS / W sA - sB -",
    "B282 2:16x3+1:32x1 C G - lS t / W u H sS T / W - u lA - / W - lS lA -",
    "B283 2:16x4+0:32x1 W lC - G lA / W lB - T H / C sA - sA - / C lA b sA b / C u sB sA - / C lG lB lA u / C u b - lG / W - - T -",
    "B284 2:16x3+1:32x1 W lB lB - - / W G lC t sA / W sA sA H - / C lA u - lA / W - - t lA / C b lA t sA / C b sB lA - / C lA lA lA lA",
    "B285 2c:1,6,16 W lA - G - / C sB lB lG - / W - u b lS / W sA - lA sA",
    "B286 2:16x3+0:32x1 C - T - - / W G lA b - / W - H - - / C - sA lC -",
    "B287 6:63 C G sS - sB / C lS lB - u / W u - - sA",
    "B288 2:8x2 W G b sA - / W sD lB lA lA / C sA - lA -",
    "B289 6:63 C G t lB - / W lP lA T lD / C b u sG sP / C lA - u - / C I lB T sA / C I sA u lA",
    "B290 6:63 C T G u - / C sA b - - / W lB lB sA - / C sA lB sA sA / C - lA sB - / C u - u u",
    "B291 2:8x6 C lA u G lA / W - - lA u / C - lA T lA / W b lA u b / W lA - lS lB / C b u sA lB / W - b sA sA",
    "B292 2:16x4+1:32x1 C - lA G - / W lR lB lD H / W lB T lG lA",
    "B293 2c:4,4,16 C lA b - lA / W G T lB lA / W lR lA sP u / W T - lA lB / W lC u lA - / C lA lA lB - / W lA lA sA lC",
    "B294 2:16x2+0:32x1 C T u - sB / W G sS lA u / W H - - I / C I lA T lA",
    "B295 2:16x1 W G sD lA sA / C sA lA lB b / W lB - b sA / W u - - lB / C sA sA b - / C lA lA - sP / C - - lB u / W u sA - -",
    "B296 2:16x4+1:32x1 W lD lA T G / W lG - t - / C H lA - - / C lA lC lA -",
    "B297 6:100 W G sG - - / C lC - u lA / W b lA - lA / C - lB - lD",
    "B298 2b:16 C lA - I G / W t - lB - / W b - sA sB / W lP sP lB sA",
    "B299 2:4x1 C G lB sB - / C b sA u sS / W lA u lA - / C sB - lA lB / C u - b - / W sA sA sA sA / W T b u -",
    "B300 6:8 C lA lA G - / W lA lS sA - / W sS lA T T / C lA sA lA lC / C - lS u - / C lA u - lA",
    "B301 2:16x5 W G lA lG b / W sS - - lA / W u - - sS / C lS T lA -",
    "B302 2:16x3+0:32x1 W b - - G / W - sA - H / W - b - sA / C lA sB - - / W b lG - sA / C sA lA u I",
    "B303 2:16x2+1:32x1 C G - sB lB / W u b H lS / W lP b sA T / W - - - - / W u lA sA lS",
    "B304 2:4x1 W b lB lP G / W - T sA - / W lR sA u sA / W T lG lA - / W sS - t - / C - lB sS lA",
    "B305 2:16x4+1:32x1 W t lA - - / C G sB - lA / W H lD u sB / W lA - lB lB / C u lA lA sA / C - b - lA / W - - lA b / W - lA lA -",
    "B306 2:16x6 C sA G T u / W lS sB sA - / C - sA - sA",
    "B307 2b:200 C lA - G T / W u - lP lB / W - sD - u / W sA lS lA T / W sP lA I sA / W - sA u -",
    "B308 2:16x4+1:32x1 W lA - - G / W H sB sP sB / C u lA lB sA / W lA lB lA - / W sB lB sS - / W u lA lB t / W u lA - lB / C - - - -",
    "B309 2:16x3 W G lA b - / C b lA lB u / W - u - - / W - lA - - / W lC u - u",
    "B310 2b:40 C - lC G sP / C b - lA lA / W u - - b / W sB - lB sB / W sB sB - sA / C - t I u / C sA lA sB - / C T lA sB -",
    "B311 2:8x4 C I - - G / C sA - lA - / W - lA lB lA",
    "B312 2:16x2+1:32x1 W - G t lA / C - H - sA / C - lA lA - / C lG sA lB sB / W - lA - lA / W sS lA lA lS",
    "B313 6:100 C sA lA G - / C b T sA - / W u - lA T",
    "B314 6:32 W sA lG G - / W T u b - / C sA - u lA / C lA lA - lB",
    "B315 2:16x2+0:32x1 W sA G I H / C lB b sP - / W u - lA lA / W lS - - lA / W lA - lP t / C lA lA - T / C - lA - lG",
    "B316 2:8x1 C - lA sA G / C - u - lA / W T lB b sA / W u sB - lB / C sA - sA - / W lA lS sA sA / W sS lA sA sB",
    "B317 2:16x1 W G - lA lS / W lA - T b / C t lA lA u",
    "B318 2:4x6 C lS G - - / C - b u - / W lB lB - lA / C u lB - - / W I lA sA lC / C t lD b - / C - - - lA / C u sB lA -",
    "B319 2:8x1 W I lS T lA / W G sD lB lR / C - - lS - / C - - - lA / W lA sD lA lA",
    "B320 2:16x2+1:32x1 W lB - G H / W b lA sS b / W - sB - b / W u - sA - / W T u lS sB / W lA T - lA / C lA - lB lB / W - - - -",
    "B321 6:100 W lS lA sA G / W lB - u sA / C b lA - lA",
    "B322 2:16x3+0:32x1 C lA lA G lC / W lA lB u lA / W H sP - sA / C sA sA lS - / C - lA - lC / W - lA - lB / W lA b u -",
    "B323 6:32 W G lA - - / W I lR - lA / C sB T sA sA / W lD sA sA - / W lA - b - / W - - - T / W lA sA lA lB",
    "B324 2:16x2+0:32x1 C - - - lB / W G lB sA lA / C H - - T / C - lA b u / C T - lA lA / W lG lC lB lB / C - sA sA - / C t lP lP sA",
    "B325 6:8 C - sA G lA / C - lA - t / C - lA - sS / W lA b T lA / W T sA lG sB",
    "B326 2:16x1 W G lA - sS / W - sA lP T / W lB b lA - / W u lB - lB / C sA lA b - / W - t sB I",
    "B327 2:16x3+0:32x1 W lA - - - / C G t sA lA / C H - u u / W t sB T u",
    "B328 2:16x2+0:32x1 W - sA G - / W b H - lA / W lG - - u / W t sA lA -",
    "B329 2:16x2 C G - sS sA / W lA sA b - / W lB - lA - / W b lB u b / W sA b - - / W lA - - -",
    "B330 2:16x4+1:32x1 W - T - - / W G lP lS sA / C u lA H - / C - lR lA lA / W - t u T / W lR t lA sB / C lA - b lA / W - I lA lD",
    "B331 6:63 C lB u u G / C u sB - b / C sB - - T / C u - u lA / W sP lR - -",
    "B332 2b:40 W T lA - lA / C G sA b - / W lA sA - -",
    "B333 2:16x4+1:32x1 C sB G - lA / W lB sA H - / W - lD - lB",
    "B334 2b:200 C G - sA lB / W - lA sA - / C lR lA - lB / C u - lA -",
    "B335 2:16x3+0:32x1 C - G lA lC / W - lA lA H / W lD lA lA lA",
    "B336 2:16x2+1:32x1 C b lP lS lA / W G lB sA H / W sA lA I -",
    "B337 2:16x2+0:32x1 W sB sA G lA / C H lA T - / W lA - lG lA / W t b sA sA",
    "B338 6:32 C lB lS G lA / C sB lC - lA / W lB sA - lA",
    "B339 2:16x3 C sD G b lA / W b u u lA / W sA u u - / W T - lS lB / C sA sS lA - / W lS u - lA",
    "B340 2:16x2+0:32x1 W T - lA G / C lA H u T / C b u lA b / C sA sA - -",
    "B341 2:16x2+1:32x1 W sB I b G / C lA sA lB H / W t - lA - / W lB - - lB / C b T lS sA / W t - u -",
    "B342 2c:3,6,64 W sB sB - lA / C G lG - T / W u - - sB / C - - - - / W lS - lA lA",
    "B343 2:16x2+0:32x1 W - lA G - / W b u u H / C lA - lA - / W - - T t / W - - u sA / W lB - - lA / W T u - lB / C t lD lS u",
    "B344 2:4x5 W G lA u sB / C sA - lA I / W - lA lA u / C - - u -",
    "B345 2:16x5 W sD lD - lB / C G sB lG sB / W - sB T lB / W - - u lB / C - b I lG / W lR - - - / W lA lA - sP / W u - lB lA",
    "B346 2:8x5 W t - G sB / C lA - sB - / C lA lS sA - / C - - - sA / W - T u - / W b sP - - / C sA lG - -",
    "B347 2c:1,1,16 W lA - u - / C G - lA lA / C u T - - / C lG - u lG / W - - t lR / C sA lA - lA / W sB lD sP lB",
    "B348 6:63 C sB - b lG / C G - sB lR / W lB - - lA / W - lA lA -",
    "B349 2:16x3+0:32x1 C lA G H b / C sB lB - u / W - - sA - / W t - lA sB / C lA T sA lB",
    "B350 2b:100 W sS G - - / C lA sB lA T / W - lA - - / C - - b lG / W b lB lA -",
    "B351 2c:3,4,16 C - lA G lA / W b lS lA - / W lA sA u lB / W sA sP lA - / W - - lA lA",
    "B352 6:200 C lA - T sB / W G b - b / W - - sA - / W lD sB T lA / W lA - sA lA / C u b - - / C - lD - u / W b lB lB sA",
    "B353 2:16x2+1:32x1 W G - - H / W lA b t b / C sB sA lA - / C - sB - b / C lA lG - lA / W - lA lP b / W lA sB lA - / C sB - sA lA",
    "B354 6:32 W lB lA lD lS / W G lB lA sB / W lA u - - / W lB b lB - / C lB - sA lB / C lA - lB sA / C - lD lA lB / W sD T lA -",
    "B355 2:16x4+1:32x1 W lA - G lC / W u lA sB H / W lA lA - T / C lB u lA sA / C lA - - b / W sB - lA u / W b - lB - / C sS - - -",
    "B356 2:16x2+1:32x1 W - lA G - / W lC lA H - / W sA - - -",
    "B357 2:16x2+1:32x1 W G lA u sA / W - lA H - / W lA - lA - / W - u lG sA / W - sA lP lA",
    "B358 2:4x6 C t lA G T / W sP sA u b / C lA lA lB u / C - - u - / W - - - sA",
    "B359 2:16x4+0:32x1 W b - G lA / C - H u b / C u T lB - / W lA - sB b / W lC t - lA / C lS lC sA - / W - - lS lA",
    "B360 2:16x2 W G sB b sB / W lA b lP sA / W u lC lR b / C sS lA sB lA / C - T lA -",
    "B361 6:63 W G lA - - / W lA lA - lA / W sB lC - - / C b sA - lA / W u - u b / W u lS sA - / C sB - lA lB / W T b sB sG",
    "B362 2c:2,4,32 C T G b t / W u sA sP - / C - sB sS b / C u sA - lP / C u b u sA",
    "B363 2:16x3+0:32x1 W - G b lA / C - b H u / W u lA - b / W - lA lD u",
    "B364 2c:1,1,32 W lA lB t lB / C G u - lA / W lB lA - lA / W - lB - sA / C lA - - lA / C T sA u sA / C - lA lS -",
    "B365 2:16x1 C sD - sA G / C lA - lP sA / C lA - u u / W T - b lA / W lA - lA lC / W sS lB lG lG / C - sA lA sA / W lA lA - u",
    "B366 6:100 W T u - - / C G b - lA / W sB - - sB / C lA lA sA sA / C lA sA b lA / W lS lS lD u / C - - lA - / W sA u - lC",
    "B367 2:8x1 C - - - lG / W G lA - - / W lA - b T / W lB lA u u / C - lS sA sB / C lA lA lA lB",
    "B368 2:16x1 W - lB b G / W - - T sA / W sA - lA lA / C T sA - sB",
    "B369 2:16x3 W b lG u - / W G I sB sA / W lA lA b sB / W - lA sA lG",
    "B370 2b:100 W sA lA lP - / C G T sA lA / W lA lP - lA",
    "B371 2:16x1 C G - - - / W sA lB u I / C - sB u u / C - - lB - / W lA - - -",
    "B372 2b:16 C G sB - lS / W u u sS lA / W - lR I - / C lB - lA I / C b - b u / C sB lG lA lG / C - - sB -",
    "B373 2:16x5 W sA - lB G / C - lA b lS / C lA - - lA / C - sA - sA / C sA lD lA lA / W sA lA - sA",
    "B374 2:8x2 W sP - - G / C lA sB - sS / W lA - sP lA / C lA lG - sB / C t - - lG / W sA t - lA",
    "B375 6:8 W I u lA lB / C G sA T sB / C sA u - b / C - lA T -",
    "B376 2b:100 W - G - lA / W b u lB sA / W sS sB - sA / W - - u lA / W T u sA - / C u u sA u / W u u T - / C lS lA - -",
    "B377 2:4x4 C G - lA - / W u sB - sB / W lA I - - / C lP b T - / W lA b sA sA / W sS lA - b / C sA - - lB",
    "B378 2:16x2 C lC - - T / W G lB sB T / C b - lA - / W sA lA lA - / C u - - sA / C sB - - lC / C - sA lB u / C - lG sA -",
    "B379 2:16x4+0:32x1 C lB - - G / C b u H u / W lA lB lA t / W lA lB lA sA / C lA - - - / W u sA u u",
    "B380 2:8x1 W - G - - / W I lP b - / W b lB sA sA / W lB lB b sS / W lA sA lS -",
    "B381 2:16x4+1:32x1 W sB - lB - / C G - H - / W - lA - - / W - u b - / W b - - b / C lD lA sA u / W - b lA sA / C u lA lG lB",
    "B382 2:4x5 W - lA u - / W G lB lG lA / W lB u - u / W lB lB - - / C lA lB - - / C lS lA lA u / C sA lA lB -",
    "B383 2:16x3+1:32x1 W G lA lD H / C lB sB - T / C - sP - - / W lA lS - - / W sA b sA u / W lB - - lD",
    "B384 2:16x3+0:32x1 W b lA lA G / W sA T H - / C sA - - -",
    "B385 2c:1,4,64 C t lA sA G / C - T - - / W sA lA lA T / C u sS u lC / C - - - - / W u t - T / C lA b - lA",
    "B386 2:16x5 W - G sB - / W - - lB lA / W lB - b sA / W - lA t sA / W sA T - - / C sA lA - sA / W lA - t lB",
    "B387 6:8 W G T u - / W u u u - / C u lA - sB / W b - - - / W - lA sA T / W lG sS - -",
    "B388 2:8x1 W G lA sA t / W - t sA - / W - u lB u / C - u lR - / C lA sB lP b / W u lA T lA / W lA lA sA -",
    "B389 2:16x6 W - lA u G / W b u lB lA / W lA lP - sA / W - lA sP -",
    "B390 2b:200 W - - sA lD / W G sB - lA / C lA - lA lA / W lA T sS lB",
    "B391 2:16x1 W sP G sS sP / W lG - T lS / W - sA lA b / C lA b lB - / W u - - lA / C - I - lA",
    "B392 2:16x2+0:32x1 W G sA sA - / C H lB T lA / W T - lC sB",
    "B393 2:16x4+1:32x1 W - sA I - / W G lB - H / W T - lA -",
    "B394 2:16x2+0:32x1 W sB G sA - / W H T lS - / W - lA - b / C - - - lA / C - - - lS",
    "B395 2:16x4+0:32x1 W sB G b - / C - H - sP / W sA t sA - / W t T - lA / W lA lA - u / W I lS t - / C lB - lG lS / W - lA lA lB",
    "B396 2:16x3+0:32x1 W - b lP lA / W G T lA sA / C - u H sB",
    "B397 2c:0,1,16 C - G T sA / W - sA lB - / C u I lA lB / C lB lG - -",
    "B398 2:16x4+0:32x1 W lB T t lB / C G - I - / W sA u H t / C lA T - lA",
    "B399 2:16x2+1:32x1 C - - G T / W t H - - / W lG - sP sA",
    "B400 6:8 C lS - G - / C - b - u / W - lA lA sB / W - lA sP I",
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
    printf("\nbus/bus-freshgpu\n");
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
    printf("\nbus/bus-freshgpu: Done.\n");
    for (;;) VSync(0);
}
