/*
 * bus/bus-judgea - 500 random blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-judge's blocks, every run steered to its own place of the refresh, all of them printed (Y rows: numbers @ the bytes that gave them).
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> @<Timer 2's low byte at the first reading of the run that is printed> [STUCK: a channel never ended and was stopped; the row does not count]
 *   CAL before / middle / behind: eight cold lines of no-ops without a DMA, each of 160 runs as <low byte>:<first closing read>. The refresh comes every 256 cycles and Timer 2 wraps at 65,536, so the byte stands still against it as long as the program runs; from one start to the next it does not.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-judgea --quiet=6000`.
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
static uint32_t min_[32] __attribute__((aligned(16))), mpad[32] __attribute__((aligned(16))), mquant[32] __attribute__((aligned(16))), mscale[32] __attribute__((aligned(16))), mout[64] __attribute__((aligned(16)));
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
        steer((uint32_t)(r * 8 / 5));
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
    lowb = low[top]; if (cal) { for (int r = 0; r < RUNS; r++) printf(" %d:%d", low[r], got[r][2]); printf("\n"); }
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < RUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
}
/* the calibration's own copy: every run steered */
__attribute__((noinline, aligned(16))) static void calRun(const uint32_t* list, int count) {
    int top = 0, tn = 0;
    for (int r = 0; r < RUNS + 1; r++) {
        prep();
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        steer((uint32_t)(r * 8 / 5));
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
    lowb = low[top]; if (cal) { for (int r = 0; r < RUNS; r++) printf(" %d:%d", low[r], got[r][2]); printf("\n"); }
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < RUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
}
static void run() {
    static uint32_t list[128]; int c = 0;
    for (int i = 0; i < n >> 2; i++) { alias[4 * i] = R(31, 0, 0, 0x08); alias[4 * i + 1] = alias[4 * i + 2] = alias[4 * i + 3] = 0; if (cold[i]) list[c++] = (uint32_t)(alias + 4 * i); }
    ce_flush();
    if (cal) calRun(list, c); else ceRun(list, c);
}
static const char* const X[] = {
    "B001 2l:3x9 W G - lB lA / W lA - - lA / W u u sA lS",
    "B002 4:8x2 W lB sG lD u / C G sA b - / W sD lB u T / C sP - - lD / C - - lC b / C sP lC lA - / W lG lA sS - / C - lS - lA",
    "B003 1:32x1+0:32x1 W G - H lA / W lA T - - / C lB sA lA sA",
    "B004 0:32x1 W t lB T G / W lA sA b lA / C - - lA lA",
    "B005 2:16x3 W G lG sS - / W - lA sA lA / W lA b lS t / W lA - lA b / W - b - - / W - lB u sA / W lA T b - / C lS lB sD T",
    "B006 2l:5x5 W - sA lA T / W G lB sP lP / W sA - sB u / W - lC sB -",
    "B007 0:32x1 W T T - u / C G - u lA / C - sB T lA / C sA sA sB lA / W lG - lB - / C - lB b - / W lA lD lA u / W lA T lP -",
    "B008 0:32x1 C G - b lA / C - - - - / C - - lA sA / C u sA lP lA / C - - sA sA",
    "B009 0:32x1+1:32x1 W lA - - lA / W G lG H u / W - sA lA u / W - sA - - / C sA lA lA lB / C u b lA lA / W - I u -",
    "B010 2:16x4+1:32x1 W - G sA - / W lA - u H / C u u lG T / W lA lA - sB / W lB sA b u / C u lG lG -",
    "B011 6:16 C lA lA u G / C - - sA - / C - sB - - / W u lA lA lA / C b u lD - / C b - sB - / W lS - - - / W u - - u",
    "B012 2l:6x4 W sB lB G - / C b sA lG u / C lS b sA - / C sA sD b - / W sA - sB -",
    "B013 2l:3x4+6:16 W G lB - lA / C H sA - I / W - lP lA sA / C sA lA - lP / C lA lB - sS / C sA lA sA lC / C u u u T",
    "B014 0:32x1 W lA lB b lB / W G sB lB - / W sA lB lA lA / W b sA lD lA / W lB - - b / W - - sA -",
    "B015 0:32x1 W - sA G - / W lB - u sB / W lP u lA lD / C u b lA lB / C - lA lB sA / W sA b lA sB / C - sB sA -",
    "B016 4:16x2 W - lA - - / W G lA u u / W sD lA - lA / C b - lA - / W lA lA - b / W t lC lA sB",
    "B017 2c:1,6,64 C sP lR G lS / W - - lA lG / C - lA - I",
    "B018 2l:2x4+6:63 W - b lA sA / W G lD lA H / C - sB - - / W I sA lA lA / C lS - u - / W sA u T - / C - sB lG lA / C - u u -",
    "B019 2:16x3+1:32x1 W sA sA lR G / W - lA lD lA / W sA H sA lS / W lS T b u / W I T lA - / W lA lB - lP",
    "B020 2l:7x12 W lG lB lA G / W lA sA u - / W u sA lA lR",
    "B021 2:16x2+0:32x1 W lP lB T - / C G sA lA u / C lS H - lB / W sP - T sS / C sP t u - / W lB - lA lB / W b - u - / C t lA lR -",
    "B022 2:16x4+1:32x1 C - lB u lG / W G H lA - / C sB sA u u",
    "B023 6:200 W G lA b lA / C - sB - lB / W lA sA lG u / C lA lG - u / W u lB - - / W lA lG - b / C sD lA lA - / W - - - sP",
    "B024 2b:40 W b lG G lB / C - u b - / W lA lA lA - / C lA u - T / W lR - sB lA / W u - T lA / C - - u sA / W lA lA lA -",
    "B025 - W - lA sA u / W - - b lA / W lG - t -",
    "B026 2l:4x12 W - G lB sA / W b lA - - / W sA t lC b / W T lC lA - / C u sA b u / C b sA lA sA",
    "B027 2:4x6 W - sA lA lA / C G - lB sA / C lA sA lA - / W - lA - sP",
    "B028 2:16x2+4:16x2 C G lA - lA / W lC H - - / W lB T - sA / W sA lA - lA / W lA - lG u / W - - u sB",
    "B029 - W - - lA b / W u - sA sD / C sD u lB u / W - - - lB / W lC sS sA lD / C lP lA lC lA / W - - - lA",
    "B030 - W - - - sA / W lA - - sA / C I lA lA - / W - t sB lA / C u lA b sD / W - lA u sP",
    "B031 2l:6x4 W lA G - lP / W t sA u lB / C T lC sP - / C lB lS - -",
    "B032 - W lP lC - u / W sA sA u lP / W lB lA lA sD / C lG - lA b / C lA t b - / C lA lA lS -",
    "B033 6:63 W lA G lA sA / W lA lA - - / W lA sA - lA / C u - lA lA / W T lB lS - / C lA lA u lS / W T lA lB -",
    "B034 - C lA sB lC sD / W lS u b lS / W - sA sB b / C - - lA lA / W lG lA lA - / C lA - sA lB / C - - sS sS / W lB T u lA",
    "B035 1:32x1 C sS sG lC - / C G - sP lA / W - b lR - / W u T - sS",
    "B036 1:32x1 W T G - b / C sB - - lA / C - b sA lB / W lA t sA sA / W u b lA lA / C lG b u lG / W lB - T sS",
    "B037 - W lB - lC sB / C - - sA - / C sA - b - / W lB - lB T / C lA - u - / W sP - sA - / W - lB - sA",
    "B038 2l:2x12 W lA lG sB G / W lB u lD sA / W lC t T sA / W u lP sA -",
    "B039 2l:7x12 W lA u G - / W - lA sA lB / W lR t - lA / W lB lB lA - / C u u lA lA / C b sA - - / W - u lA lA",
    "B040 2l:7x9 C G sP T t / W sB lS - sP / W lA lB lA lB",
    "B041 2l:3x4+6:16 W G lA lS H / W sB - u lA / C - - lD sS / W sD - lB - / C sB T - -",
    "B042 2:16x2+0:32x1 W b sP G lA / C sA lA - H / W lA - lA - / W lA lB lA sS / C - - - sA / C lA sA lA t / W lA u u sP",
    "B043 - C lA - b sA / W u lA lA lB / C - - sS - / C lS sA sS lP / W lB - sA - / W lA u sD - / C sG lG - I",
    "B044 2:16x2+1:32x1 W - G lA u / W - lS H u / C - lA lA - / W I b lA I / C lA lR sA lD",
    "B045 2l:8x5 W G T lR - / W lA u - lA / W - lA lP lB / W - - lA - / W - sA sB lA / C - lC sB t / W lA - u -",
    "B046 2c:0,0,64 C lA - G sD / W u lB - lS / W - u lA sB",
    "B047 1:32x1 C G - lA u / C lA - - sA / C lA - - lA / W - lB b - / W - lG lR sS / W t u - - / W sA lA lR - / C - sA lA lB",
    "B048 2l:4x1 C lB G sB u / W b lB t u / C lR sA - - / W sA lB - -",
    "B049 2:16x4 C G - lB sA / W T u - sA / W lB sA sA - / C t lS b - / C - - sS lP / C - - u sA / C lB - - - / W lA - - -",
    "B050 0:32x1+1:32x1 W G - H lS / W - lA - sA / W sA sA - - / W lP - lA lA / C lA u - lA",
    "B051 1:32x1+0:32x1 W lA G lA H / W - lB - - / W lA sB sB u / W sA - lG lB / C I lA lG - / W sA lB sA -",
    "B052 2l:2x4+6:63 C G b H - / W lA lA lA - / W sP b - b / W lC - - sA / W - - sA lA / W - lA - - / W - sA u -",
    "B053 2b:200 W G sA - lA / W T sD u lA / C - lA sA sD",
    "B054 4:8x1 C - sB G lA / W - sD - - / C lA sP - sA",
    "B055 6:200 C - G lB - / C lA T - u / W sG lA - - / W - lB sA lA / C sA I - lA / C - lB u sB",
    "B056 6:100 W lR T G - / C b - - - / C - lA - lB / C u b sA - / W sA T sD sG / C sB - lA u / C sA lR sA lS",
    "B057 2l:2x9 C G lD u b / W u - lB u / W lA - sA lA / C T lG lA lB",
    "B058 - W lG - lA sB / W lA sA - - / W - sB sA sA",
    "B059 0:32x1+1:32x1 C G - H - / C - - - lA / C sB T lA - / W lS b lS I",
    "B060 2:4x3 W b G lA u / C b sA u lA / C lA lA T T / W lA u sA lA / C lA u - lR / C sA lA lD -",
    "B061 2l:7x12 C - G lC sA / W sA lA lA - / W sA lG lS sA / C lG lA T u / C - - lA lD / C lB - sA -",
    "B062 1:32x1+0:32x1 W T sB G - / W - b lA H / W lP b u u / W - - sA lG / W - lG - -",
    "B063 0:32x1 W b lA G lA / W T lA u lB / W sA - - u / C lA - T lA / C lA lB u T",
    "B064 2:16x3+0:32x1 W - lA - - / C G lC H lB / W - u - t / W lA lA lS - / W - lG lA sA / W - - T lA",
    "B065 0:32x1+1:32x1 W G lB lA u / C H lB b - / C u sP u lG / W lA - - - / W lG - lS - / W - sA sA -",
    "B066 - C - lS - lA / C - b - lB / W - u sD -",
    "B067 2:16x6 W lA - G - / W lA b lB b / C lA lA sB - / W lB sA u u / W - sB lA -",
    "B068 4:8x3 W lA G u lA / C lB u sB lB / C lG lA u sS / C sA b lP lB",
    "B069 4:16x2+6:63 C lS T G lG / W u sG T H / C - - - - / W lG lB lB lB / W lS u b sB / W lA lA lD -",
    "B070 2b:200 C lB G lC T / W lB u - sA / W sB lA - -",
    "B071 4:16x2+6:16 W T lA sB G / W u lP b H / C lA I lA - / C lB lS lA -",
    "B072 2:16x2+4:16x1 W - G sB lA / C lA lB lB H / W u sA sA T / W lA lS - sA / C u - u lA / W - lA t sA / W - - - T / C lA sA lA u",
    "B073 2l:1x0 C G lA - sA / W sA sA lA lB / W lA - u u / C - - - - / W sS sB - lB / C - lA - - / W - u sA u / C lA b t lA",
    "B074 - W lA sA sA lS / C b lB b - / W u b - lA / W - - lA - / C - - b u / W lA sA lS lA",
    "B075 2l:4x0 W lA lA lP - / W G lG u u / C - T lA - / C lA - b - / W sA u sA lB / C - u lA -",
    "B076 2l:7x4 W sA - G lA / C - lA lB sD / W lB - lA - / W lC sA lP sB / C t lA sA u / W lB t - lA",
    "B077 - C T sA sP T / C sA - - lS / W b - b lA / W - lA - lA / C - sB lG T / W lP sA b - / W - - u lG / C - u T -",
    "B078 2l:3x0 W G sP sP lA / W - b lA sA / W lA sA - -",
    "B079 - W lA T lA - / W lS sP sA - / C sA - u lA / W - lC T sA",
    "B080 2l:7x0 W lB sP G - / W lA lA - sA / W lA lA u sA / W - - sA lA",
    "B081 2l:1x5 W G - sB - / W - lA b - / C sD lA lR sA / W - - lR sD",
    "B082 2:16x2 C G b sA lA / W - - - - / W lA lA sA lA / W t - T u / W - lA u -",
    "B083 4:16x2+6:63 W G - lA lG / C lD H - - / C lP sA lA - / W u b - - / W - u - -",
    "B084 2l:3x9 C lB sA G lA / W sA - - b / C lA u - sA / W - sA u lA / W lA lB sA lA / W - u - lB / W sA u - u",
    "B085 2l:4x4+6:63 W lA G lB lA / W lA u lS H / C u lA - - / C u - - lA",
    "B086 0:32x1+1:32x1 W G lA sB - / W lB H - u / W - lG sA - / W sS lR u - / W - u u - / W lP - lB lB / C b lA u - / W - lA lA lR",
    "B087 6:200 W lB - G u / W - sA lA lA / C lB T lA - / C lA lB lA sA / C lB sA - b / W sG sB lS sA",
    "B088 0:32x1 W T G lB sA / W b lD - - / W - - - u / W - sA - - / C lB u - sA",
    "B089 2l:3x1 C T - - G / W u - - sA / W lB lP sA - / W - u lA lA / C - b lR lA / W T T u b / W - b - u / W lB - lA lG",
    "B090 2l:2x0 W lB G - - / W - b lB - / W - lA - lC / C sA - sA - / C - lB T lA",
    "B091 1:32x1 W sA sB G - / W - lB - sA / W - sG lA - / W lA sA - lA / W sA lA u - / C u lA sA -",
    "B092 - C - - lA - / C lP T lB lB / C - lA lB lA / W sB lA u sA / C sA - sA - / C u - - -",
    "B093 0:32x1 W lP lB - G / W - sA - t / W lA T lG - / C sA b - - / C sS - - lA",
    "B094 - W sB sA sB lA / W u sB lS u / C - - - u / W sP - lA - / C lD sA sA sA",
    "B095 4:8x3 W lA G - T / W lA sA T lA / C - - u lA / W u - u -",
    "B096 2:4x5 C lB - lG t / C G sB lA lA / W lA lB - -",
    "B097 - C lS - sP - / C sB lB lC - / C sA b - lA / C - lB - T / W - lA sG lA / C sA u - - / W - b sA lA",
    "B098 0:32x1+1:32x1 C lA sA - G / W H sA - lA / W - - lG lD / C u sA - -",
    "B099 2:16x6 W - - G - / W lA u - sB / C - lG lA lA / W sB - lA lA / W sA lA lA -",
    "B100 0:32x1+1:32x1 W lA u - G / C H sB - I / C T lB lB - / C b lA lS lG / W - b - - / C lA - lR -",
    "B101 2:16x4+0:32x1 W lA t G H / C lB - lA - / W lA b sA sA / C sA b sA - / W t lA t lA",
    "B102 2:16x4+1:32x1 C lA sB T sP / C G H sP - / C t sA lA sA / W t lB - - / C - - lA - / C lA u - lA / C t u lA u / C - u u u",
    "B103 1:32x1+0:32x1 W G - - - / C H - - T / C lB lB - lP / W lA sA - I",
    "B104 1:32x1+0:32x1 C sA lA - G / W sA lA H lA / W u - - sA / W - - b u / C lB u lB - / C T sB - lB",
    "B105 1:32x1 W b - G - / W - sA T sA / W - sB - - / C lR - - sS / W lS T lA -",
    "B106 0:32x1+1:32x1 W G - - lA / W t sP H - / W - u lA sB / W lA sA - lA",
    "B107 1:32x1+0:32x1 W lA b G sA / C - lA lG H / W lA - lA lG / C lA sA - lA / W - - u -",
    "B108 - W lB lA b - / W lP lA sD - / W lB b sA I",
    "B109 4:4x3 C sP - sA G / W lA u lB - / C sP T - sA",
    "B110 0:32x1 W lA G lA lA / W - - lS sA / W u u sA sA / W - b u lB / C lA - sA - / W u - - lA / W - lC - -",
    "B111 - W lB - lS T / W lS - - T / W - sA sB lD / W - lB b lA / W - u - -",
    "B112 - C lA - t u / W lA b - u / C - sG I - / W T b - sA / C - b sB lB / C - lA b sA / W u lG - sS",
    "B113 2:16x5 C sB G sP lA / C lA - sB lS / W sP - - sP / W lA - T lD / C - lA lG T",
    "B114 2:16x3+0:32x1 C T - G lA / C sA H lA - / C lA lR - -",
    "B115 2b:16 W G lA lR - / C lB lB lB lB / W - lA - sA / C u - u lA / W u - lA lB",
    "B116 0:32x1+1:32x1 W lG b lA - / W G - lA lS / W - H lS -",
    "B117 2:16x3+4:16x1 C b lA - - / W G H - sB / C lA sA I - / W lA lB u T / C - sA sB lA",
    "B118 0:32x1+1:32x1 W - b G - / W - lA H - / W b - lR lA / C lA - sA lB / W - - lB sA / W lA - - t / W u lA sA u",
    "B119 1:32x1 W lA G - sB / W lA lA u - / C sS lA lA lA / C lA lG lA u / C T - lB - / W b sB lB - / C lS u sS -",
    "B120 4:4x1 W sA - G lA / C - sA - - / W lA sB sA - / W - lA lA lA",
    "B121 1:32x1+0:32x1 C sA lA b lA / W G u lA - / C - lB H - / C lA - lA - / W sA - lA u",
    "B122 0:32x1+1:32x1 C lA G H - / W u lA u - / W sA lS lA lA / W lA lA lG T / C sA sG - lA",
    "B123 0:32x1 C lB u b lA / C G lB u lB / W u - sA lA / W sB T lA lA",
    "B124 2:16x4+1:32x1 W lB sS - sS / C G lA lA sA / C H - - sB / W u sB - u / W sA - sB sS / W t lA sB lD / W - lA lR u / W sB lA lB sA",
    "B125 2c:3,4,16 W - - t lA / W G - - lA / W - lA T sB / W u lG - lA / W lD lA sS lA / C - b lA - / W t lA lB lB",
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
    printf("\nbus/bus-judgea\n");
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
        printf("Y %.4s c%d h%08x least %d %d %d", s, c, (unsigned)h, best[9], best[10], ch1 >= 0 ? best[11] : -1); const int nt = t < 4 ? t : 4; static uint8_t done[RUNS]; for (int r = 0; r < RUNS; r++) done[r] = 0;
        for (int r = 0; r < RUNS; r++) { if (done[r]) continue; printf(" | %d %d ", got[r][2], got[r][1]); if (ch1 >= 0) printf("%d", got[r][8]); else printf("-"); for (int i = 0; i < nt; i++) printf(" %d", got[r][3 + i]); printf(" @");
            for (int q = r; q < RUNS; q++) { if (done[q]) continue; int same = got[q][2] == got[r][2] && got[q][1] == got[r][1] && (ch1 < 0 || got[q][8] == got[r][8]); for (int i = 0; i < nt; i++) same = same && got[q][3 + i] == got[r][3 + i]; if (same) { done[q] = 1; printf("%02x", low[q]); } } }
        printf(stuck ? " STUCK\n" : "\n");
    }
    calibrate("behind");
    ch1 = ch2 = -1; w32(0x1F801814u, 0x04000000u); w16(0x1F801DAAu, cnt); w16(0x1F801104u, m0); w32(0x1F801824u, 0x80000000u); w32(0x1F8010F0u, dpcr); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nbus/bus-judgea: Done.\n");
    for (;;) VSync(0);
}
