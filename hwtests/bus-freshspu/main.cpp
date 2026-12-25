/*
 * bus/bus-freshspu - 400 fresh random blocks beside a write to the SPU (2026-12-25, the clock-map session, AngryEmpath's project).
 *
 * WHY. Judge day's blocks are seen; a rule found on them counts once it holds on blocks nobody has looked at (experiments/clockmap/dmaerr).
 * WHAT. bus/bus-freshspu' harness, words and output; the blocks by its own draw with another seed (mkfresh.js). HELD OUT: read the totals, not the blocks.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-freshspu --quiet=6000`.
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
    "B001 4:8x3 C - b G lA / W lR - - u / W - lA sG - / C b - u - / C u - - sB",
    "B002 4:8x1 C - lB I - / C G T lR b / C lB lA u lA / C lR - - b / W - - lA lA / C lA sA - sA / C b - sA - / C sB lA lB sA",
    "B003 4:8x2 W lA sA lB - / W G - b sA / W T - lA -",
    "B004 4:8x1 W lP lA lC lC / W G - - - / C b - - - / W b lA lA lA / C lB u lA lA / W lB lA - sA / W I lS sA t",
    "B005 4:16x2+6:16 W lB T - G / W u H b - / C sP lA - lB",
    "B006 4:4x1 C lA lA G - / W sP u b lA / C lA lB sG - / W sA lA u b / C lA T - u / W - - u - / C - t T lA",
    "B007 4:16x3 W sB lA u G / C lA lB lA lA / C - sB u b / W - - t u / C t - - - / W sB sA - -",
    "B008 4:16x2+6:63 C - G - lA / C lD H lA lA / W lA u - lA / W sB u - -",
    "B009 4:8x3 C G b - sB / W lA lG sA sA / W - lA lB lB / C T lA - - / W sA - u lB / W sB - lA sD",
    "B010 4:16x2+6:63 C lA lA u sA / C G lB lG - / W - H b - / C lA u sA lA",
    "B011 4:16x2+6:63 C - G - - / W - lA H sA / C lB - lB lB",
    "B012 2:16x4+4:16x1 W sA t T G / W T lA H sA / C T sB lP sS / W T lA t sA",
    "B013 4:16x2+6:63 W - G sA b / C lA H u u / C - T u -",
    "B014 4:8x1 W - sD lA - / W G - - lA / W - - - sB / W sG - sA - / W - lB - - / W lA - lD lG / C - lB lA sP / W - - lB u",
    "B015 4:4x1 W lA u sB G / C - b lA - / C sA b lA u / C - sG sA u / W b - - lA / W b - lG -",
    "B016 4:8x3 W - - G lA / C - - - sD / W - - sA b / C - b u -",
    "B017 2:16x2+4:16x2 W - - G sA / W H lG - - / W - lA - T",
    "B018 4:8x2 W G lS lA u / C I lB - - / W b - lA lB / C u sA lB lA / W lS - - u",
    "B019 2:16x3+4:16x1 C - - lA G / W lA lP b lA / W lA H t - / W - lA sP lA / W lA - b - / W - - - - / C u lA lA u / W - b sA sB",
    "B020 4:16x2+6:16 W G - T u / W - H lA b / C - lB sB - / C u u - t / C u - - sA / C lA lB lB u / W - - lB - / C T - - u",
    "B021 4:16x2+6:63 W lA - G T / W H sA sA - / W lA - sA lB / C lB sB - - / W - u lA - / W lA lA - - / W sA - sP lA",
    "B022 4:4x2 W b - sA b / C G lB sA - / C b lA - lA",
    "B023 2:16x3+4:16x2 W lA u sP - / C G - H u / W sA - - - / C lA sB - T / W - b lA - / C sA - sA lA / C lA - - lA",
    "B024 2:16x2+4:16x1 C G lA sA - / C H lG lA - / W sA lG - b / W sB sA - lP / C - - lA - / W lR sA u lA",
    "B025 4:16x2+6:63 W sA sB - G / W lA u H u / C - - lB lA / C u lB b sS / W T - - u",
    "B026 4:4x1 W G b - lR / W lA - lA u / C - I lC - / W b sA - I / C u lA - I",
    "B027 4:16x2+6:16 W sA sB G lA / W u H - T / W lS - u - / W lA T sB lB",
    "B028 4:8x1 W G sD - sA / C b sA sA - / W lD b T sA",
    "B029 4:16x3 W - - lB G / W b - sA u / W - - - - / W lA lA lP u",
    "B030 2:16x2+4:16x2 C lB - - - / C G lA lA - / C - - H T / C b sB - u / C - - b lA / W sP - u t",
    "B031 2:16x4+4:16x2 C sA lA G u / W - H u - / C lB lB sA sA / W - lB lA - / C - sD lA t / W u u lA lB / W lB sA - T / W lA - - T",
    "B032 4:16x2+6:63 C lA lA sA G / C - - sA H / W u - - -",
    "B033 4:8x1 C lA - lA G / W lD - lA lA / C u lA sP lB / W - u sA - / W u sA b lB / W lB lA b - / W sB sG I lA",
    "B034 4:16x3 W lA sA lS G / C lB lS - b / W lP - T -",
    "B035 4:4x2 W - - - I / W G lA - lA / W - - - T / W T sA - T / C b T - u / C lA I lA - / W I - sA lA / C u u sB -",
    "B036 4:8x1 C lA G - lA / W lC lA u - / W lP sB sB - / W lP lA sB u / C - sA sA sB / W - lA - -",
    "B037 2:16x4+4:16x2 W lB lA - - / W G lG - - / W lA I H lA / C lA - - -",
    "B038 4:16x2 W lA lA sG b / W G - u lA / C - lB - lA / W lB sB - lA / W - sA lA - / W lA - sA lA / W lB - - lP / C - u lB -",
    "B039 2:16x4+4:16x1 W lA T T G / C T lB - lP / W H lB u T",
    "B040 4:16x2+6:16 C - sA G H / C lA sP - sA / W T sP lD u / W lG lC - lA",
    "B041 4:16x1 W sS G - lA / W - sA - b / W - - b - / W - lB b t / W - lB - - / W T lA - lA",
    "B042 4:16x2+6:16 W b lC sB G / W - H - - / C - - lA - / C - lA lA lA / C lA sA - u / C lA lS lP u / C lA - u T / W - - lA -",
    "B043 4:8x1 C lB sB - sS / W G lS b sG / C u - - T / W sS lA u I / C T sA sA sD",
    "B044 4:16x2+6:63 W b G T lA / W lB H - lA / W sA lA lA u / C lA lG u lG / W lA lD sA - / W lA T b lB / C u - T lC / C lB lG - lA",
    "B045 4:16x2+6:63 W - G - - / W lA lA sA H / C lA - sA u / W sA T - lA / W u lA lB - / W - lB lA T",
    "B046 4:16x2+6:63 W G lB u H / W lB - T lB / W sB b lG lA / W u sA - - / C lA sA lA sB / W lA - sA u / C lA sB sG T",
    "B047 2:16x2+4:16x1 W sB lA G lA / W - - b - / W H - t -",
    "B048 2:16x4+4:16x2 C b lA G H / C lA b u sA / W lA sA lA - / W b I sA sS / W - lA T lB / W lD u b - / W - - - -",
    "B049 4:8x3 C lB G lA sB / W lS lC - - / C u lB - - / W - u lA lA / W - sA - -",
    "B050 4:16x2+6:63 W lA sB G lS / W H u b - / W sA b sP - / W - - - lB / W sD lA lP b / W lG b u b / W u sG u lC / W u lB lA lP",
    "B051 4:8x2 W G lA b lA / W sA lS - lA / C - sA u lA / W - lA lS - / W lC - T lG / C lA lB T lS / W sA b u T / C lB u - sA",
    "B052 4:4x2 W T G lG lB / C - sB u lR / W lA - sA - / W lB u - -",
    "B053 4:16x2 W G lA sB b / C - lR - lA / W t sA - - / C lR sA lD - / W lB - sA sB",
    "B054 4:16x2+6:16 C - G H - / C lA u u lB / W sA lS T - / C sB sA T lG",
    "B055 4:4x2 W G T - lA / W - - u sA / C lS sA u - / C u lA lA u / W - lP sB sA / C sA lS - lS / C u - - lA / W lB - lB lP",
    "B056 4:4x3 W lA lB u lA / W G sD - b / C u - lA b / W - lD sB sG",
    "B057 4:16x3 C lA - - lA / W G I sB lA / C - lA lS - / W sA sA - lA / W sA T T u / W sA u b sB / C lA lA sA -",
    "B058 2:16x4+4:16x1 W G H - sA / W lA lA lB lP / C u sA sA lA / W T u - - / W lA - lC - / C sB - sA I / C lB b sD lC / C lB lC sS u",
    "B059 2:16x2+4:16x2 C - lA b G / C b H u u / W lB sA lB sA / W lS - - lD / W - lB lD t / W lA sA - -",
    "B060 2:16x2+4:16x2 C G lA sB H / C lA - - - / W lA lA u u / C lA sA - - / W - I - lA / W b sA - -",
    "B061 4:4x2 W lA G sS lS / C T lA - T / W - t sS - / W lD lA u sS",
    "B062 4:16x2+6:63 W lA G sB H / C sG lA - - / C - t - - / C lA sA lA - / W sB lS - -",
    "B063 2:16x4+4:16x1 W G sS b H / W lA sD - b / W u lB - - / W - - u T / W sA - u sA / C u sA lA -",
    "B064 4:8x2 C - sA G lA / W - - lA sB / W lA lD lA lB",
    "B065 4:4x2 C - sA - lA / C G sA - u / C b - T - / W sB sA lA lB / C u - sA lA / C - - T sS",
    "B066 2:16x4+4:16x2 W - - - sA / C G H - - / W lA sA u - / C lA u sA lB / C sB - sB sA / W sA lR u lC / W - - - - / W lA - sD -",
    "B067 4:16x2+6:16 W - b T G / W lA b H lR / C lA b lB sD / W u - u - / C lA - sS -",
    "B068 4:16x2+6:16 W lA - G lB / C lA sA - lA / C H sA b - / W lS b u - / W lB u - -",
    "B069 4:16x1 W lB lA lB sA / C G u lR u / C - - sB b / C sP lA u lP / W - lB b lR / W lB - sB u / C T - sA lA",
    "B070 4:4x3 W - - G lC / W b - sP sG / W sA lS sA lA / C sA sP - sB",
    "B071 2:16x3+4:16x2 W G - - b / C sA - H - / W T u - - / W lD lB - -",
    "B072 4:4x3 W sA G - sB / C sP lA lB u / C - lB lB T",
    "B073 4:16x2+6:16 W lR - - u / C G lA sS - / W H - b u / C - b - lA",
    "B074 2:16x3+4:16x1 W - - G sA / W lA - I - / W H sA lP lA / W sP - lA lA",
    "B075 4:16x2 W G lD T - / W T - sA lC / W sA - lC - / W lA - u lB / W lA lA lS - / W sA b sA u",
    "B076 2:16x3+4:16x1 W lA T G sA / W H - - lB / W - b - - / W b - lA - / C lA u sB lA / W - - sP b / W sA - b - / W T lA - lG",
    "B077 4:16x2 C G lS lA - / C - b - - / W lA sA sB - / W - u sA lA / W lB - sB lR / W sA lA lA lA / C - - lA -",
    "B078 4:4x2 C lA - G - / W - lA sB lG / W sD lA - t / C - lA t lG",
    "B079 4:16x3 C lA lA G - / C - - - - / W lA sA - - / C b lR - lB / W - lB sB - / W - - lB T / C lA lA lA sA",
    "B080 2:16x4+4:16x1 W sB b lB - / W G H lA sA / C lA - u u / W sA - sA sA / W lA lB u -",
    "B081 4:16x2+6:16 W lC sA G - / W lP H lB lB / C lA sA - sA / C u - lR t / W sA sA b lA / W lA sB t lB",
    "B082 4:16x2 W lA sA - G / W sA T lB - / C sP sA sA lA / C lA - lA lA",
    "B083 4:16x2+6:16 W lA sA - lA / C G u lA H / W - lA sB - / C u u - sA / C sB - lD - / W lB I lB -",
    "B084 4:16x2 C lA b - G / W - - - lB / C lC b u -",
    "B085 4:8x2 W sB lB G u / W - - lA b / C - u T lP / W - b - -",
    "B086 2:16x4+4:16x1 W - - G sA / C lA lB t sA / C H t - lG / C lB - sA -",
    "B087 2:16x4+4:16x2 W G sS lA sA / C H lA lA lG / W lB - t - / C u lB u lR / C b u - sA / C - lB sA u / W u lB lB u",
    "B088 4:16x2+6:16 W - sB - lB / C G - H T / W - - b - / W lA t - u / C - - b lA / C - - sB T",
    "B089 4:16x2+6:16 C - G sA lB / W b H lA lA / W T - - t / C sA I sA lA / C u - - - / C sP - - lA",
    "B090 4:4x1 W - lA - G / W b - sB sA / W lB - sA lB / C lA - lA lR / W b - lA T",
    "B091 4:4x3 C G sA - lA / W - b lA sS / C t sA - lA",
    "B092 2:16x3+4:16x2 C sB lA G - / W - sA H lA / C b - - -",
    "B093 2:16x4+4:16x2 W lA G sA H / C sB - sA sD / W sD sA - - / W - lB b u / W - lS - lA / C T u - - / W lB sB - sA",
    "B094 4:8x2 C b - G lA / W b sA lS lB / W sA lA lA T / C lG lA - b / W T - lA -",
    "B095 2:16x4+4:16x1 W sS G T H / W sB b - lP / C u lA - - / W sA lA T sS",
    "B096 4:16x2+6:16 W G I t lA / W - - H - / C - T lA lR",
    "B097 4:16x2+6:16 W lA - - T / W G lA sA H / C t - u u / C u T b lA / C T lA sA lB / W sA T - u",
    "B098 4:8x3 W lA G - T / W - sB b lA / W u - - sA / W - sB - - / C b - T - / C lB - lA sG / W - - lS t",
    "B099 4:16x2+6:63 C G sA lB H / W - - - lA / C lA I - t",
    "B100 4:16x2+6:63 C - T G - / W lB t H u / C T lB - - / C - sD sA u / C lR lA - t",
    "B101 4:4x1 W G - lA b / W lR sP sA - / W u u - lA",
    "B102 4:8x1 W - - G lA / W lA lA sB sA / C sB u lD -",
    "B103 4:8x1 C - G sP lP / C - lD lA - / C - lA b sB / C sA lG lB lA",
    "B104 4:16x2 C sB lG sA G / W u - lA - / C b lA u - / C u T lA sA",
    "B105 4:16x1 C - lP sG G / W u sA lB - / W sA - lB lB / C - lP lB u",
    "B106 4:4x1 C sA G lA lA / W u b u lB / C b lA sA - / W u lA b - / W sA b lB u / W sA lS sP - / W lG t - - / W lA - - -",
    "B107 4:16x2+6:16 C G lS sA - / C lD H sA sP / C - lA lC - / C lB - - -",
    "B108 4:4x3 W G sA lA lA / W - - sA lB / W lA lA - lA",
    "B109 4:16x2+6:16 W G H lA sA / W - lA sA sB / W - - u sB / C lA u - sA",
    "B110 4:4x1 C lB sP sB G / W lA u - - / C lD - lA sB / W - - sB - / C sA lD T lS / C T - lB lS / W - T lA sA / W lP u lA u",
    "B111 4:16x2+6:16 C - - lA lB / C G - lD H / W lA sA lR - / C lD lA lA sA / W lA b u -",
    "B112 4:4x3 C - G - lA / W lD - lA b / C - lA sD b / W - lB lB u / W - lA - sA",
    "B113 4:16x2+6:16 W lB G - - / W lC lB H lA / C T lG u lA / W u - lA lB",
    "B114 4:4x3 W - sG G - / W lB - sA b / C u sB - - / W lB sA lB - / W lG lB - sB / W lS t lA lA",
    "B115 4:16x1 W sA sD lA - / W G lA u u / C lA lA T - / C lA b lB t",
    "B116 2:16x3+4:16x1 C lA lA G lG / C - lA H b / W sS lB T - / W - - - lB",
    "B117 4:8x2 W - G - - / C sG - lA lD / C T lB - u",
    "B118 4:16x2+6:63 W lA G - lA / C - sP H sA / C - - t lA / C lB lA b lA / W - b - lA / W - b lB lG / W - sA - -",
    "B119 4:16x2+6:63 W lP sD G lB / W b - sD H / C - - sA sA / W b lA - lB",
    "B120 4:4x1 C sB lA - G / C b lS lA lA / C u u u sD / C sB lA lA - / W lC - u - / W u lA sA u",
    "B121 4:16x2+6:63 W lA lB b sB / C G lC H sS / W sA lC sP - / W sS sA sA lB / C lS lA - lB / W lA u sB lA / W - - u lG",
    "B122 4:16x2+6:16 C - lA b - / W G H - u / C - - b lS / W u lB b lB / W sA I lA lA / W lS b - lA / C sA sA lA - / W - u lA sA",
    "B123 4:8x1 C lA G lS - / W lA - - lA / W lP lA T - / C sB sA - - / C - lD u - / C I u lS - / C sA sD T lA / W - lA - -",
    "B124 2:16x3+4:16x1 C lA lA G lA / C T b T H / W sA lB sD - / C - - lA u / C T lA - lA",
    "B125 2:16x4+4:16x1 C b - G sA / W t H sB lB / W - lB lR lA / W lB lG lS lA",
    "B126 4:16x2+6:16 C G lB sB sD / W lC lD H u / W lA lR - T / C lS sS sS - / W - I - lA",
    "B127 2:16x4+4:16x2 W - sA lS G / W sB H - - / W lB lA lA lA / C sD u sA I / C - - b lP / C sA - b u / C lC - - u",
    "B128 2:16x3+4:16x2 W - lA G H / C - T lA - / W t lD lB lP",
    "B129 4:16x2+6:16 W G I H sA / C b lA u sA / C lA b - b / W sA - lA - / C - u - u / W lC sG t - / C - - lA -",
    "B130 4:4x1 W lB lA G - / W lB lS lA T / W sG lB - - / C lA b sB lB / W lB lB - -",
    "B131 2:16x2+4:16x2 W sB lG T G / C lD I b H / W - lA sB sD / W sD t b u / C - lS lA lD / C lS T lA lB",
    "B132 4:8x1 C lA sB G - / W - lB lB u / C lA - - b / W sA sB lB lA / W sA lA - t",
    "B133 4:4x3 W lA G b lA / W lA - - lA / C T b - lB / W - lG lS sA / C lB u sB - / C sB u - lS / C lA lA lB sG",
    "B134 4:8x2 W sA - sB - / W G sA - T / W sB I - - / C lA - lA b / W - T sA - / W lA - lA - / C T b sA lA",
    "B135 2:16x2+4:16x2 C lS - b lA / W G - H - / W - lP lA - / W - - lA lA / C lA - lG sA / C lA lG u sA / W - sD t lC",
    "B136 4:16x2 C - sA sD t / C G - sA I / W - lB lA sB / C b - lA sA / W lA u lB -",
    "B137 2:16x4+4:16x2 C sB G T H / W - sA sB lA / C - sA - u / C lS - sA lB",
    "B138 2:16x3+4:16x1 W lS lC lA G / W lA T lB sA / W sD H lA u",
    "B139 4:8x1 W lA sG sB - / C G lG u u / W lB - - - / W sD T u - / C - lA lB t",
    "B140 4:4x2 W sA T lA u / C G - lP sA / W - T - lB / W lS sG lG lA / W T sA - - / W lB sA lA lA",
    "B141 4:16x2+6:16 W b - G sS / W H lA - u / C sA lG - - / W u b lA u / C lA - lA - / W lA lA lA lB / C u u lC u",
    "B142 4:8x1 C b lA G sA / C lA sA - lA / C lA lP - - / W sA lA b - / W - b lS lB / W sA T sA lA / W - lA sB -",
    "B143 2:16x2+4:16x1 C - lA G b / C lA b H lA / C T lA sA lP / C lA u lA u / W - sA sA T / W - sD - - / W sA lA sA - / C - u - -",
    "B144 4:16x2+6:16 W - - lS G / W T lA H T / C sB lA sS lA / W - sB u - / W - - lA - / W T - b sB / C lB I u T / W - lA sA lA",
    "B145 4:4x3 W lA sA lA G / C - sD - lA / W - sA u lB / W lA - - lA / C T - lA sB / W b lA - -",
    "B146 4:4x1 W lB - u lA / C G sA - - / C lA - - sS / W - b - sB / C T sP - -",
    "B147 4:16x3 C sB lA lA - / W G sA lB sB / W u - - u / C sA lB b lA / C T - sA u / W b lA - -",
    "B148 4:8x1 W - G lA lB / W - sD lB sS / C lA - b - / W b sA b lA / C lB - lA lA / C T sD lR lB / W u - lA T / C lB lS u T",
    "B149 4:16x2+6:63 W sA - b G / C - sA - I / W H b lS lB",
    "B150 2:16x2+4:16x1 C sB lA sA G / C - H - - / W u - T - / C lA lS - lA / W lA sB lA lB / W I lB - lA / W sA lA sA sP",
    "B151 4:16x1 W G b T b / W T lC - I / C u lS b lA / W lB u sA u / W u - - - / C u - u - / W - b - - / C sB lA lS lG",
    "B152 4:4x2 C lA - b G / W lG sA lA - / C lA lS b - / C lB sA - - / W - lG sS sB / W lG t - lS / C - - lS -",
    "B153 2:16x4+4:16x2 W G lA - b / W - H b sB / W lA b lA lC / C b lB lR lR / W - sA sS - / C sA u - - / C - sA sA - / W sS lA - lA",
    "B154 4:16x2 C G lG sB u / W lA b lA b / W - - sA u",
    "B155 4:16x2 C - - lA G / C - u u - / C u - lA b / W - lA sA - / W lS u u sA / W lA sP sG sA / W sA b - t / W lA sA - lA",
    "B156 4:16x2+6:16 C G lA T - / W H sB b sA / W - b T - / C lA lB - lA",
    "B157 2:16x3+4:16x1 C - sD G - / W sA - H t / C lB lS sA - / W u lA lB u / W lA u lP -",
    "B158 4:16x2+6:16 W - sA G H / W lC - b sP / C sD - lS sS",
    "B159 4:8x2 C - lA sB lG / C G b - - / W t b sA - / C sA lA sA - / W - sP lP lA / C sA T I lA / C sD sA lB u / C sA - lA lS",
    "B160 4:8x1 C G b sB - / C lA lA lA T / W u sA - sA / W u lA - lA / C lA - - - / W - lC - lA / W T lD - - / W - u lG lA",
    "B161 4:16x2+6:16 C lA G u sA / W H lA u u / W - - - u / W lA u - b / C lG lA lA T / C lB - sA sA",
    "B162 4:16x2+6:16 C G lA lA u / W lB lA H - / C lA b - -",
    "B163 4:8x1 W lA lR G lC / W - lA sA - / W lA - b lA / W - lA sS sA / W lB - - lA",
    "B164 2:16x3+4:16x1 C T sA sB G / C sA lS lD lP / C sS H u - / W - u t u / C - lR lA - / W - b - -",
    "B165 4:4x2 W T u u G / C sA - - - / C u - lA lP / W T I lB sA / C - - T - / C lC t - sA",
    "B166 4:16x3 C sG sB G lC / W sA u - lA / W lA u - u / W - sA lA lA",
    "B167 4:4x3 C G b sA sB / C lB b lA - / W sA b - sA / W sS u u I",
    "B168 2:16x3+4:16x2 C lA G H - / W lB b T lA / W lB - sA -",
    "B169 2:16x3+4:16x1 W lA lG G u / W u - - H / W - T u -",
    "B170 4:16x3 W G lA lA - / W sA - sA - / W b - sA sB",
    "B171 4:4x2 W lA - T G / C - sD lA u / W lR lB sB sA / W sB - lB u / C u lA - -",
    "B172 2:16x2+4:16x1 W lA - T u / W G sA lA - / W - H - u",
    "B173 4:8x1 C b G - - / W - sP - sB / W sD sD sB lR",
    "B174 4:4x2 C - G - sB / C lA u b lB / C - sG - lA",
    "B175 4:8x3 C sA lA lA G / W lG u lA sA / W b - sA lA / C lA lR lC lP / W t - - b / C - lS lR - / C t lB lB b / W u lS - -",
    "B176 4:16x2+6:63 C - lB T - / C G - H sA / C sA - lA -",
    "B177 4:4x3 C lA sA lA G / C lA u sA - / C - u - - / C lB T - lA",
    "B178 4:8x2 C b sB sD b / W G - - sA / W - sA - T / W - lA - sB / C lA u sA lB / C lB I sA lA / W - sB sD lA",
    "B179 4:16x2+6:16 W lA G - H / W lD - I lA / C - lA - lC / W - u - sA / C u lA b - / W sA sP sA - / W - b lB - / W lA lA - lA",
    "B180 4:16x2+6:16 C G - lA sB / W sG lD H - / W sA lB b - / C lA lB lA u / W lA lA lB lC / C lB u sA lA",
    "B181 4:8x2 C - - lA G / C - sA sA - / W u lG sP t / C u - - lA / W b lB lG -",
    "B182 4:16x3 C b - sD G / C - - - - / C - lA - lA / C I T lB - / W T lA lA b / W lA lG u - / W b lB - lR / W T u lG sS",
    "B183 4:8x1 C - sA lC G / C lA lA - lA / W sA sB u sA / W sG sD lA b / W u b u sA / W lG - lB sA",
    "B184 2:16x2+4:16x2 C t T sA G / W sD H - t / W u lA lG - / W - sA sB - / C sP sA - lG / C u lB sB sD",
    "B185 2:16x4+4:16x2 C G - H sA / W sA - lA lB / C lA - - u / W lB b lP lA",
    "B186 4:16x2+6:16 W - G sA sA / W lB - lA H / C - - - sA / W sB b - lB / W b - u - / W T - - lS / W sA sA - -",
    "B187 4:16x2+6:63 W - lA lA G / W sS b H sA / C - lP - T / C lR - sB sB / C sG b lB u / C sA T - u / C lA lB lA sA",
    "B188 4:16x2+6:16 C lA G u H / W lA lG - T / W b u u lB / W u lP - u / W I lA sA lA / W - lA lD - / W - - lA -",
    "B189 4:4x2 W - T lB G / W lP sA u lA / W t lA - sG / W u u lP lA / C lA lA - lA / W b - u u / W b - sG u / C T lB u -",
    "B190 2:16x4+4:16x2 C sA - G sB / C - - - - / W H sB - - / C b lA u u / C sA u lS - / W lB sD sP -",
    "B191 4:4x3 W - - - - / W G lA lA lA / C lA - b lA / C lB lA b - / W sA u sB - / W sA lP sA lA / W - b lA lA / C - sA sD sB",
    "B192 2:16x2+4:16x1 C G sA - - / W T H u - / C lA - u lA / W - lG sA b / W lB lB lP sA / W lB T T t",
    "B193 4:16x1 W lA G - lA / W lB lB - lA / C u lG T sG / W lA - - lC / C - - - sB / W lA - T - / W sB lA I u / W b lC sA lA",
    "B194 4:16x2+6:63 W lG lA G I / W u - H sA / C - T - u / C - lR I - / W sA - u - / W - lS sA lA / C - sA T lS / W - - lB sA",
    "B195 4:4x3 W lA G T sA / W lA - - - / W u - lA lA / C - lA lA lA / W - u lB lA / C - u sA u",
    "B196 4:16x2+6:16 W G lA lA - / C lA - H u / W b - - sA",
    "B197 4:4x3 W - lA u - / W G - - lB / C lB u t sA / W sB u sB u / C sB b lG lR",
    "B198 4:16x2+6:16 W lB G H lA / C - lB - - / W sA b - lA / C - sA - sB / C b lB u -",
    "B199 4:8x3 W - sA G lA / W lD - lA - / C - lA T -",
    "B200 2:16x3+4:16x1 W G lA - lC / W - lA H - / W lA lB - T / C u b - lB",
    "B201 4:4x1 W lB G - - / C - T lA sA / W lA T b lA / W - b sA - / C - lA lC - / W - lP u lA",
    "B202 4:16x2 W lA lA G - / W lA b sA sB / C lA - sA sA / W lA - sB lA / W - sB - lA / C - b lA -",
    "B203 4:8x2 W b - - lA / W G lA sG b / W - - u -",
    "B204 4:16x2+6:16 C lB G u b / W sA sA H - / C lA - T sG",
    "B205 2:16x3+4:16x1 W - T lR u / C G - sA H / C sA b - -",
    "B206 4:16x2+6:63 W G - - H / C lA lA - - / W I T u lA / W - u lA sA / W sD sA - T / C sB sP - - / C u u t lA / C - - lA -",
    "B207 4:16x2 W - G lA lA / C sB - u - / W T b sA - / C - - sA - / W lA - lS -",
    "B208 2:16x4+4:16x2 W lA lB lA G / W lA lB H sD / W - - b - / C - u lB - / W T lB - - / W lA T u -",
    "B209 4:16x3 W sP - G - / C sA lB lA lG / C - - - - / W - - I sA / W lA lA u u",
    "B210 2:16x3+4:16x1 W G - - lA / C lA H T u / W lA - I lA / W lB - b u / W lB lA sS - / C sA lR - b / W u sA lA lA / W T - lA sB",
    "B211 4:16x1 W T b lA G / W lA lA - lA / W lA - - lD / W b u lA lD / C lA T - - / W sB sA lA lG / C lB lS lG lP / W lA sS u sA",
    "B212 4:8x3 W G I - T / C sA lA - - / C lA lA sA u / W lA b lA b / C lG sA lA lB / W - - sP lB / C u lA sB b / W u lG lA sA",
    "B213 4:8x1 C G - - - / C lA - lA - / W sA lS lA - / C lA lB - lA / W lB lS lA b / W - sB sA sG",
    "B214 4:16x2 W lC G b lA / C T lD lB sD / C T u - - / C lB u lR lA",
    "B215 4:4x1 W lA - b - / W G u - lB / W u b lA lA / C - - - lB",
    "B216 4:16x2+6:16 C sA G - lA / W - H - sD / W sA lA T lP / W lA T lG - / W - lA lA sB / W lD u sA - / W lA b - -",
    "B217 2:16x3+4:16x2 W - b sA G / W - lA lA - / C T H lA sP / C lA - lS -",
    "B218 4:16x2 W lA - G lA / C lA - - lG / C u - lS sB / W sB - - - / C sA sA sA - / C u - sA sS",
    "B219 4:16x1 C G lA u lA / W b u - lB / W sS lB lA u",
    "B220 2:16x3+4:16x2 C lA G - b / C - H lB - / C lR lB b - / C lA sA - sB / C b lA lB - / C b lB lR lP / C u - lB -",
    "B221 2:16x4+4:16x2 C - sB lB sD / W G sA sB - / W u b H - / W b lP u u",
    "B222 4:16x2+6:16 W T u lP - / C G u H sA / C sD I - - / W lB - lG lB / W T - - lA / W - lB - lA / C sB - b - / W T - sA -",
    "B223 4:16x2+6:63 W b - G lA / C H lG lA T / W lR lD - lA",
    "B224 2:16x3+4:16x2 C G - - sB / W - H lA - / W - lA t lG / C lA lA sA lA",
    "B225 4:16x2+6:63 C lA sA G sA / W - sA lA H / W lP b - T / C - I sA lA / W lA T - sA / C lB u - lA / W - - lA u / C - lG - lA",
    "B226 4:16x2+6:16 W - lC lB u / C G u - H / C - lA T u / W u sB lC - / W lA sA lS sA / W t - - lG / W sA b u - / C - - - -",
    "B227 4:8x3 C sA lB G lA / W lA sB - - / W lA - T lG / W b - - sA / W lA u lA sA",
    "B228 4:16x2+6:16 C sA - G lA / W sB H - - / C T lA sA lA / W u lA - sG / W sA u sP T / W - - - sB",
    "B229 2:16x2+4:16x2 W G H b sA / C - - - lA / W u - lB - / C sA lA b lA / C lA T t - / W - sB lA u / W lA sA lA sB / W b - sB u",
    "B230 4:16x2+6:16 C - sA lA G / C lB t H lB / W u - lA - / C lA - lA sA",
    "B231 4:16x1 C - sA G lS / W T lB sP sB / W lA - lB b / W - - lA lB / W sB T - lB",
    "B232 4:4x3 C G - lB lA / W sP T - - / C u b lA lD / W - - u - / W b T - b / W - sG sB - / W - u - -",
    "B233 4:4x2 C G - - lB / W I T lA sP / W sG sA - - / W b lG - - / W sA lA lR - / W lA lB - - / W T sA lA lB",
    "B234 4:16x3 W lA G - lA / W - t lB - / C sA - - sB / C lS sB - lB",
    "B235 2:16x3+4:16x1 W - - b G / C H sB lA sA / W lG lA u - / W - sB sB T / W - sD lA u",
    "B236 4:8x2 C lA G lD u / C lA u sB I / W lD b lG lA / W sB T u - / W b u - lB / C sB lA sD -",
    "B237 2:16x3+4:16x2 W I - sB - / C G H sA lA / W t - lA -",
    "B238 4:16x2+6:63 W lA lA u G / C H - lA - / C - lG sB lS / W lA - b u / C lD I u lP / W sB - T u / C u sB sA -",
    "B239 2:16x2+4:16x1 C sA lA G sD / C u lA lA H / C b sA - T / W sA b lB - / C lA lA lA lB / C sB lA T lS / C I T u lA / W lB sB lA -",
    "B240 4:16x2+6:16 W - G H lA / W lA sA lC - / W lA lA I sG / C u - - sB / C lB sA T lA / W lG b - - / C - b - -",
    "B241 4:8x1 C - sA G - / C - lA lC sD / W lA - lA T / W t u u t",
    "B242 2:16x2+4:16x2 W T G - u / W b lA - H / W lA - lD T / C sA t t T / W lS - - lA / W - sB T u",
    "B243 4:4x2 W b G b lA / W - - - b / C sA lB b lA / W sA lA lC - / C - sA sA u / C - - b u / W sG - lA lB",
    "B244 2:16x2+4:16x1 C G lA - u / C - H sA - / C sA - lB sA / C sA - lR lA / C T b lR sA",
    "B245 4:8x3 C G - - T / W sA lB sA T / C u sD - lB / C lA lA lA lD / W sA sA - sA / W lA lA lG u",
    "B246 2:16x4+4:16x1 C lA G - H / W lA - lA lA / W lA lC - -",
    "B247 2:16x2+4:16x1 C t sB G - / C lA - - b / W H T u - / C b lA lB sA / W lA - u lB / W T u sA -",
    "B248 4:16x2+6:16 W b lA b G / W T lA H - / W sA u I u / W - sA lA b / W lA u T -",
    "B249 4:16x2+6:16 W - lA - lA / C G H sB lA / W lB b - lS",
    "B250 4:8x1 W G lA - sG / W sP T u sA / W lA lB - lB",
    "B251 2:16x4+4:16x1 C - lD - G / C - - H lB / W sB - lA u / C b - sB lB",
    "B252 4:4x2 C - sA - G / W lA T lB lB / W lA lA - u / C sA sA - - / W lC - u -",
    "B253 4:16x2+6:16 W lA lA G H / C sA t b - / C sA sA lA lA / C sB - lA - / W - - T T",
    "B254 4:16x2+6:16 C T sA lA lA / W G H lA - / C lA lA sS u / W - - - lB / C lS u u -",
    "B255 4:4x2 W sP lA u G / C lA T - - / C u lB - lG",
    "B256 4:16x2+6:16 W sB G I H / C u - lG T / W lA lG sA - / W lB u lP T / W lB - u - / W lA lB - lG / W - u sA lB / C lS - u -",
    "B257 2:16x2+4:16x1 C lB G - u / C H sA - - / C - u I lA / C sA sA sA -",
    "B258 2:16x2+4:16x1 C I t sP G / C - - sA lB / W H u lR lC / C sA T sA - / W lA sP - - / C lD lS lA - / C b T - u / C sA T sD sD",
    "B259 4:8x3 C lA lA lA lB / C G - t sA / C - T u lA",
    "B260 4:16x2 C G sG sA lS / C lS - lA lA / C I - T sB / W - sA lA u",
    "B261 4:4x3 C lA lA u sA / W G - - b / W - - u b / W u - - sP / C - lS lA sP / C sS - sS lA",
    "B262 4:4x2 C lB - lA G / W lG b sP sA / W - lA sP lG / W lA lA - lA / W sP sS lG b / C lG lA lA lC",
    "B263 4:16x2+6:63 W - sA - G / W lB H lP u / W lB lB - sA / C b sB sB - / C u lA lA lA",
    "B264 4:4x3 W sA lB lB - / W G - lC u / C b - - sA / W - lB sA u / C sG - - sG / W - lA - u",
    "B265 4:16x1 W lA b lA - / C G - u lA / C u lA - lG",
    "B266 4:4x2 W lB G - b / W lB lG - sB / W sB - - - / W - - t T / W lG u lA lB / W - u lA sD / W - - - lA / W lA sB sP lR",
    "B267 4:4x2 C G lB lA - / W - - sA - / C sP lA lB lA / W - sA lA - / W sA u lA sA / C - lR u sG",
    "B268 4:16x1 W G sB lB u / C T lA lB - / W t u b - / W lA - lA u",
    "B269 2:16x3+4:16x1 C lA t sD G / C - lA H sA / C T lA u - / C sB lA lP lA / W t u u -",
    "B270 4:16x2+6:63 C - lB b G / C lA H lC u / W b lB lA - / W sA lB I -",
    "B271 4:16x2+6:63 W G lA lB lA / W lG H - sA / C lA lA lB lA",
    "B272 4:16x2+6:63 W - G sA T / W lG lA - H / W - sA u - / W - - T sA / C - lB lA lA / C lA lB - u",
    "B273 4:16x1 W sA lA lC G / W lA b lA - / C - lB lA u / C sA u b lG / W lA I u b / C - lA - - / C lD u - - / W sA - u lG",
    "B274 2:16x3+4:16x2 W G - - lB / W sB H lB lA / C - - lA sA / C T - lA sS / W - - sA b / C - sA sB lA",
    "B275 4:16x1 C sA sG G - / W lB - lA sA / W sA lA - sS / C lA sA u - / C - - sA - / C lB T - lA / W - u sS lA / W lB - lA -",
    "B276 4:4x1 W - T G - / C lB b lA b / W u T - lD / C sP lA u b / W lG - lA sS / C - b lA sB / W lA u - - / W u lA - -",
    "B277 4:8x3 W - G lA b / C - T - lA / C b lA - sA",
    "B278 2:16x3+4:16x2 C sA lA G sD / C lA H - - / C sA sA lD sA",
    "B279 2:16x3+4:16x1 C lA sA - G / W u sA - sA / W sA H - - / W lA lR t sA / C lD - lA sA / W u lP lA -",
    "B280 4:16x2+6:16 C G b t sA / W - H lB lA / C lA - - sB / C sA u u u / W lG lA sA - / C lA sA sA - / C lA sB lA - / C lA - - lA",
    "B281 4:16x2+6:63 W G sA - - / W - H - - / C lS - - sA / W lP lA - - / C u - lA lA / W lC lA u b / W - sA - lA / C - sA lA -",
    "B282 2:16x3+4:16x1 W sA G - H / W - lB lG sS / C T - u sD / C - - lA - / W u sA - - / C sB lA - t / C u lA u sP",
    "B283 2:16x3+4:16x2 W lA lB G lA / C - b - H / W lA sA - - / C lA I sA b / W - - u sA / W b u u -",
    "B284 4:4x3 W G - b sG / W lA sA sA u / C - lB - sA / W lG sG - - / W - - lB lA",
    "B285 2:16x3+4:16x1 C lA t - - / W G lB sA sA / C lB t H sB",
    "B286 4:16x2+6:16 W G lA lB lA / C lB H u - / W - - - lA / W - lD lB - / C - lA - b / W - - lB sA / W - - lA lA / W lA lA T sB",
    "B287 4:16x2 C - - G lA / C u lA - sA / C sA lA sA lA / W lP - lC - / W lA lA - T / W - lB lA - / W - sB b - / C lA lA lR -",
    "B288 4:16x2+6:16 C - G sP lA / W lA lA - H / W lA - lD lC / W - T lB lA / W lA sA - lR / W - T lB - / C - b - -",
    "B289 4:16x1 W - lG T - / W G lA T sB / W lB - lA - / W lA sP b u / W u lG - - / W - u T -",
    "B290 4:4x1 C G - sB lG / W - lR lA lB / C lA lA u b / C u lB - - / C lB lA lC - / W lA - - sB / W sA lA sA sA",
    "B291 4:4x1 W b G lB lA / W T b - - / W lS lG u - / W sB u - sB / W u - - lA / C sA u sA b / W lS b lA - / W lA lB u -",
    "B292 2:16x4+4:16x2 W lA u lA G / C u - T H / W b T lS sB / W sA - lD lA / W u lA lA sB / W lD sA lA t",
    "B293 4:4x2 W - lS lB G / W lA b - b / W u sA lA -",
    "B294 4:8x3 W G sS sA - / W lA T u - / C b - lA lA / C - lA lB sB / W sG lA u sB",
    "B295 4:8x1 W lB lA - lB / C G lA u lA / W lA u lP -",
    "B296 4:16x2+6:63 C - sS lP b / W G lS u sA / W H sA sB - / C - lA - lP / W t - - - / W lA b lA lB / C - lA b - / W u u u -",
    "B297 4:16x1 W lB u - G / W sB - - - / W - b - - / C - - u sB / W lA sB lB - / C - b lA sA / W b u sA - / C sD lA sA -",
    "B298 4:16x2+6:16 W lA sA G H / C - sA lG lA / W lA - - -",
    "B299 2:16x4+4:16x2 W lA G - b / W - u - H / W lB sA - u / C lB - sB lA / W - - lA lB / W lA - sB -",
    "B300 4:16x3 W lB G - lA / C lA lA u - / C T lB lS sA / C u - sA lA",
    "B301 4:16x2 W lB u lB - / C G u - sB / C - lA sB lA / W u sA - lB / W sA - sA - / W sA - - - / W - sA lG sA / W sB u - -",
    "B302 4:16x3 C - sA sD sA / W G lS lB lA / C u - T - / C u lA lA b / C lA sA lA lA / W t - b - / W sA T b - / W lA b - u",
    "B303 4:4x3 C lA lA lA - / W G sP sA b / W sA lA sA lA",
    "B304 4:16x1 C sB lA G lB / W I lA T lA / W lA b lA t / C b T - sB",
    "B305 4:4x3 W - - lA T / W G - - - / W lB lA - sG / C - u t sA / W lB lA - lA",
    "B306 4:16x2+6:16 W lA G H sD / C - - - - / W u b sA b / C - T lA u / W u lA - sB / W sA T u -",
    "B307 4:4x1 W lA sP sS - / W G - - lA / W u lD sD lS / W - u sA sA / W - lA - - / W lP sP - lG",
    "B308 4:8x1 W lR G b - / W lG lC sP lA / C u lB - t / W b - u lB / W - b - sS / C lA b sA lA / W - sB - sB / W - lG lA lA",
    "B309 4:8x1 W G - lD - / W lB u - sS / C - u lB - / C T sB - b / W - sA - t / C lA lB - - / W sA sG lC u",
    "B310 4:4x3 W lA sA - G / W sP lC - b / W u sA lA lB",
    "B311 2:16x3+4:16x1 W b G lA - / W H lB lB - / W T lA b - / C - - lA lA / W b sB T - / W b lS t b / W - lA - -",
    "B312 4:4x1 C t lG G - / W - sA T b / W - sA - - / W - lA T lB / W sA - u - / W lA sB lP -",
    "B313 4:8x2 W lA - sG G / C b lA b lA / W lA sB - lB / W t sB lA sA / W u T lA lA / C sA lS - - / W - b sB b / W sB sS - -",
    "B314 2:16x2+4:16x2 W - sP G lA / W lG - H T / C sB sB - u / W sA - b - / W t - T - / W - b - lA",
    "B315 4:4x3 W G sG b lA / W lD lC lA lA / W lA sA - lS / W sA sP t u / W lG sB - sP / C lA lB - -",
    "B316 4:16x1 W lA - G lA / W lR lA - - / C lA lS sA lC / W lR u - u / C t sB lA sA",
    "B317 4:16x1 W G lA b sD / C b T lA T / W t lS b lA / W sA - b lC / W u I - lA / W sB lB lC - / W - u sG lA",
    "B318 4:8x2 W b G lS sA / C lB - - lP / W - lC sA lA / C T - lA t / W - lA sA sG",
    "B319 4:4x3 W - - G sA / W lA lA sG u / W lS - - - / W - sB sA lB",
    "B320 4:4x2 W G lA t lB / C lB lS - I / C - lA sA -",
    "B321 4:16x2+6:16 W lA sP - b / C G sA u - / W lB H - - / C - - - T / C lB u - lA",
    "B322 4:16x1 W G lA T sG / W lP I - lA / W u b lB lG / W u lA - sA / C lA b u sA",
    "B323 2:16x3+4:16x1 W - - lA lB / C G - - - / W H lA sA lB / W lS lP u -",
    "B324 2:16x2+4:16x1 C G - - sA / W lA sA H sA / W - lG - - / W - lA u lA / C - u - -",
    "B325 4:4x1 C lR G lS - / W T - - sB / W - sD - lB / W lA - sA lB",
    "B326 4:16x3 W lA G u lA / W lB u lA sA / W sB sB sA sA / C sA - t lA",
    "B327 4:4x2 C - - lA lA / W G lB lA u / W sA - - sA",
    "B328 4:4x3 W lB lA G - / W lA b lA lA / C t - lA T / W lA sD lA lA / C u T - lB / W lS u - sP / W lA u - u",
    "B329 2:16x3+4:16x1 W G H - lB / W b - lG lR / W sA sS - lB / W - sB - lA / W sA - - - / W - u lA T / W - u lA lA / C - lB sP lA",
    "B330 4:16x2+6:16 W - sA G - / C - lA lB H / W sB - lA sD / W sG lD lA lB / W - lS lA sA / W - lA sA - / W u u sA lA",
    "B331 4:16x2+6:63 W G b H - / W - lS - sB / C lS lS sP lA / C lA sA lA - / C u lR lG lA",
    "B332 4:16x3 W G - - lR / W - u u u / W lB b - - / W - - lA - / W sA u lP - / W T - - lA",
    "B333 4:16x2+6:16 W lA G - lA / W H - lA sA / W sA lA u - / W - t b T / W lB sP - lA",
    "B334 4:16x2 C lD - - lP / C G - lA lA / W lA sA sA u",
    "B335 4:4x1 C lA - G - / W u - T T / W - sA lB lR / C u - - lA",
    "B336 2:16x4+4:16x2 W G H - T / W t lA sP lS / C - b lA u / W lD t lA lA / W lG lC - - / C t - lA sA",
    "B337 4:16x2 W - - lG G / W u lA lB u / C - sA u sA / W - sA lB - / C T - - - / C sA - - -",
    "B338 4:4x2 W - - G sD / W - sB - - / C - lA u sA",
    "B339 2:16x3+4:16x2 W - sA lA G / W lA H b lA / C - u - -",
    "B340 4:16x2+6:63 C lR sB - G / W sA - u lA / C sG H lA -",
    "B341 4:4x3 C lA u - G / C b - lA - / W - lA lB lB / W u sP - lA / C u b - sA / W t u - -",
    "B342 4:16x2+6:16 C lB - G u / C sB lB lG lA / W H - lB lS / W lP u - sA / W lA sB sG lB / C T T lB lR / W sB u lA lB",
    "B343 4:4x3 W - G T - / C sB - u t / W sA lS lA - / W - sA sP lA / W - lA - -",
    "B344 4:4x1 W lA G lA lA / W lA - - b / W - sA sA u / W I b lR - / C u lA b sA / C - lD T lS / W lA - b - / W b - - u",
    "B345 4:16x2+6:16 W b lG G sS / C sB H - - / C sA lA b t / C - u lA lA / W lR - lA - / W T u sA lB / W b - - lA",
    "B346 4:8x1 W - G lA - / W - - u u / W - b - - / C sA lR lP b / W - lA sA u / C u - sB sA / C u t u lA",
    "B347 4:16x2+6:16 W - sB - lA / W G - u H / C T sS - T / C lG lA lC lA / W lB b - T / W - lS lG sB",
    "B348 2:16x4+4:16x1 C G H sP lB / C - lA lR - / W - lP lA sA / W lB - - sD / W - lP - u",
    "B349 4:16x2+6:16 C b sP sS G / W sA lA u sA / W lG H lA lR / W lA sG I lA",
    "B350 4:4x2 C - lB G - / W lB b - lA / W lA - u -",
    "B351 2:16x2+4:16x1 W lA T lA G / W sA - lA u / W H lG - lR / C lB u sB -",
    "B352 2:16x4+4:16x1 C - lR G sB / W lA H lA I / W sB lA lS lB / C T sS sA - / W T lB u lB / W sA - lA -",
    "B353 4:16x2 C lA T G - / W lB lP lP lB / C - sA u sA / W u t u lA / W sS sP sB -",
    "B354 4:4x1 W I sD - G / W lB T sA T / C - - b lS / W - lB lG sA / W u lA lA lB / W sA - sB lD / W - - b - / C sS T u lA",
    "B355 4:16x1 C sA G lA - / C lA lB sS lA / W - b u sA / W - u lA T / C T sB lA lA / C b - lS lA / C sA b lA - / W I - T lA",
    "B356 4:16x1 W lA G - lA / W b sA - sB / C lB lA - - / C - lA - lA / W lS lP sB - / W sB - lD - / W - - sP lB",
    "B357 2:16x3+4:16x2 W G lA b - / W H lA lA lA / W lS sP T lG",
    "B358 4:4x3 C lC - - - / W G sA sP lG / C lC sA sA lS / W sB - lB sA",
    "B359 4:4x3 C lA b - - / C G I lA lA / C lG lA lB sA / C lA lA u lA",
    "B360 2:16x2+4:16x1 C - lC - G / C b sB sA lB / C H - lA lB / W - - T - / C sB u lP lA / W - - lA u / W u - - sA / C u - - lA",
    "B361 2:16x3+4:16x1 W - - T G / W sA lA T T / C H u sD lA / W lA lR lS sB / C - T - I / W - sA - t / W sP lA sA -",
    "B362 4:8x2 C - G - - / C lA T - lA / W - lA lA lB",
    "B363 4:16x2+6:63 W lB lA sB G / C H sA - sB / W - - lG lS",
    "B364 4:8x2 W b - - lP / W G - lA - / C lR sB - sP / W lA - - lA / W - sG lA lG / W b - - -",
    "B365 2:16x3+4:16x2 W G t H lG / W sB - b - / W u lG - u / W u - t b / W lA t b lS / W lB b u sA",
    "B366 4:4x3 C lB lA - lC / W G sA lB sP / W lA t lG lB / W u lA lA sA / C u u - lR / W u b sB lS / W - - lR T",
    "B367 2:16x3+4:16x1 W G lA lA - / C H - lS lB / W sB - lG b / C lB u - u / W sA sA sB lA / C lA sA lA lA / C - sA lD I / W lA - lB lG",
    "B368 4:16x2+6:16 C - T sG b / C G - - lP / W - H - u / C - sA lD lG / W sA sB u lA / W lA sB T sB",
    "B369 4:16x2 W G lA u - / W b - lA sA / C u - lA lG / W - lA sB sA / W u lA - b / W lS - lS b / W lA - - lA",
    "B370 4:8x3 W - lA lS - / W G - T - / C sA - - - / W lC sB b sA / W - - sB lB / W - sB lA lP / W - - u - / W - b - -",
    "B371 4:8x2 C lA I lA sD / C G b lB - / W b - - - / C u b sB lB / C - sA lA u",
    "B372 4:4x3 W G sB lA - / W sB b - lB / W - lD lA - / C lA - sB sA / W - lA lA lG / W lB lA - lA / W lA - - lA",
    "B373 2:16x3+4:16x1 W - lA lB - / W G - I H / C lP sS - sA / C sA - sP lA / W u - lA lP / W lC - - lA / W - sA - lA",
    "B374 2:16x2+4:16x2 W sB lA sA - / C G - - lA / W lA H - T / W lB lA lA lB",
    "B375 4:16x2+6:63 C sA lA G u / C H - b lR / W lG lC lA -",
    "B376 4:16x3 C sB G lA - / W u lC - lA / C lB u u - / W - u lA lA / W u - - - / W sB u - lA",
    "B377 2:16x3+4:16x1 W lA - G H / C - sA - - / W - sB - lC",
    "B378 4:16x1 W lA G lA u / C lB I u lA / W u lA sA - / C u - lD b / W lB - u - / W sA u lA sA / W u lA sA lA",
    "B379 4:4x2 C G I - - / W sA - - lB / W - lA I u / C sA lA lC T / W sA u u -",
    "B380 4:16x3 W sA - lA b / C G - - sA / W lR b - u / W u lA - u / W - b lA lB",
    "B381 4:8x3 C sA lA sA G / W - lA sB lG / W - - - u",
    "B382 4:8x1 W - lA G lS / C lA - lA - / W u b u lC / C sA - b - / W b lA lC lA",
    "B383 4:8x2 W lA - G - / W sA lA - lB / W lA lA - lA",
    "B384 2:16x4+4:16x2 C lA G lB - / W lS lD H u / W lA lA T sA / W T - T lD / W u t u sA / C - lB - lC / W - - u sA",
    "B385 4:8x2 C lB u G lA / W sA I sA - / W - b - lC / W - b lA sD / C - sP lG lB / W sB lS - - / W lG - u u / W - u u -",
    "B386 4:8x1 W G T lG lA / W u b T lS / C lA - u - / W - lA - lA / W - u - lA / W lB b sB u / C sA u sA -",
    "B387 4:8x2 W lA t b G / C - sA sS lB / W b lA - lS / C - t b sA / C sD b lA lA / W sB - lS -",
    "B388 4:16x2+6:16 W - lS lA t / W G - - lP / W - lA H -",
    "B389 2:16x2+4:16x2 W - G H lA / W - lA - t / W sP - - - / W - - u sA / W lA sA - - / C - T lA lA / W lB - sA -",
    "B390 4:16x2+6:16 W sA lA lS G / W - lB sA lB / W T H lB - / C sA lA u lA / C - - lA b / W - sG - - / W lA lR - lA / W lA - - lA",
    "B391 4:16x3 W G lS u - / C - lG lB u / W - - sA sD / W lR - lS sA",
    "B392 4:4x3 W sB G lG sA / W lA lP lA - / W u u T - / W - T lA lB / C lA T lB sP",
    "B393 2:16x3+4:16x1 C b - b G / W H lS u b / W lA - lA - / W lG lB - - / W b lB sA u",
    "B394 4:4x3 C lA lS G - / C - b lA lA / W lB lA sA lA / W lG lA - sA",
    "B395 4:16x1 W lA sB G sA / W - - - sA / W lA lA sP sA / C lA sA lA lA / C lA sA t lA / C sB - lB - / W lA - sA -",
    "B396 4:16x3 C lA - lC G / C lA u sG lA / W lR lA b sB / W sA u lA lB / W lB lS - b / C sS lA lA lP / W - lD lA sB",
    "B397 4:4x2 W lC b - I / W G lA u b / W lR - sA sA / C u - lA T / W lB u - lB / W lB lA - - / W - lS sB - / W - u lA T",
    "B398 2:16x2+4:16x2 W lA lB - lA / C G - - - / W H - - lS",
    "B399 4:16x2+6:63 W b lA - b / W G lP - - / W b H - sA / C lC u - lA / W sA - sA sA",
    "B400 2:16x3+4:16x1 W lA u lA G / C H lB - lB / W u lC - - / W sA lB - - / C sA u lA - / C sA - - lG / C u sB - -",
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
    printf("\nbus/bus-freshspu\n");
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
    printf("\nbus/bus-freshspu: Done.\n");
    for (;;) VSync(0);
}
