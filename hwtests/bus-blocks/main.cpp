/*
 * bus/bus-blocks - 500 random blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. The judge of a set of rules for how everything shares main RAM: blocks nobody has seen, drawn by experiments/bus-model/blocks/draw.js from the seed text "9dfd5dffb987ed856df487f7f44e981cae88c99e", weighted by what games do.
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> @<Timer 2's low byte at the first reading of the run that is printed> [STUCK: a channel never ended and was stopped; the row does not count]
 *   CAL before / middle / behind: eight cold lines of no-ops without a DMA, each of 256 runs as <low byte>:<first closing read>. The refresh comes every 256 cycles and Timer 2 wraps at 65,536, so the byte stands still against it as long as the program runs; from one start to the next it does not.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-blocks --quiet=6000`.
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
    "B001 2l:3x9 C lA b - G / W lD - sA u / C u - t sD / W lA - - lA",
    "B002 2l:7x1 W lB sA - G / C - sA - - / W b lA - -",
    "B003 2l:2x12 W sA lA G sA / W u b - sB / W lB lA - u / W lA T T sS",
    "B004 4:8x2 W - G lB sG / W - lA - lR / W lA lD b T / W - - b lA / C b - lG - / C u lG T u / C - sA - - / W - - lA u",
    "B005 2:16x3 W G sA t - / W lA lB sA - / C lG sA lA - / W lA lB - sB / C lA u lA sP / W b - lB sB / W lD - - u / W - u u sA",
    "B006 2c:3,0,16 W - b - - / W G lB - b / C lB - sS - / W lB u - t / W b - lA sD / C lB lA - -",
    "B007 - W lB u T u / W lA - sG sA / W T - - sD",
    "B008 2l:3x5 C G - lA - / W - lG lA b / W - sA lA - / W u lA - sD / W b - b - / C sP sA sA - / W - b - lA",
    "B009 1:32x1 W lA - - - / W G lG lS sA / C b u - sB",
    "B010 2l:5x1 W - - G lB / C lA lB b lD / W sB I u lA / W - sA lB lG / C lA lA - - / W - lA T lG",
    "B011 1:32x1 W G lA t - / C I lA sA lS / W - u - -",
    "B012 2l:6x1 C - - lA - / W G - T lB / C lA lA lS - / W u sA u sA",
    "B013 - W b - - - / C sA lA T - / C sA u sA sA / W - - b lA / W - lA lD sA / W b sP lB lA / C u sA lA -",
    "B014 2:16x2+1:32x1 W lB u - G / W u lA H lS / W lR - - sB / W lA - lB lA",
    "B015 2:16x3+1:32x1 W T G - H / W T u sS sA / W sB - sA - / W lG - - - / C lB - u sB / W sA lA - lA / W T T - -",
    "B016 - C - - - b / W sA lA lD sG / C lA - u - / W sP lA lB lA",
    "B017 2l:5x4 W - G lA - / W - lS lA lB / W u sA sB lB / W T sS T - / C lA sA lB sB",
    "B018 2:16x4 W lR lG G lA / W - - - lB / W - lA b - / W u - - -",
    "B019 - C lA - - lA / W - - - b / W sA lR sA sA / W sA - lB - / C T lA lB sA / C u - T lS / W lR - b sB / W lA lB lG u",
    "B020 1:32x1 W G b lA lD / W sB lA - t / W lA lG lA sG / C - - - T / W lA lC lR sP / W lR - T sA",
    "B021 2c:3,6,32 W lA sB - lB / W G lA - sA / W sA - lB u / W - - - sB / C sD - - T / W lA - b - / W sP lA sA lR / C sA sS - T",
    "B022 2:16x4+0:32x1 C - G t sA / C lB H u T / C - - - sA / C - - lA - / C b T - u",
    "B023 - C - - sP - / C - T sA sA / C sB lG lA lA / C sA - lA -",
    "B024 2l:8x12 C lA lD - G / C lG - - lA / C lD lB lB sA / W lA sA lB lG / W lG lA - lA / W u lA sB lS / W lS lB b t / W lA b - lS",
    "B025 4:16x1 W I b sA u / C G u lA lD / W sA - b lB / C u - - - / W - lS - - / W T - - lA",
    "B026 - W T - u - / W lA - - sA / W lA T lA T / W - - - lA / C lB lA sA T / C sB u lS -",
    "B027 0:32x1+1:32x1 W G lG - b / W H sA lA lA / C sS t sA u / C - I lA sS / W b - sA lA",
    "B028 2:4x3 W - t lA G / W - u sA b / W u - b lA / W u - lP u / C lA lA lB sA / W lB lA sB lA / W lB sA - -",
    "B029 - W - sA lC lB / W - lS - u / C u lA - lA",
    "B030 2:16x2+4:16x1 C T lB G lS / W - b - - / W H - sB lA / C sS lB lB - / W sB lB lB lG",
    "B031 4:4x1 W lB - - G / W sA - - - / W T lA lA t / W lR sA sA t / C u u sB lA / C u - - - / W lD T b u / C u T - -",
    "B032 0:32x1 W - lA G T / W lA lB sB u / W sA - lB b / C lG lA I b / W - lA - - / W u b sA u / C - - lA I / W sA sA - lA",
    "B033 4:8x1 W - sA lA lC / C G - sB lA / C lA - - lA / C lB b t u / W u lB lA lA / W lA - - lB / C - sA lA sS / C lS t sS lC",
    "B034 0:32x1 C b G - lA / W - b - b / C - t b - / W sS sB lC - / W - - u -",
    "B035 6:200 C G - sB - / W - lA sD - / W lG u - lB / W b u lA - / C lA lP lP T / W b lB sA sA",
    "B036 - C lA u sB - / C lB - u T / W sA lB - - / W b lA - lG / W - - - lB / W b T b lA / C sA - - sP",
    "B037 0:32x1 W lA - sA G / W u T u u / C - lS sP lB / W - b lA - / W - sA lB sB / W u - t t",
    "B038 2l:4x9 W lS G T - / C lD sB - lA / C T lA b lA / W sP - - I / C - lA - lA",
    "B039 0:32x1+1:32x1 C G b sB lP / W H - sB u / W sB lA lB lS / W - - b lP / W u sG lA lA / C - sA sP - / C - - - T / C sA u u sA",
    "B040 4:8x3 W lB lS - G / W - - - sA / W sA - sA lA",
    "B041 - W lB b lD b / C sA sA sA lB / W - - lR lA / C - lA T u / W - I sB I / W - sS - u / C lB sS u - / C sA lG lB -",
    "B042 - W sA T - - / W - sB lG lR / C sA lA lA - / W - sP sG - / W - lC lD lS / W sB - - sA",
    "B043 0:32x1+1:32x1 W lB - G lA / C T H lA lC / W sA lD lS sA / W T lA T - / C - lA - lS",
    "B044 2:16x4+1:32x1 W lA lA u - / W G - H lA / W b lA sB - / W lB T lA lA / W - lA lA - / W - u - - / W - lS u u / W lA u sS sA",
    "B045 2l:2x4+6:63 W lA t - - / W G b sD - / W lA - H u / W sA lR lS u / C lS lA lA sA / W - - - lA / W b lA u sA / W sA lA - lA",
    "B046 4:16x3 W lA u lC G / C - - b lA / W sA - sA - / W lB lB - T / C - I sD - / C - sA lA u / W - u - - / W u lA sB lB",
    "B047 0:32x1+1:32x1 C - - t sB / W G lB H lA / W b lB lB lA / C u lS T b / C T lB sA sA / W lA T - - / W u lA u lR / W lB - u -",
    "B048 2:4x1 C - lA G - / W - sA - lB / C b - - sD / C u b T - / W lA lA lA - / W sS b - -",
    "B049 - W lG b lA lB / W lA sA - - / W - - - - / W lA - - lB / C lA lS lA lB / C lB lR lB lB",
    "B050 1:32x1+0:32x1 C lA lA lG G / C lA sA lA H / W - lA lB lP / W lS T lB u / C sA - - - / W - lC b t / W - - I u / C lA u - sB",
    "B051 2:16x2 W - b t G / W lD - - lA / C lG lB lB sB / W - u - T / W u lA - lB",
    "B052 2:16x2+1:32x1 W G H - - / C lB T - - / C u u sB - / W lA lA - T / W u lB - -",
    "B053 0:32x1 C sA b - G / C sP b - T / W - lA u sA / W sA lS lA u",
    "B054 2l:7x5 C - G lA - / W b - lA - / C - lS - sA / C sA b u - / W sA - I lA / C lA u sA - / W - - sB sA / C b sA lP -",
    "B055 1:32x1 C - G lA b / W - T - sG / C - - t t / C - - lR lA / W lA sB sS sA / W t lS sA sA / W lA - - - / W - b u lB",
    "B056 0:32x1 C lA - sA G / W b - lA sA / W - lA b lS / W - lS lA lA / W - - - lG / W - - sB sA / W u lG sA lA / W sA b - lA",
    "B057 1:32x1+0:32x1 C G - H lS / C - - - - / W - sA - -",
    "B058 2l:1x1 C lB t - G / C lA lA T lA / C T T lA - / W - - sA sA / C - sA - - / C t sA I lA",
    "B059 2:16x4 C G - lA lD / W - - - u / C sA lB lA sA / W lG - sB lB / W - sB sA sP / W lB - - sD",
    "B060 2:16x2+0:32x1 C lA - sA lB / W G lP - - / C lA H lA lA / C - lA u - / C - - lP b / W lB u - u / W lA - sS lA / W lA - lA lC",
    "B061 2b:200 W G lB lA sA / C b lG u - / C - - lA lG / W u u u lR / C b - u lS",
    "B062 2:8x1 W G lA - - / C I sA - lA / C lA lA - lA",
    "B063 0:32x1+1:32x1 C - lG lB - / C G - lB u / W H u - u / C u sG lP I / C - b sA lA / C u b - - / W T lA sA u / W sB sP lD lA",
    "B064 0:32x1 C b sA b - / W G lA lB T / W - lA - - / W lA - sA u / W sB u - - / C t - - u / W u - lB -",
    "B065 - C lA - lA - / W lB sB lA lA / C lD b - lA / C b T sD u / W b - lA sA / W - lA sP - / W - u sB - / C - lA t sP",
    "B066 2:16x3+4:16x2 W - T - G / C lC lA b - / W H lB T lA / W lG u u -",
    "B067 4:8x2 W - lA G u / W - b u b / W T lA lA lA / C u T - sG / W T lA lA lB / W u b - lA / W lB sA lA lA",
    "B068 4:16x2 C lA lB G u / W lR lA lA b / W I t u - / W - - u lB / W sP t sA lA",
    "B069 2l:6x4 W G - - - / W lA b sD sB / C sA I lA sS / W sB lR lA -",
    "B070 2:4x1 W - G - - / C lA - T sB / C sA b - lS / W lS sA - u / W - lB - - / C sA - sB - / C sB lA - - / W - lA lB sA",
    "B071 2l:5x4 W G lB - - / W b lB - b / W sA sA lP -",
    "B072 - C - lA T T / C u - lC lB / W u lA sB - / W lP - u lA / W - sA - lA / W lA - lA lB / C - b T lB / W - lA u -",
    "B073 0:32x1+1:32x1 C G - lB u / C u H u - / W lB u - -",
    "B074 2l:3x1 W G lB - lB / C - - lA u / W - T - -",
    "B075 6:32 W lA sB lB - / C G - - - / C sB - - lD / W T b lA lA / W sA lA lB lA",
    "B076 6:63 W - lA G lA / W sA lB lA - / W u - lA sB / W sB lB - T / C sA - t lA / W sA T lS lB / W T lA - sA / W lB - - u",
    "B077 2b:100 W I sB - G / C - sS - T / W - lA - - / W t - - - / C sP u lB lR",
    "B078 0:32x1+1:32x1 C T - sB G / W lR lA H - / C - - sB b / W - - - - / W lA sA b - / C lA - lB lA",
    "B079 2l:1x9 W lA - u G / C - - - lC / C - - - b / W lG b lR T / W u - sA b / W - b lA lP / W u - lA lB",
    "B080 1:32x1+0:32x1 W lB u b - / W G H - u / W sA b - T / C lB lD lA lG / C lG - I -",
    "B081 - W lA sB - lA / W lA lA lB - / W - - sA - / W lA lS b lA / W sA lB lR sB / C - - lA - / W sA lG sA lS / W - - lA lA",
    "B082 0:32x1 W lA - sA lA / W G lS lS sB / C sA I lB b / C lD sS - sB / C I - T sA / C lG sB T -",
    "B083 2:16x6 W G - lB sA / C lA - - lA / W - - - sB / W lB - u T",
    "B084 2b:16 C lA G - sB / W lS - lA - / W - b - - / C - - - - / C - lA sB lG",
    "B085 6:8 W T G lA sA / W lA - - - / W sP - - lA / W u sA b - / W b lS - lA / C - lA - -",
    "B086 2l:2x0 C lS - sS T / C G - - - / C b lA u - / W sP u - lA / C sA - - lA / C lS lR - lA",
    "B087 2l:6x9 W G lA lA - / W - u t sB / C - - lC lD / W u lA T u / W lA b lA lA / W sA - t lA",
    "B088 - W sA - - lA / C lB lA t lB / W - b lB -",
    "B089 2l:8x12 C sA lB lA - / W G - b lB / W lA lA - sB",
    "B090 1:32x1 W lA sP sA b / W G - - - / W - - lP lB / C lA b - lB / C T - sA t",
    "B091 1:32x1+0:32x1 W G lB - lB / W lG H - - / C u lP - b / W lB - I lB",
    "B092 2l:6x0 W - G sA T / W lA lB lA lA / W lA T sA - / W u sA - sA / W b lA b sB / W b - u - / W - lA u sA / W - lA sB -",
    "B093 0:32x1 W lP lP lB - / W G - sB lB / W I lA lP lG / W b u b u / W lA lB u lA / C sB lA - lA / W lC - sB u / W - lS lA t",
    "B094 2:16x2+0:32x1 C lA G sA - / W lA H lA lA / W t lR t - / W lA lB b lA / W - lA lA - / W - T T sB",
    "B095 2l:1x12 W sA G lB b / C sA - - lB / C - lA - lA / C u T lA lP",
    "B096 1:32x1 W lA lS sB G / W - - sA u / W sS sA - sA / W lC lA - - / W sB u - - / C - sA - lC",
    "B097 - C - sB T b / W lA lA lA sA / W lG sG lB lA / W lB - lA sA / W - - - - / C lA lP I -",
    "B098 2:16x4+1:32x1 W lS sA - G / C - t H sA / W sB u sB u / C - - sA lB / W sA lS lB - / C lB - - lA / W b - lA - / W lB sB lC sP",
    "B099 2:16x3+0:32x1 W - lA G lA / W u H u sB / W lA lA lA T / C b - sA sB",
    "B100 1:32x1+0:32x1 W T - G sA / C - u sA T / W H sA lA lA / C - u - lB / C lR - sA lB",
    "B101 6:32 W - b G lA / W sD lR u u / W b u lC - / W lA - - b / C - - sB lG / C sG lA lA lA / C u lA lA lA / C sA sA - sA",
    "B102 6:16 C G lA sA lB / C sA lA lG u / W lB u - u / C - lA sA lP",
    "B103 2:4x5 C T G T - / C - sD b lB / C - lA sA lA / W - - - - / W lA lA sS lB / C u sA lA lA / W - b u -",
    "B104 4:4x2 C lA G sB lA / C lA - sA t / C b T b - / C T - u lC",
    "B105 2c:1,6,64 W lA G lS u / W - - lA - / C lG sA - lS",
    "B106 2:16x2+1:32x1 W T T - G / W - lA lA - / C H lB lA - / W - - lB lB / C - - lR - / W - lP sB lA / W lA u lB lA / W - sA u -",
    "B107 2l:4x9 W lB b T G / C sB b T b / W u lB - lA",
    "B108 2:16x4+1:32x1 C lA lS lA G / W - b - H / W - - lA lS / W - lR - sS / C lS u lB u / C lA - lA u",
    "B109 2l:4x5 C - G lA sB / C I b - lS / C lB lB u lA / W - lA b lA / C lA lA - -",
    "B110 0:32x1+1:32x1 W G lB lA H / W - lA - - / C - lC - lB / W T b u lA / C b sS - -",
    "B111 0:32x1+1:32x1 C lA - lA G / C lB - - lS / W H u lA - / W lA - - lA / C - sB lP T",
    "B112 2c:0,4,64 C lA sA u - / W G - - sB / C T u sB b / W sD lA sS b / C lA sB lA u / C lC lR u - / C lA lA sA - / W lA sA lS lB",
    "B113 2l:7x0 C G - sB lA / W - sA - sA / W sB - - lA / W - T lA lC / C lA u sA - / W lA sA b - / W - sB I lA",
    "B114 2l:8x9 C lB u G lP / W T lG lA lB / W sA lA b sA / C u - lA - / W u sA sB - / W lA lA lA lA / W u - - T / C - lB - T",
    "B115 1:32x1+0:32x1 W - - lD u / W G H - sA / C lA lB lB - / W - lB - - / C sB sB lR lA / C sS u lA lA / C lA sG - sB",
    "B116 2l:6x5 W lA G lA - / W lB lA u - / C T lA t lB / W - lB - - / W - - - -",
    "B117 - W - lA T sB / W - lG t sB / W lG - lB sB / W - lG lA -",
    "B118 6:32 W lA sA lB G / W - - sB lA / W - u lB lA / W - - - - / W u b - T / W - lA - - / C - sB - - / W b - sA -",
    "B119 1:32x1+0:32x1 W lA t lC lA / W G sB lA H / W - lA - -",
    "B120 2:8x4 W lA b - G / W u lA I t / C lA b lB b / C u lA lA lS / C sA sA - sS",
    "B121 1:32x1 C G sA lA - / W u sA lA lC / W T sG - lA / C - sA - sA / W - - sA u / C b - sG sA / W - sA - -",
    "B122 6:32 C lG sA - G / W T T - lC / C sA - lA lB / C - u lA u / C lR sP t sB / W - lC lG sA / W - lB lA u",
    "B123 2:4x3 C lP G - sB / C lA lG lA lB / W lC sB lB lB / C - - sA -",
    "B124 2l:2x0 W t sS G b / C lA lR b - / C - sA lA -",
    "B125 2:16x4+1:32x1 W sP lA - lB / W G - - lA / C - - H u / C lA lS lB sB / W - - lS sB / C I - lB - / C lA lA - lA",
    "B126 - W lA sA u - / W b T b u / W lG sB sA I / W lB - u b / C - u - u / W - sA - b / C lA sA sA sG",
    "B127 0:32x1+1:32x1 W - b G H / W lB b lA lG / W sA lA lB lR / C lA - - - / W - sA - -",
    "B128 2:4x1 W - I b - / W G u sA - / W u lA - lD / C - b sA lA / W - - sA -",
    "B129 2:16x2 W lA u - lA / W G - lA u / W u t u -",
    "B130 1:32x1+0:32x1 C - b G - / W lA H - sG / W b - lA sA / W u lA lA b / W sB - sA - / C lA T u - / C sA sB lA - / W u - lA sA",
    "B131 - C b sP b lA / W - T sA - / C b lA - T / W lA lA - - / W lB lA lA -",
    "B132 - C - sA - sA / W - - sA lA / W sA sB - lA / C sB lB - lA",
    "B133 2b:40 W - sB lG G / W lB b - - / W u lB - sB / W u u u - / W lD lA u sA / W - - lS lA / W T T lA lC",
    "B134 - W lB - sA T / W lC lD I - / W lS lA lP lG / C T - sA u / W b T I lC / C lB - - u / W lA - - lA / C - lA T -",
    "B135 2:16x3+0:32x1 C lA G lA - / W - sB sA H / C u b I T / W lA lA lB -",
    "B136 2:16x2+4:16x2 W lA G u - / W H lB - lA / W T lA lA sA / W - t sB lG",
    "B137 2l:8x5 C lB G lA u / W t - sA lB / W sD - t lA / C u - lS u / W - - lA sB / C b lC lC sB",
    "B138 2:16x4+1:32x1 W - G lA sB / C - - H sA / C - T - sB / W lA - lA sA / C I u lA - / W u - - sB / W u lA lB sA",
    "B139 0:32x1 C lA T - lA / W G sB - u / W b sA u lA / C - lA sA sA / C u u lA sA / W lA - lA b / W T lB sA - / W sA lA lB lA",
    "B140 1:32x1+0:32x1 C - T sS G / C lA sA - lA / C - H lB sP / W lP - lP lA / W - - sS lB",
    "B141 2c:2,3,32 C lB sA - G / C - lA - - / C b u lA u / W b lG - lA",
    "B142 2l:8x0 W lA lA G lA / C b sP - - / W lB - lA lG / C - - u - / W - - sB u",
    "B143 2:16x4+4:16x1 W lA lA lA G / W lB H lD lA / W lB - I - / C u lB - - / W lA u lA lD",
    "B144 1:32x1+0:32x1 C - - lA b / W G - lS - / W b H - sA / W lA sA - - / C b lB T t / C - b - - / W - lA lA - / W lB sA T lA",
    "B145 2:16x4+1:32x1 C sS lB sA G / W lA sB T b / C u H lA lP / C b lB lS lB / C lA b lS -",
    "B146 2:4x3 C sA lB I G / W - sB sA I / C lA lA lA lG",
    "B147 2:16x5 W lA lA - G / W sD sA - sA / C u - - b / W - u lS sB / C - - sA sA",
    "B148 2l:4x0 W lA - G b / W sA - T u / C - lA lA sA / C sA lA - lA / W lA t T lA",
    "B149 2:16x1 W sB lS b - / W G sA u u / C lB - - lS",
    "B150 1:32x1 W lA b G lB / C lG - u - / W t u lB sP / W lG - - - / C - lA - lB / C lA lA lP - / C lB - lA -",
    "B151 6:100 W lA - - lC / W G - - u / W - sA lG - / C - sA - sB / W sA sA sA -",
    "B152 2l:5x9 C G - sA sB / W lA T sA sA / W lD - - - / C lR lA sB b / W lA t sA sB / W sD sB lD lA",
    "B153 4:16x2+6:63 C G - sB sB / C H lA - u / W sG lG sA lA / W lA lP lA - / W lA - sA -",
    "B154 1:32x1+0:32x1 C lR - lA sA / C G lA sA - / C - H lA lB / C - - sA lG",
    "B155 2l:5x4+6:63 W lA sA G sA / C - sS - - / W H - lB sB / W u lB lA - / W - lR lA sA / W sB sD b lR / W - lB sA sB / C t lA lA -",
    "B156 - C lB u lB lB / W lD lA sA lA / W sB - b sB / W lC sB - lS",
    "B157 2b:100 W lA - G b / W lA lA - lB / C b sB lA sA / W u u - - / C - - sA lP / C sD lC lA lB / W - u - -",
    "B158 0:32x1+1:32x1 C G lB lB H / W u lB - - / C - sA b lA / W t lA lA sA",
    "B159 4:8x2 C G sB sA lS / W lA b - lA / W - sB - - / W lB - u - / W sA sB lB lA / W lA u - - / W lA - lB - / C sB lA sD -",
    "B160 1:32x1 C G sS t lA / W lS - lA - / W - sA sB - / W u - lA sA / W lB lR - b / W lA sG lA b / W u lA lA b / C lA lA - -",
    "B161 1:32x1+0:32x1 W lB lB u G / W - b H sB / C t - sB -",
    "B162 0:32x1+1:32x1 C G lA sA sG / W - H lA b / C sS - u I",
    "B163 0:32x1+1:32x1 C G H sP sA / W lA lB lB lR / C lB lG - b / W lA - - lA",
    "B164 2l:8x0 W sA G - lA / W lC lA - - / C lA lA lA sA / W - - - -",
    "B165 - W lA lA - - / W lA b lB - / W b - u sA / W lC lS lB u / C - lA lG lB / W - - - - / W - sA lB -",
    "B166 2l:7x4 C lA G b - / W b - sB - / W - lA b - / W u - lA u",
    "B167 2b:200 C I lA G lP / W lG lA - sA / W - u lA lA / C lC lB sA lC / C sA sA lD u",
    "B168 0:32x1 C G lA sS - / W sA - lG - / W sP - lA sB",
    "B169 2l:3x5 C lA t G - / W lS - sB lA / W u sA - -",
    "B170 2:16x4+0:32x1 C sB lA sA G / W H sA lA - / W - b - sA / W lA sA - - / C lA lA sA lA / W t t sA -",
    "B171 - W lA lA - u / C - T lA - / W lR - lA b / W sB - - lA / W u sA u lR / W - - I lA",
    "B172 2:16x3+0:32x1 W - G H - / C T u b T / C u - u T / W I b sA lD / C sA lA sA t",
    "B173 2:8x3 W lB - sB - / C G lB lG lA / C u - lS lG / C - - u lA / W - sS - T / C sA lA lA u / W T - lA -",
    "B174 1:32x1+0:32x1 W - G sA H / W t - sA lA / C - lA lD lC",
    "B175 1:32x1 C sP lA lP G / C T u lB b / W lA b - sA",
    "B176 0:32x1+1:32x1 W - sA lS G / C sA sB H lA / W - lB sB lA / W sA sA lA sS / C - lB u -",
    "B177 4:4x1 W G lD b u / W lA - lA sG / W - lA lB T / W lA lG - T",
    "B178 4:16x2+6:63 W - G sP sA / W lA lA - H / W - lB T lB / W lA sA lP - / C sA lB lA sB / C sA - - sD / W - lG sB sB / W - u sB sG",
    "B179 - W sP - - lA / W - lA lB - / W sB sA lA lA / W u - T u / W sP sA - u",
    "B180 0:32x1+1:32x1 C - sA G lA / C - - H - / W lA lA - lA",
    "B181 0:32x1 C lA - lG T / C G - sS sA / W - b u b / W - b - -",
    "B182 2l:8x5 W lB G - u / W - u lB - / C u - - - / C - sD lS sA",
    "B183 4:4x1 C sB G - lA / C - lA sA - / W lG lG lC - / C lG - lG - / C - lA - sG / W lB lA - -",
    "B184 2:16x3+0:32x1 W lB G lB - / C lD t lB H / W - b sA lA / W sP sA - sA / C t lB u t / W lD - u - / W lA lA t sP",
    "B185 0:32x1+1:32x1 C lA T sA - / W G lB I T / W T lA H lA / W t u lA sA / C sB lA - lA",
    "B186 1:32x1+0:32x1 W G lA sB sA / C u lC H - / C lC - lB t / W - u lA - / W u - T - / W lB lB lA - / C sB lS sA -",
    "B187 1:32x1+0:32x1 W lA u - sG / W G u - u / W H u b u / W T - - lA / C - I t sA / C lS lA sA lA",
    "B188 2l:5x9 W - lA u G / C t T T b / C sA u lA - / W sA - lA - / C sA b sA u / W b sA lB lB / C lD b u sA / C - lA u sA",
    "B189 2:16x3+0:32x1 W lA lC G u / W u b - H / C - sA - lP / W T lA - - / W T - lS lA",
    "B190 - C lC - u lB / C - - u - / W lA sA - T",
    "B191 4:16x2+6:63 W G sG - - / C - t H - / C lG lA - -",
    "B192 0:32x1+1:32x1 C G sA lA t / C lB H lB - / C u lR - -",
    "B193 1:32x1+0:32x1 W lA - - u / W G sA b lP / C H sB lA sG / W b u - - / W sA lA sA sA / W lA sS sB - / W - u - lA",
    "B194 2l:5x5 W - lB u G / W u sA lA u / W - lA u sB / W u sA b T / C lB lB sP b / C sD u lA -",
    "B195 2l:3x4 W sA G - lD / W u sB - sB / W lA lB T lA / W lA b I sA / W lB lA lB lA",
    "B196 0:32x1 W lD - G lA / C sP sB lB u / W b lA b u / C lB b - - / C u sA sA sB / W - - lG lB / W sA - - sA / W - - lA -",
    "B197 - W - sB b T / C lA u lG lB / W - sD lB -",
    "B198 2:16x4 C G lA sA - / W sB lA lB lA / W u - sB sA / C u b - -",
    "B199 2b:100 W sA lS lA sA / W G - sB lA / W - - lA - / W - lS lA -",
    "B200 - C - lA - sA / C lB - - sA / W sB b lS sB / W T - - lA",
    "B201 2:16x4+4:16x1 C sA G lP lB / W H - sA - / C lG t lA lB / C lA b sA lS",
    "B202 6:63 W lA lP sA b / W G u - sA / W lG - - - / W - - lB - / C u T - lA / W lA - b - / W - lA u -",
    "B203 2l:4x12 C sB sA lA G / W sA sA lB t / W lA lR lP - / W - - - lA / C lG - sA T / C u - - -",
    "B204 2:4x2 C - lA lA - / W G - lA sB / C u t sA lA / W - lA - u / W sB b I -",
    "B205 - C lA sA lR sA / C lA - - t / C - lA - - / W lB lA lA T",
    "B206 2l:1x9 C sA lA sS G / C - sA lB - / W T lA - u / W sA sP sD lC / C lA lB lB lB / W - T T - / W - b u sA",
    "B207 2l:3x5 W G sA lS u / W sA b sP lG / W lS sB u - / C lA - sB - / C sB - - lA",
    "B208 2:4x5 C - G sS lA / C u lA - u / C lA lS - sB / C lA - t sD",
    "B209 2:16x3+0:32x1 C G sA - - / C - H lA - / W sB u b sS / W u - lC lA / W b sA t sB / W sS sB lA b / C sA lD lS - / W - - - lA",
    "B210 1:32x1+0:32x1 W T - T G / C H lS T lB / W sS lA u T / W sB lS lA - / W lA - lA lA / W lA - - sA / W lA - sA - / W - u - lA",
    "B211 2:16x4+4:16x2 C - G - lA / W sB H lA u / W - sA lG - / W sA sA T lA / W u u sA T",
    "B212 2l:5x0 W - - G lA / C u b lB sA / W T sA lA sA / W T I lB - / C - T lA sB / W T - lB - / W lB - - sA",
    "B213 0:32x1+1:32x1 W lA lA - sA / W G sG lG T / W H lA lR b / C - - sB lA / W u - sA u",
    "B214 2:16x4+1:32x1 C T G lA H / C - - sA sA / W b u t - / W lA - t - / C lA - - -",
    "B215 2l:5x9 W - sA G lS / W sA lB sA sB / C b lB sA lA / W - lA u u / C b sA lB lP",
    "B216 1:32x1+0:32x1 W T sB G u / W u H - lA / C lA - - lA / C u lA lA lA / W - T - -",
    "B217 0:32x1+1:32x1 W G - T lA / C - H lS - / W - - - sS / W b sP - u / W - I b - / W lA u lA lB / W lC u u -",
    "B218 0:32x1 C b sB lA G / C lS u lA - / W lA b lB - / W u b sA lB",
    "B219 1:32x1+0:32x1 W sB - - G / C H lD sA - / W T - T - / W lA lB b lA / W - - lA lD / W b sB sB - / C lA - sP - / C lB - lA lA",
    "B220 0:32x1+1:32x1 W lA sA lB G / W sG lB - lB / C H - lB T / W b lA sA - / W lA b - lB / W t - - sB / W lB u - t",
    "B221 - W lA sA b lG / W lA sA lA - / W u - - lA / C - u - -",
    "B222 2l:4x4+6:16 C lG G lA lA / W sA H b u / C - - - b / W sA lB - lA / W lB u - lS / C - T - u / W - lR T - / W - lA - -",
    "B223 2l:3x9 W lA lA sA lA / W G - lG - / W lB t lA lD / W - lB - lA / W sA u sA - / W t - lA lA / C - - lB u / W lA lA sA -",
    "B224 - W sD lA lA sB / C lA b lA lP / W u - lA u / W lB b - b / W lA t lB lA",
    "B225 - W lA lB lS b / C - sB T sA / W u lP lA lB / W b sA sA - / W sB - - - / C - - b u / W lB lS - -",
    "B226 2:16x3 C b lA G lG / W sB b - lD / W lR - - sA / C - - - - / W sA lA lA - / W u lC - lA",
    "B227 1:32x1+0:32x1 W - lA - lA / W G lC lA lR / W b - H lA / W lB lG sA lA",
    "B228 6:8 W lA - G b / C lA - sA lR / C u lA t sP / C - sA - b / W I - - lA / C lA - - -",
    "B229 0:32x1 W - - G - / C - sS - - / C lS lA sS lA / W I lA u sA / W lB t sA lA / W T T b - / C b u - - / C u I t -",
    "B230 1:32x1 W lA lA G sA / W - lS - lG / W - - - T / W u - - sB / W lC - sA T",
    "B231 2b:100 W lA T b G / W lA lG lA lS / C - sB sB T / W lB b - sA / W sD sB - - / C b - sA lR / W - lR lA u",
    "B232 2:16x5 C lA - T u / W G - lB b / C u sA u b / W lP sA lA - / C sA lA b - / W sP lA lG lB / C sA lB lB sA / C - T - -",
    "B233 0:32x1 C lA - u G / W - sA sA lA / C sB sA - u / C T lA u lA / C t - b - / W - lA lS sA / W sA lB lB lA / W lS sA - lA",
    "B234 1:32x1+0:32x1 W G lA - sS / C u H lA - / C lA - - lA / C lB - lG t / W lA u sA lA / W lG b sA T / C - u - -",
    "B235 1:32x1 W G lB - - / C lA sA - u / W lA - lB u / W b sA lA sS / W - - - sA / W - u - -",
    "B236 2:16x3+0:32x1 W G H sA lA / W T lP T - / W lA t t -",
    "B237 6:8 W lA - - b / C G - u sA / C lA lA b lA / W lG sA sG - / C u - b lD / W lA u u lA / C - - lR sB",
    "B238 2:16x4+1:32x1 W G t lB - / W sA - H lA / W b - lA - / W u lB T t / C sA - lA -",
    "B239 2:8x6 C sP lC lS G / W - b - lG / W - lD - - / C lA lA u lP / W - lB - - / C b lS u lA / W t b lA sA / W t - u lA",
    "B240 0:32x1+1:32x1 C G lB u b / W H lA sA - / C lA u - b / W lP sS lA -",
    "B241 2:16x3+1:32x1 C lA - lA lB / W G sB - u / W T - H - / W lA u u -",
    "B242 2:16x4+1:32x1 W lA lA lB G / C H sA - u / W sA - - u / C lA lG u sA",
    "B243 2l:4x4 W lC - - G / C b lA lS - / W - - lA -",
    "B244 2:8x5 W G b - lA / W - - b - / C - sA lA b / W - u - sA / W - lG T - / W sB - t - / C sB lB - sA",
    "B245 2l:1x4 C sA T lB G / C - - - - / W lC sD lS lA / W - b u lA",
    "B246 0:32x1+1:32x1 C - b G H / W sB b lA sS / C - b sA lB / C lS lA u -",
    "B247 6:32 W T b u sB / W G lA - sA / C lA sB T sA / C sB u - -",
    "B248 2:16x3+0:32x1 C sA lA G H / W u sB sA - / C lC sA u -",
    "B249 - W b - - lP / C T - sB sB / W b lB - lG",
    "B250 1:32x1+0:32x1 C - G - lB / C H lB - - / W u lD - sA",
    "B251 4:16x2+6:16 W lA G lP sA / C - H - lB / W b - lA lR / W lA sA lA sA / W - - - sG / C - lA - -",
    "B252 1:32x1 W sA T sA sA / W G sA T sP / W u I lA - / W b - T - / W - - sA sA / W lA u lS b / C - - sA - / C u u sA lG",
    "B253 2l:6x9 W lG - G - / C lB sS sA lA / W lS - sA lA / C - t - - / W - - lP lB / C lA sB u lB / C T sA lA b / C - b lA -",
    "B254 2:16x4+1:32x1 C lD G - - / C T H - - / C - - b lB / C - t sS u / W - - - b / C - sA t - / W u lA sB -",
    "B255 0:32x1 W - sA lA G / W - sP - - / W lA T lA I / C u I u - / C - lA - sA / C lB b u sA / C lA lA - - / W - sP - u",
    "B256 - C lB - - - / C u lA lA u / W sA lA lB lA / W lA u sB lA",
    "B257 2l:6x4 W sA G lA lA / W u u - - / C lG b T sB / W sA sD lB lA / C sA lG - sA",
    "B258 - W sG lA lC - / C lA b sA - / W u lB - sS / W sA u sA u / C u lG u - / C - - lB - / W - b u - / C - lA lA -",
    "B259 2l:4x9 W lA - b lA / C G sA sA lA / W sS u lA b / C - lG lA lA / W lS sA - - / W - lB u lR / W lA sA - lA / W - - - T",
    "B260 0:32x1 W lB - G T / C lP lA u lB / C - sB lG - / W - sA sA sB / W - u sA u / W lA b sA sA",
    "B261 2:16x4 W lA G - sA / W lA - u sB / C lS sB lC u / W - lS T lA",
    "B262 4:16x2+6:63 W lG I - G / W - H sA sG / W - - b - / W u t - u / W lA lB - u / W sA u sA -",
    "B263 2:8x3 C lA sB G sA / W b lA lA - / W sD sA sA lA",
    "B264 2:16x4+1:32x1 W sP G t sA / C H - lA - / W - sA sB - / W lA - lC -",
    "B265 4:16x2+6:63 W sA lA G lC / W T b sA H / C sA b - b / W - sA - - / W lA lG lG - / C - sA sA u",
    "B266 2b:100 W lA G sA - / W lB - sA b / C lA - lD - / W - sA lS sA / W - lA lB - / W lA - - -",
    "B267 - C sB - lC lB / W sA - lB lA / W sA I sA lB / C u lB lD sB",
    "B268 0:32x1+1:32x1 W lA - lR G / W b lB sB u / W H lB T -",
    "B269 1:32x1+0:32x1 W - b G H / C lC sA u b / W lA - sS lG / C - u sA lA",
    "B270 1:32x1 C G - lG lD / W - lA sS sA / W lB lA u lA / W t - u sA / C b lA sB - / C lD - - sA",
    "B271 4:16x2+6:16 W G H - lR / C lS - lA - / W lA - - - / W b u sB sS / W u b lA - / C lA lB lB - / W lA u lB -",
    "B272 0:32x1+1:32x1 C G - H lC / C - lA lA b / W - sB lA lA",
    "B273 2:16x5 W t - G sA / W sB lG b I / W lA - sA T / W u lA lA lB / W u - lA u / W - - - u",
    "B274 6:200 C sA lA u G / W lG lB - - / C T u - lA",
    "B275 2:16x2+0:32x1 W - lD - G / W lB sA H t / C sA - - b / C - - - sB / C - sB - lA / W u - b - / W - lS - lA",
    "B276 2:8x6 W lP G - lB / W u - - T / C - sA lS sA / W lB u - sB",
    "B277 1:32x1 W lA lA u - / W G sA lP lA / C sA sA b u / W sP lA lA lD / W - - sB - / W T lA lA sP / W sA lA - lB / W sA u lA sB",
    "B278 2:16x2 C - lA lA G / W - lA lB - / W - u t - / W lB sA - lB / W - t sA lA",
    "B279 2:16x2 W G b - - / C sA - sA - / C - lG sB lA / C - lB - lG / W lA lB lA - / C b - I lB / W lA lB - sA / W lB lA lA lA",
    "B280 2:16x3+1:32x1 W sB t b G / W sB lB H - / W b - sA - / W T u sB lB / W sA sA T T / W b - lA lA / W - b lA T",
    "B281 - W sA sD lA - / W lP lS lA - / W - sA lB lP / C lS sA - lA / W - - u lB / W u lA - - / W b - sB -",
    "B282 1:32x1 W - lB lA sS / C G lA sA lA / W lC u lA - / C - T lB T",
    "B283 2:8x3 W G - b - / C lA - sB - / W b u - - / W - lS lA lB / W sP I sA - / C - lB sA b / W lA lG sA t",
    "B284 0:32x1+1:32x1 C sB sA G lA / C lA sA H - / C sA u - u / W lC - sS - / C b sG lA -",
    "B285 1:32x1 W lA sS G lB / W sA sS - b / W - - - - / W - - lB - / W - u sA - / W - u T lA / C lA sA sA lG / C lA u - lC",
    "B286 2l:5x0 C sA G lB u / W lA sP lA lB / W - u T lG",
    "B287 0:32x1+1:32x1 C I - G sP / W u T H sA / C b lA sA b / W sB - T - / W - - - I / W lA sA u lA",
    "B288 - C sA sA lR - / W sB sB u - / C sA u - - / W I sS lA - / W - - lA sA / W lA - lA - / W lA - lA -",
    "B289 2:16x2+0:32x1 C lA G - - / W lA b H - / C sP u sB sA",
    "B290 6:100 C T sB sG u / C G - lA lG / C - u lG lA / W lA - lA - / C - u lA -",
    "B291 2l:8x5 C lS lA G - / W lA lA T - / C - b - sA / C lB - - lB / W sA - b lD / W b T u u",
    "B292 2l:6x4 W G - - lA / W sA - - - / W u sB - lA / W sA - lB I",
    "B293 4:16x2+6:63 W sP T G lB / C lP t - H / W b - T lB",
    "B294 2:8x2 C lB lA G - / C - T lA - / C sB - lR b / W sB lA b lG / W b - lA sS",
    "B295 2l:4x5 C lA sB G lD / C - sP u lA / W b lA - sA / C sA b I - / W sP lA lD I / C b - lA -",
    "B296 - C lB - lB u / C sA - lA sA / W - lA b - / W lA sD - T",
    "B297 2:16x3+4:16x1 C - sD lB G / W t lA sA u / W - H lB lA / C - b - sB",
    "B298 1:32x1+0:32x1 W b T G - / W lA - b H / W - u - lP / C lR sA T sB",
    "B299 2:16x6 W lA G u lA / W - t lA sD / W - sB lD lA / C u lA lB - / C - - lA sA",
    "B300 2l:4x1 C t lG - G / W lA - sA lB / W lA - - sA / C u T - u / C sB u T u / C lB sB u - / C - b lA - / W sA lP u -",
    "B301 2:16x3+1:32x1 C T lA G - / W t T u H / W lA I lA sS / C sP - lA lA / W - lB - - / C b u - b / W - lB - -",
    "B302 - C lA u - T / W lA lB sP lP / W sP sA - sA",
    "B303 2l:1x12 W lA - G b / W lA - sB lA / C lA - b lA / W - lB - u / W sA lA lA u / C lA u - u / W - sA lA - / W - sA - lA",
    "B304 4:16x2+6:63 C - lA G H / C - lA - u / C I - - lA",
    "B305 0:32x1 W G I - sA / C u - lB lA / W lA b lC sA / W - lA - lA / W - lA - sA / W - lR T - / C u - - -",
    "B306 0:32x1 W lA T sA G / W u lP sB lB / W T sG - - / C u - lA lA / W sA sA sA - / C - lA lA - / C u lA lA lG / W sB - - lD",
    "B307 2l:3x9 W lA G sA sA / C lA - sA lG / W - b u sP / C u - - sA / C T - - sS / C b lA - - / W - lA u lA",
    "B308 2l:4x5 C G lB lS - / W lS sB u lB / C - sA u lA / W sB - - sP / W u - lA - / C lD - t lB / C lA u - lA",
    "B309 0:32x1 W G - sP lA / C sA sS sB T / W - sA - - / C - b u lA",
    "B310 2b:200 W lA - - - / W G lA lA u / C sA b sA lD",
    "B311 0:32x1+1:32x1 C lA G u - / W - lA H sB / C - u - lG / C - - - lB",
    "B312 2:4x4 W sP lA - G / C - - lS lG / C sA sA - sA",
    "B313 6:32 W b I - t / W G lC u b / C lP - lA u / W lB lA - - / C lB u - -",
    "B314 0:32x1 W lA - G sA / W - lA lA - / W lA - u - / W sA - lB sS",
    "B315 - W sG sA lG - / W b - lB sA / W lA sB lA - / C - lA u lA / C lA sA - b / C - lG sB -",
    "B316 1:32x1 C lA - - sA / W G b sA lS / C - - - - / C sA - - sA",
    "B317 2:16x2 C lA lA lA T / C G T lA lA / C - - I lA / C - sA lA lG",
    "B318 2:16x4 C - lA sA lB / W G lB lA sA / W u sA sA sD / W lS I sB lB / C sS sA sA -",
    "B319 2l:2x0 C lA - G T / C - - - lA / C lB lA - -",
    "B320 2l:4x4+6:63 C lA T lA G / C lA lP H - / C - lA lA b / W lA u lA u / W sA lB I sB / C lA - - sS",
    "B321 0:32x1+1:32x1 C G - H lB / C lB lR sA t / W sA u lG b / C lP t sA lD / W lC lA u b / W - sS - sG / C u lA lA lS / W sG sA sA lR",
    "B322 2:16x4+1:32x1 W G lG u - / W lB sB H - / W u lB lC T / W u lB - lP",
    "B323 - C lD - lB - / W lG sB - lA / W - lA - lB / C lA lA lB - / W t u lD lA",
    "B324 0:32x1 W lA lA G lB / C - sA lA lB / C lA lA lP sA / C lB sB - lA / C lB sS - lA / W sA lC - sA / C lA sA lC lB / C sP u u lA",
    "B325 1:32x1+0:32x1 W lB b sA G / W - - H u / W lA u - -",
    "B326 0:32x1 W sB lB lA G / W lA lB lA - / W lC - lB lS",
    "B327 - W b t sA lA / C b lG lB sA / W sA - sA lA / C sA lA sB - / W lB b lA lA / C b lA lB - / W - T lB T",
    "B328 0:32x1+1:32x1 C lA G lA - / W H sB sA sA / C b - lR sA / W sA - - sS / W - sA u - / C - - lR lB / C - - u lA",
    "B329 - W - sP sA - / C - - lA lA / C u - sS b / W u lB sA - / C - - lA lA",
    "B330 2l:8x5 C sA - G - / W - lB lB lA / W lB lA sA - / W - sB - lA / C sA - u I / C sA sA - lA",
    "B331 - W - b - lR / W lA - sP lD / C lA lA - lB",
    "B332 2l:6x5 W lA G - lA / C lA - lA sB / W lA - t u / W sA lB - - / C lB sA lA lS / W u lA u - / W lB - u lB",
    "B333 4:16x3 C sA T u G / W - - sA sA / W sB - lB lA / C lA - - u",
    "B334 2l:1x12 C - G - lA / W sB b - lG / W lA sA - I / W lB lG - lA / W - u sA T / W - lA T -",
    "B335 6:100 W G - sA sB / W - - sS lA / W sA lB - - / W - sB - lG",
    "B336 4:4x3 W G sA lA lB / W u - - u / W - sA lB sA / C u lA - lB",
    "B337 - W lA u sA lA / W - - lA - / C - u lG -",
    "B338 0:32x1+1:32x1 W G b - H / C lB sA lA lA / C lC - lB lA / W - t u -",
    "B339 2:16x6 C sB sA G lA / W sB - - - / C lA - T lP",
    "B340 2:16x3+4:16x1 C G - H - / W sA lA sA u / W - lA - lG / C u - lA b / C u lB u sA",
    "B341 2c:4,4,64 W G sA - - / W - - lA - / C u - sB sA",
    "B342 4:16x1 W - G - - / W lA sA lA u / C lB T - lS / W - sA - -",
    "B343 - W sB lA - T / W - - T - / W b sA lA lB / W lA lA - lB / C sA sA sA lA / W - sB - b / W - b u - / W u T lA sA",
    "B344 0:32x1 C G - - T / W lG u lA sB / W lB lA - lA / W - u u lB / W sA - - lG / C lB u u lC",
    "B345 2l:1x0 C sB - G lA / C sA lA u - / C lA sA - - / C lA sD I lS / W - u b sB / C lB T lA - / C lP - - sB / C - - - lA",
    "B346 1:32x1+0:32x1 C I lB u lA / W G u H - / W lA lS - - / W b - t -",
    "B347 2:16x5 C - lB u G / W - lA lG lB / C sA lA u sA / C - lB b sB / W - - - lA / C u lA - -",
    "B348 2l:6x12 W - lP T - / C G lA - b / C - - lA I / W u lA t lD / W lA lA lA u / W lB lB - sA / C sB lB - lG",
    "B349 - W lA - sA lA / W - lA - lA / W lA sB lB sB / W lG u lA lA / C u sA u sA / C - - - - / W sA lA t sB",
    "B350 2:4x2 W - - lR lR / W G u lA lA / W sB u - u / W - T lB lS",
    "B351 6:32 W lA G lB lB / W - sA lA lB / W lR u lA u / C lA - sP lA / C lB sA - lB / C lA T lA u",
    "B352 2l:5x0 C lS - u G / C sA lA T T / W lA lB - sD / W b - lA - / W lB lA u u / W lA lA - u / W u t - -",
    "B353 2:8x4 W G - - sB / W lA u - lB / W sA lS - - / W lD b u - / W lR sA lA - / C sA lB u lB",
    "B354 2l:7x12 W sB G - sD / W lA sA - lA / W - lR lR lA / C T - lA -",
    "B355 2:8x3 C - - t G / C lA lA u sA / W lA - lA u / W sP lA - -",
    "B356 - C lB lA sA I / C u lS lA u / W lA - - sB / W lA - sA lS / W - sD - -",
    "B357 0:32x1 C lA sA b G / C sA sP - T / W - sA lA lA / C sA sA b - / W u - - -",
    "B358 2:16x4+4:16x1 C - b - sA / W G lA lB lA / C sA T H u / W lC u lA T / W lC b lA - / W u lA lB lB",
    "B359 4:8x1 W - G - - / W lB sA lA lA / C lB u lB - / C lS - T sA / W u lA lA - / W T sA lA lA",
    "B360 2l:3x1 W lA G - - / C t u - - / C lG lA lR T / W - - lS lG / W - lB b lA / W - - lA T / W T - sB lA",
    "B361 - C lA sA sA sG / W sB - - lA / W lA - sA lA / W sA - lA lA / C sD t lR - / C lA sD sA - / W sP b sA T / C lA u lA sA",
    "B362 4:8x1 C G sP T sA / C lG - u - / W sB sB - lS",
    "B363 - W sG sP lA lA / C u - - b / C lA sA sA u / W sB b sB -",
    "B364 6:16 W T lA lA G / C lA - lB - / C lA lB lD sB",
    "B365 4:16x2+6:16 C G lA H - / W - u - - / C lA T - sA / C - sA b - / W - - lA lA / C sB lA - - / C - - lC - / C lB - - lA",
    "B366 - W - - - sB / W - sA T sA / W - sB - - / W - sA - lA / W lS lA - b / W - lB u sS",
    "B367 - W - - lA T / W sA lA lG - / C lA lA - - / W - lA b lA / C - lA lA lB / W sA lR sB sB / W b - lB u / W sA lA - -",
    "B368 0:32x1+1:32x1 W lA lA u G / C H lA lB lA / C u t b - / C u lA - -",
    "B369 2l:4x12 C sB lA b G / W sA - - sA / C lB sA u lA / W lA b - -",
    "B370 4:16x2+6:16 C lA b lC G / W H b - lA / W sB u lP lB / C - u lA b / W sA lR sA t / W - lA lB -",
    "B371 - C lA sA sA b / C sB I - sS / W - - - sD / C - - - lB / W - - lG u / C lA - u u",
    "B372 1:32x1 C - b lR G / W lB lB lA u / C b - - - / C - - sA - / W lA sG lA - / C - sS b - / C lG - - T",
    "B373 2:16x2+1:32x1 W sA T - G / W - H lA lA / W T u lA -",
    "B374 2l:8x12 C T G u lA / W b - sA b / W - lA - - / C lA - - b / W sA sA t sA / W - T t u",
    "B375 2:16x5 W lA - G u / W - sA - lA / C lB - sA - / W - lA u -",
    "B376 2b:200 W - sA - G / W lB lS - - / W T - lA -",
    "B377 2l:2x9 C lA G b sA / W u lA b - / W lA sA - lS / C u sA lB -",
    "B378 2l:5x5 C G lA b sA / W lS - - - / C sB sB - - / W sS b lA - / W lA u lP lA / W lA b lB t",
    "B379 2l:8x9 C - - - G / W lA sA - b / W - - sA u",
    "B380 6:200 W - - sB G / C lA b lC - / C lC - lS u / W lA - - lB / W - sD sA - / C lB sP u sA / C sS lA lS lA / W lA - - I",
    "B381 - W lB sG u sB / W - sB b - / W - - u sA / C sA lB lG -",
    "B382 - C lB lG - lB / W lP - - b / W - lG u - / W b lA sA sB / W sA lB sA - / W u - lB lB",
    "B383 - C sB lG - u / W b lA - - / W - lA - lA",
    "B384 - C sA - lR - / W - b - lA / W b - - lA / W - lD u lB",
    "B385 - W - lA - lG / C sA sB lB - / C u - lB sA / W lG lA - -",
    "B386 1:32x1+0:32x1 W - sP lA lP / C G u - H / C - u lA - / W lA sA - lA / W lB T - I / W T lA lB u",
    "B387 2:16x4 W b sA - G / W lS - - sS / C u lA - -",
    "B388 2l:8x5 C - lA lB lA / C G lA - - / W b - sA sA / W lR - - u / C - lA lB - / W lC u - sB / W lR sB - lG",
    "B389 2l:7x4 W G - - - / W - lB sA sA / W lB lA lB sB / W sA lB u u / C - T - - / C lA lD lC lS",
    "B390 - C lB lA sA sA / C - lA - sA / C - lA lA - / W sB lD u sA",
    "B391 2c:4,3,16 C - - G lD / W - - - sA / C lA lB sA sB / W lB lA sA u / C t lB sB - / W - I u sA / C - lA - sB / C sA - lA lA",
    "B392 0:32x1 W G sA lB - / W - lB lA - / W sB sB u - / C lA - b sP / W - sA b - / W sA lG sA lB / C lA sA - sA",
    "B393 2l:2x9 W sA lS G T / C - u u - / W lB lB lA - / C lB lA lA sB / C lB lA t sB",
    "B394 0:32x1+1:32x1 C lA - lA G / W H sA - u / W lB - lA - / C lA - lG - / W lA lA sA sA / C b - - lA / W T sG lP u / C sB - lS sA",
    "B395 1:32x1+0:32x1 W G lA H T / W sB u sB - / W - u lA - / W lA - - b / W lA sA lB lA / C sB T - - / W sA - - - / W lA - lG -",
    "B396 1:32x1 C sA G sS t / C sS lA - sA / C - lB u lG / C lG b lP - / C lA T lA sA / W sP b t lB / C t - sA lA / C sB - - lB",
    "B397 - W sG sA sA - / W lB u b - / W - lP lS - / C lA u - -",
    "B398 0:32x1 W lA b - sB / W G sA sB I / W u - lA sS",
    "B399 2:4x2 W lA sD lA - / W G sA - sA / W sA - - lA / C - - - - / W lB sA lP lB",
    "B400 2:4x4 W G - lS lA / W lA lA lA I / W - lA lB lA / C u b sA lB",
    "B401 1:32x1 W lA lA t G / W - lA lA - / C T lD T sA / W - lA b - / C I b lA u / C - u - - / W - u lA - / C lA lA - t",
    "B402 2:4x2 C lS lA sD G / W - sS - T / W b - - u / C u lB sB - / W u sA - sA",
    "B403 2l:4x4+6:16 C lG - lP G / W H lA - - / W lA lA - lA / C lC - lB u",
    "B404 1:32x1+0:32x1 W - b lC lA / C G - H lA / C - - - lA",
    "B405 - W lA - sA - / W I I sB - / W lA lA lS T / W lA b - sB / W lA lA - lB / W lA b - -",
    "B406 4:16x2 W G lA lA - / W sA - b lB / W - sA sA - / W lR lA b lS / W T u u sA / C sS lG sA lR / W sA - b lA / W b - - u",
    "B407 1:32x1+0:32x1 W G - lA lB / W u H sA I / C sA - lA sA / C lA sA T - / W b lA sA sA / C - T - - / W - T T b / W - b - sA",
    "B408 1:32x1 W G - sG lA / W b - lA - / C - - b lB / C lA lB sP sB / W sA lB u sS / W T sA lS u / W lG lA - lD",
    "B409 2l:5x9 W - sB lA sA / C G sA sA - / C - lB lA - / C sA u sB lG / C T lA sD lB / W sA lB - lA",
    "B410 1:32x1+0:32x1 W lA sA G H / W sG sA sS lB / C - sB lA T",
    "B411 - C b lG - - / W - lD lB - / W sB T lA u / C b lA lA lA / C b T sP b / C lA lA - lA / W - lA sA u",
    "B412 - C - lG - lG / W - T T - / W - - b lA / W lA u u lB / W b lA b sG / C lA lG - lA / C - - - sG",
    "B413 2l:5x4+6:16 W G - lB - / C b lA H - / C - - - sS",
    "B414 2b:100 W lA lA lA G / W lP sB lA sA / W lA sA lS u / W I - I u / W lA - I sB / W - lA lA - / W - b lD T / C lA - - -",
    "B415 2l:5x0 C sD lP lA lS / W G - u lP / W - lA u lB / W lA t sP sA",
    "B416 2l:4x5 C lA b sP G / W sA - lA - / W sP - sD - / W - sA - -",
    "B417 - W sA - - - / W - lA lA lA / W - sP lA lA / W sB - sS - / W b - - T",
    "B418 6:100 C - sA lA sB / C G - u lB / W - sA lG b / W - - lB b / C lB I sP b / C - sP - - / W - lB lR sA / C b u - sA",
    "B419 1:32x1 W - G - sA / C sB sA - - / W b - lB -",
    "B420 1:32x1 W G lA lA sA / C - - sG lA / C sA - sA sA / W - - - lA / C - - u b / W sP sB lP T / W T sS T lP",
    "B421 2l:5x9 W lD G - - / C lA sA T - / C - lA b u / W - sB - sA / W - lB - - / C lB sA u lA",
    "B422 1:32x1+0:32x1 W G - H - / C lG lA u t / C b - lA lB / W - lA b - / W - b sA u / C sG lA - sB / C lG I b lA / W - lA lG u",
    "B423 0:32x1+1:32x1 C lA - G u / W - H - - / W - lA sA lA / W u sS lR lG / C T lA b lB / W lA - u lA",
    "B424 - C sA - - lA / C sA t I t / W lA sA u lA / W - lA b - / W lB lA lA lB / W I - lA -",
    "B425 2:16x4+0:32x1 W - G T H / C lB - lA - / W sB - lB lA / W - - - lA / W sB lA lG -",
    "B426 2:16x5 W b t lA - / C G lA sA u / C lA - - lB / W T - b - / W lS lA - -",
    "B427 - C sA lB lA T / W sP lA sA - / W - sD sA lA / C sS lA u u / C u sA lP - / W lA u sS lA / W lB - T sA",
    "B428 0:32x1+1:32x1 W lS - T G / W lB sA H - / W - b lB lA",
    "B429 2:16x2+0:32x1 W T - - G / W H lA - lA / W u lA u sA",
    "B430 2:16x3 C - G - sA / C sA lA lA - / C lB sA - sA / C - T b sB / W lA lB u sB / W - sA - T / W u lA sP -",
    "B431 - C lR lA u lA / C b - lG lA / W u u - - / C - - u - / W lA b lG lA",
    "B432 - W lG lA lA sA / W - lA - sA / W b - u - / W lC - - lA",
    "B433 6:200 W sA G lA - / W sD sA lA lA / W u - lA - / W u sA T lB / C lA - - lA",
    "B434 1:32x1 W G - - sA / W sS lA sB sA / W sB - lP - / W lA lA - lA / W b - - lA / C lC u sB u",
    "B435 4:16x2+6:16 W - - G sB / C H - lB lA / W lS u u sA / W u - sB u / C sB sA - -",
    "B436 0:32x1 C lB lA G sA / W - sA - - / C u u - - / W - I - sA",
    "B437 1:32x1+0:32x1 W lA G H b / C - u t lR / W lB - u u / C - - sA lB / W - lS u sA / W t - u lA",
    "B438 1:32x1+0:32x1 C - G - lA / W lD - H u / W lA lA u lA / W I - u lA / C u sB sA lR",
    "B439 - W sA - b - / C lA lA u - / W sA t - sA",
    "B440 2c:1,6,32 W sA - sA G / C sS sB - - / W - b - I / W - sB b sB / C lP sA u lA / W sB sA lB sA",
    "B441 2:16x4+0:32x1 C sA G - lA / W - u b H / C lA lG b lA / C b - lA t",
    "B442 4:16x2+6:16 W lA lG G - / W sA b - H / W sB b - sA / W - lB lA -",
    "B443 1:32x1 W - - G - / W lR lA u - / C sA lG lA u / C sA lA lB - / C lB lA - - / W - sA sB -",
    "B444 2:16x5 C - b - G / W - - T sA / C - u sA sA",
    "B445 0:32x1+1:32x1 W lB lG lA G / C - t H lA / C - - lA b / W lB - lS T / C lG lB u lG / C - - T T / C - - u lD / C b - - -",
    "B446 2l:2x4+6:16 C - - - b / W G lA sA H / C lG lB T - / W lS - - -",
    "B447 0:32x1+1:32x1 C - sA G T / W lB - t lB / C H - lB lA / W lA - - u / W u u u u / W b lS - lA",
    "B448 2:16x3+0:32x1 C G H t b / C - lA lA lA / W - u lA -",
    "B449 6:32 W - lS T G / W lA lB lB lA / W - u b - / C sA u lA sB / W u - - - / W - sA sA T / W lA - b u / W - lA - lG",
    "B450 - W - lS sB t / W lS sA sA b / C lA lA lA -",
    "B451 0:32x1 C lA - b lA / C G u lS lS / C - - b sA / W - lD lG lG / C lA b lA T",
    "B452 1:32x1+0:32x1 C sA - G lA / C H lA - - / W - - - u",
    "B453 2b:200 W lG lA G - / W sA sB - - / W u - b lA / W - - - lA / C lA lB sB u",
    "B454 6:100 W lA u - G / C - - - u / W b lA lA sA / W - - lG - / W - T - T / C lA u lP lB",
    "B455 2:16x2+0:32x1 C T - G lA / W b H sA - / W lG - - lB / W sA I sA b / W lB sB lA - / C b sA - - / C lA - - lR / W lA lB I sA",
    "B456 0:32x1+1:32x1 C lR G sA - / W sB H - lA / W - - sA - / C - lP T sP / C sB sA - u / W - - sS sB",
    "B457 1:32x1 C lA G u lB / W sS t - - / W u - lP lA / W lG lB lA lA / C u u sA u",
    "B458 2:16x3+0:32x1 W lG G - H / W u - lA u / C lG lB lA - / W - T - -",
    "B459 2l:4x1 W - G lC - / W - u lA - / W lA lB sA sA / W - - u sA / C sA - - u",
    "B460 0:32x1+1:32x1 C G - H sA / C - b - lB / W lP - b sA / C lA lA lA sG",
    "B461 1:32x1 W G lA lA - / C lA lP - - / W - - - b / C - - lA - / C b T t u / C - - - u / W lB sB - lA / C - lA - -",
    "B462 2:4x2 W sA lA sA b / C G - - - / W - - b - / W - lA - -",
    "B463 2l:2x4+6:63 C - G - lC / W lA lA H u / W lA lA u lA",
    "B464 2:16x3+1:32x1 C - sB t - / W G - sB sA / W - lA H lG / C lA sA - lR / W I - - lA",
    "B465 4:8x3 W lA lA sA G / C sA - - sA / C sD - lP - / W lA lR b - / W - - lD - / W - lA b sB / W lA sB sA sA",
    "B466 2l:3x0 C T sA T G / W lA lA b lA / W - - - -",
    "B467 2l:4x4+6:16 W sB lA G H / W lA sA lR - / W lA t b sA / W sA sA sA lS / W u - - u / W lA sP T -",
    "B468 2:16x2+4:16x1 W T - G - / W b - H lR / W lC - lA sD / W b u T lA",
    "B469 2l:6x4 C - G - lP / C lA - sA lB / W t - lA sA",
    "B470 2l:7x5 W lA lA G lB / W b u lA b / W lD - - - / W sA - lA - / W - sP sA lA / W b sA sB -",
    "B471 2:4x1 W lS - lB b / W G u sA T / W lB sS b sA / W lA lC - u",
    "B472 2l:3x4+6:16 C - G - - / C t H t lA / W - lB lR - / W T lA - sB / C lA lA u lB",
    "B473 2:16x4+1:32x1 C lA b lB - / W G lC sS lA / W b u H lA / C - lB lB t / C I sP - lB / W b - lP sB / W - sA sA -",
    "B474 1:32x1+0:32x1 W lA - - sB / C G lD - T / C u lA H -",
    "B475 - W t - - lA / W lP lB - sA / C lA lB lA - / W lA - - - / W b - - sA / W lS T lB - / C - I - - / W lD sA - sB",
    "B476 4:8x1 C lA - sA lA / C G u lA sB / W - lB sA sA",
    "B477 0:32x1+1:32x1 C lA T - G / C H - u sS / C - - - b / C - sA - lA",
    "B478 2:16x2+0:32x1 W lA - G H / W sA T - b / W sB u u - / W sA sS lB - / C - - t - / W - u - - / C lA sA - -",
    "B479 4:16x2+6:63 W lD sA lA G / C lB lA H - / W lA lB lA - / C lA lB - lA / W sA lA b sG / W - sG - lB / C lA lA - u",
    "B480 2b:100 C sA G lP u / C lA lR lA b / W sD - lG sA / C sD - - b / W I u - - / C lB lB sB sB / C lB lB lA u / C u I lD lA",
    "B481 2:16x2+4:16x2 C lG G - lS / C lB lA H - / C lS lB lA - / W sA lB - t",
    "B482 - W lA - - lB / W - - lA - / C - sG lA u / W sB lC - lA / W sA lB lS lA / C lA - - sA / W - u T lS / C - sB - -",
    "B483 0:32x1+1:32x1 C lA sB G - / C sG H lA b / W - u - - / W lA lA - lB / W lA T T b / W sA - u b / W - lA sA lB",
    "B484 6:8 C G - b lA / W lB lA lA sA / C lA lG sB u / C lB - lA u / W - lB b - / W sA u - lA",
    "B485 2l:8x4 C sA G - - / C lP sB lB - / W sA u lA -",
    "B486 2:16x3+1:32x1 W sA G sA - / W lB H u - / W b lA u lR",
    "B487 2:16x5 C sA sA lA - / W G lA sA lB / C - u lA lA / C sA sA - u / C lA u T lB / W sB sA u lB / W lA sP - b / C - u lP -",
    "B488 4:16x3 W T - u G / W - lB lA - / W - lB lA lS",
    "B489 - C lA sA - - / W sA sD - I / W - b sA lA / C lC - sS lA / W lA lB u u",
    "B490 - W - - - T / W b lA u - / W lA - - sG / W b sA lA lA / W - - u -",
    "B491 2:16x3 W lA b G - / W sA - lA sA / W - - lB lA / W sA u - lA / C lA b sA u / C lS lG sS lS",
    "B492 2:16x5 W sB G - - / W sA - lB - / W u - u lB / W lA - sA lA / W lA lP sA lA / W b - sA u",
    "B493 0:32x1+1:32x1 W - - t lP / C G lP lB H / C I lA sB - / C b - lB lG / C sA b - -",
    "B494 2:8x4 C lP sA - G / W t - lG lC / W b - sB - / C sA t - lA / W lA lB lA lA / C - - sP lA",
    "B495 - C b lB - lB / W - lA sB lB / C b T - -",
    "B496 0:32x1+1:32x1 W T G lB b / W T H - - / C lA - u lS",
    "B497 0:32x1+1:32x1 C - - G - / W - lA - lA / W H sA - sA",
    "B498 - W - - lA - / W sA lA - T / W sS b u T",
    "B499 - W sB - - - / W - sA sG sA / C lA - lR sA / W lG lA sA lA / C sP u - - / W b lG u u / W lB sA b lA / C sA b lD sB",
    "B500 4:16x1 C G lR lA - / W sG - lB b / W - sS - lC / C - sG sA sB / C sA lB - lS / W lA I T - / W lA lA I - / C - - - -",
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
    printf("\nbus/bus-blocks\n");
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
    printf("\nbus/bus-blocks: Done.\n");
    for (;;) VSync(0);
}
