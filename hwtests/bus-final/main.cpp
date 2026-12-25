/*
 * bus/bus-final - 500 random blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. The judge's frame with the place of the refresh (blocks/frame2.js), rehearsed on the practice blocks.
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> @<Timer 2's low byte at the first reading of the run that is printed> [STUCK: a channel never ended and was stopped; the row does not count]
 *   CAL before / middle / behind: eight cold lines of no-ops without a DMA, each of 256 runs as <low byte>:<first closing read>. The refresh comes every 256 cycles and Timer 2 wraps at 65,536, so the byte stands still against it as long as the program runs; from one start to the next it does not.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-final --quiet=6000`.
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
#define CALRUNS 256   /* a calibration: every byte of Timer 2 once */
static int cal = 0, lowb; static uint16_t got[CALRUNS][9]; static uint8_t low[CALRUNS];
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
    lowb = low[top]; if (cal) { for (int r = 0; r < RUNS; r++) printf(" %d:%d", low[r], got[r][2]); printf("\n"); }
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < RUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
}
/* the calibration's own copy: every run steered */
__attribute__((noinline, aligned(16))) static void calRun(const uint32_t* list, int count) {
    int top = 0, tn = 0;
    for (int r = 0; r < CALRUNS + 1; r++) {
        prep();
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        steer((uint32_t)r);
        ce_call(code, go[0], go[1]);
        if (ch1 >= 0) { const uint32_t a = 0x1F801088u + 16 * ch1, b = ch2 >= 0 ? 0x1F801088u + 16 * ch2 : a; if ((r32(a) | r32(b)) & 0x01000000u) { w32(a, 0); w32(b, 0); stuck = 1; } }
        if (!r) continue;
        low[r - 1] = (uint8_t)ce_out[0];
        for (int i = 1; i < 8; i++) got[r - 1][i] = (uint16_t)(ce_out[i] - ce_out[0]); got[r - 1][8] = ch1 >= 0 ? (uint16_t)(ce_out[7] - ce_out[0]) : 0;
    }
    for (int r = 0; r < CALRUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < CALRUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][1] < got[top][1])) { tn = k; top = r; }
    }
    for (int i = 1; i < 9; i++) best[i] = got[top][i];
    lowb = low[top]; if (cal) { for (int r = 0; r < CALRUNS; r++) printf(" %d:%d", low[r], got[r][2]); printf("\n"); }
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < CALRUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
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
    "B126 - C sA - t lA / W sG lG - sA / W lS - - lA / W lA - lR b / C - - - lA / W - lA lA lA",
    "B127 2l:4x4+6:63 C - G - H / C sB lA lG - / W - lA sA sA / W - - sB lA",
    "B128 2:16x3+1:32x1 C b G H - / C - - b - / C sP - sA lA / C - lS lD lA / W T lA - u / C lB lA lA - / C lB - lP lB / C lA sA u lA",
    "B129 2l:3x4+6:63 W lA - G sB / W H - lA - / C lA sB - lG / W u sB u - / C lS lA b lA / W t lA - u / W sB lA lB lA / C lP lA lA -",
    "B130 1:32x1+0:32x1 C lA sA G sB / C H b lG - / C - lA T b / C sA b lA lB / W sA lB sA lB / W b lS t - / W I sB - sB / W - - lB lA",
    "B131 0:32x1+1:32x1 C G lB H - / C - - b - / C - sA lA - / C b lB lA lA / W - lB - sA",
    "B132 1:32x1+0:32x1 C G lA sA - / C lB H sB lB / W lG - lG -",
    "B133 2:16x5 C G sA lA lA / W T sA - sS / W - - T lA / W - - lB lA / C - - lA sA / W sA lS - lB / C b u b - / W u sA - t",
    "B134 2:16x4+1:32x1 W lB lA G H / W - - u lA / W lA lA - lA",
    "B135 1:32x1 C lA - lA t / C G - lA lB / W - lB - lS",
    "B136 0:32x1+1:32x1 C G lA u H / C sA lC - lC / W - b sA sB / C sA sA T u / C T - sA lA / W sA u sB - / W - - lC - / W lS - lA sG",
    "B137 2:8x6 W - - G - / C lB - lA sA / C lA u u sA",
    "B138 6:100 W - sA lR G / W - sS t lA / W b sA lA lA / W lA b sA - / W - lG sA - / C lA lR t sB",
    "B139 2b:200 C I - sA sA / W G lA - u / W lA u sP sB / W - - sA T",
    "B140 2l:7x9 W - - lG G / W - - u - / W lD - sA sD / C lA - T - / C lA sB - lA / W - u lB - / C u - - lA / C - lA t u",
    "B141 1:32x1 C lB lB G b / C lS - - lB / W sA lB sA sA / C sA lA - -",
    "B142 2:16x4+1:32x1 C lA sA lG G / C - - - lB / W lA H sP -",
    "B143 2:16x3 W sP - lA - / C G lS sB b / W u u t -",
    "B144 1:32x1 W sA lA G u / W - - sS - / W lA sG sP sA / C lB sA lD sA",
    "B145 2:8x5 W lR - G sA / W sP sP lA - / C sB u lB lB / W lA lA b - / W - - lB sB / W lB - b lC / W - lG T lS",
    "B146 - C b lB - lB / C u lA lB u / W u sS - - / W sA - u u",
    "B147 4:16x3 C lA G - T / W lG - lA - / W u sB - lA / C lG sA - lA / W b - u lA",
    "B148 0:32x1 W lA G sA b / C - lG lC u / W lS T lP - / C lA - u t",
    "B149 2l:4x4 W lG G lG - / W lA - - lP / W u lB sA lA / W - sA lA - / W lS - - lA / W lA - lS - / W - sA lG lB",
    "B150 - W lA - lB sA / C lB b sA - / C lA T - sA",
    "B151 0:32x1+1:32x1 W sA t G - / C sB - H sA / W lC b - - / W sG lA u -",
    "B152 0:32x1+1:32x1 W sB lA G lA / C H - - lA / C lB lA - lA / C lA - - - / C - sA - -",
    "B153 0:32x1+1:32x1 W sA sA G T / W T - lB - / W H lC lB b / C lA lA lA I / W - sB lA - / W u u - lA",
    "B154 2b:40 W lA sA lA lA / W G lA lA sA / C lG - sD lA / C sA - - sA",
    "B155 2:16x4+4:16x2 C lA u - G / C lA - H - / W - u u -",
    "B156 - C - sG - lA / C - lB sA - / W sA lS - sA",
    "B157 2:4x2 C lG - - G / C - b - u / W t - sB sB / C - u lD lG",
    "B158 2l:3x4+6:16 W G sD H lA / C sA lA T lB / W - lB lB b / W t lG sB lA / C - lA lA u",
    "B159 0:32x1+1:32x1 C - G lB lP / W H u - lB / W sA - b sA / W - sG - lA / W - - sA sG / W - - sA sB / C lG sA lB sA",
    "B160 - C b - - sB / W - lA u u / C - sD lA sA / W sA sA - -",
    "B161 2:16x3 C sD b sA - / W G sA lA - / W t - lA lA / W lS sA lA sB / W lB t lB t / W - lP - - / W - lA sA lB",
    "B162 2l:2x4+6:16 W - - - lA / W G lA T - / C lG lA H -",
    "B163 6:16 W - lA b G / C - - lA T / C sB - u sA / W lA sS - lA / C - - - sA / W lA T b - / W I u T -",
    "B164 1:32x1 C lG lA G lA / W - - T - / W lA lG - lA",
    "B165 0:32x1+1:32x1 C lA G lA H / W sG - lA lP / C lA - sA u / W lA sS - sS / W lA b lA lG / W - lA lA lB / W lA sG lS -",
    "B166 4:16x2+6:63 C lA sA - - / C G sP I - / C T - H -",
    "B167 0:32x1+1:32x1 W b lG G lA / C lA - lS t / C H - lA lA",
    "B168 4:16x3 C lP G sS u / W sD lA lA - / C T sB lB - / W lC T - lA / C sB - sA lS / W - lB u - / W - - - - / W u - lA sA",
    "B169 2:16x3+1:32x1 C t sA lA lA / W G lA H sS / W u b sB -",
    "B170 0:32x1+1:32x1 C lB - b G / W lB - u lS / W H - lA - / W T sB - lA / W t - - T / W lS sB u u / C lA - - -",
    "B171 4:16x2 C G lG lA lB / W lB - b T / W u sA - sA",
    "B172 2c:3,6,32 C lA lA G u / C lA b t lA / W - sB - lD / W lR u sS lA / C - u - lA",
    "B173 2l:3x4+6:16 W - lA sS G / W - lS H - / C u lA - T / W - - u lA / W sA b - lA / C - lA lP - / C - lA u sA",
    "B174 2:4x1 W G lA b lA / W sA t sB - / W I lA T -",
    "B175 0:32x1+1:32x1 W G lA - lG / C T - H b / W - sG - sA / W lS sA sB sP",
    "B176 2:4x2 W lA G lB u / W - u sA - / C b - lS sB / W - u sD - / C - sA lA lS",
    "B177 2:4x5 W lA - lA G / W lA T lA sA / W sA lG - t / W u sA b lS / W sA - I -",
    "B178 4:4x1 W - lB G lG / W lA lB lC sB / W u lA b - / W sA sS sB t / W lA - - - / W - b lA lR",
    "B179 2l:5x12 W lA - G sP / W - lA T lA / C lA - sA lA / W b - sB sA / C b - - u / W - sA sA - / C lA sA - - / W sA lA lS -",
    "B180 2:16x3+0:32x1 C G sA lA lA / C H - sA lB / C lA u lG lA / W lB - sP sB / W - lA u - / W - sP u lB / W u T - u / W lD lA - -",
    "B181 2l:3x4 C sA lA b G / C u lB - lB / C lA sA t - / C - lA lA - / W sA sA - u / C - lA sA - / W lB lC I lP",
    "B182 2:8x4 C lA - - G / W - - lA lG / C - T - lA / W u sA sA lA / W sA lA sB lA",
    "B183 2:16x4 C - sA - - / W G b lA - / W lG - lB lA / W - sB t u",
    "B184 2l:2x0 C G - T lA / W sA u lS lP / W lB - - lB / W - sB lA b / W lG T lA T / W u T lA sA / C - u - lB / C - I lA lA",
    "B185 2l:8x1 W G lA b - / W - lA lA sP / C u - lA - / C lG - lS T",
    "B186 0:32x1 W G lA b - / C b - - lA / C lA sA lB u / C lA - u lB / C sB sA sB sA / W sA lA - lB / W u - sS lB / W t lD - -",
    "B187 2l:2x0 W - t G lA / W lB lB lP lG / W b - u lB / C t lA lG - / C sA b - sD / W lS t - - / W lB - - lA / W - - u lA",
    "B188 2l:4x0 C lB sD G sB / C lB - I u / C lA u - lA / W - b - lA / C - - - - / C lR - - lA",
    "B189 2:16x4+1:32x1 C - lA b sA / C G T sA H / C lA sP u lS / W lB sA T sB",
    "B190 2:16x4+0:32x1 C b G sP - / C sB lB H lA / W lA - b t / W sA T lA - / C sA lG T lA",
    "B191 2b:200 W sP G T - / W sD lA - lA / W lB T b - / W b - - lD / C - u sB - / C - sA lB u",
    "B192 - C lA lA lA lB / W - sA sB - / W lB lA lA sB",
    "B193 - W - sA lA - / C sA u u - / W lS - u - / W b lA - lB / C - lA - - / W lA - - sA / C lA lG lB - / C - lA - lS",
    "B194 2l:2x1 C lA G lA - / W lA lA lA lA / C u - lA sB",
    "B195 0:32x1 W - lA u lA / W G lA - - / W - - lC sA / W - lA sB lB / C u u - - / W - T u b / C sA lG lG sS",
    "B196 1:32x1+0:32x1 C G - - H / W sB T - u / C lB I b lP / W lC sA lA lG / C u sA - lA / C T - - -",
    "B197 - W b - sA - / W - - I sA / W lB - - - / C lA - - sA",
    "B198 2:16x3+1:32x1 C lA G H - / C I sB - lA / W u - - u / W sB sA - sA / W - - b sP / W lA u lP lA",
    "B199 4:16x2+6:63 W sA lA T - / W G H - - / W - sB b lA / C u sA sB lB / W lB - sB u / W lA lA T sP / W - - lB u",
    "B200 2l:3x1 C I G lB sA / W sA lB lB - / W - - lA b / W sA t sA lB / W sA sB - lA / W T lA sA lA / W u lA sA lA / W - lB - lR",
    "B201 2:8x3 C - lC lR sB / W G lB - sB / C b lD sB - / C lG - - - / C sA lB - lA",
    "B202 0:32x1 C - G lS sA / C sB - lA lA / C - - - -",
    "B203 1:32x1+0:32x1 C - lB - G / C - lA lS H / W lA sA lS lS / W sG - - - / W sB b - lB",
    "B204 2b:100 W sA G lA b / W lA sA lS lA / C u - sB sA / W sB b - u / W sB lA - lA",
    "B205 2b:100 C lA T u u / C G b u u / C lA b t sA / C - sA sD lA / W u sA u lA / W - b - u",
    "B206 2c:2,0,32 C lA T - lA / C G - T lG / W - lA sA sA",
    "B207 2:4x2 W b - lA sA / W G sA lS sA / W lA - sA sA / C sB - lB - / W sS - lA sP / W T t lS sA / W lG - lB - / C u lS - lB",
    "B208 2:16x2+0:32x1 W b sB G lB / W lB lA H lB / C - lG lA lG / C u - lA -",
    "B209 0:32x1+1:32x1 W - G lA H / C - lC lR b / W sA t - lC / W - u sA -",
    "B210 1:32x1+0:32x1 C sS G H sB / C lD T lG b / W u lB u - / W - - sA - / C - sB lA lB",
    "B211 0:32x1+1:32x1 W lA - G u / W H lB lA lA / W T lA sA u / W sA b u - / C - lB - lG / W lB lA - T / C I lA u lA / W - T u u",
    "B212 2b:40 C lC sA lS lA / C G lA lA - / W - lA lA lA / C lA - T - / W - - - - / W lA b - sB / W b lA lG -",
    "B213 2:16x3+0:32x1 W lA lA G H / W sA lA lA - / C lC lA lA lA / W lG - sA - / W sB lB - lA / W - t I sS",
    "B214 4:8x2 W lA G - - / W t lA lA - / W u - - sA / C sB - u - / W sA lB - - / C - - u lA",
    "B215 - C sB - - - / W sA lA lA - / W lA u b - / W b - - sA",
    "B216 4:4x1 C - lA - G / C b sG sA - / C lR sA b - / W sA sA - - / W u lA b sA / W - lB sA - / C sA - u sS",
    "B217 2l:3x12 W - G lA lB / W sA lB - lB / C u lC lA -",
    "B218 2c:3,0,64 W G - sB lA / C lC lA sA lD / W u sA lS lA / W lA lB - lS / W T sB - -",
    "B219 2:4x4 W lB G u b / C - b - - / W - lS lR - / W sS u - -",
    "B220 1:32x1 W sB - lA G / C - T lB lA / W lA lB - sA",
    "B221 1:32x1+0:32x1 C lS sA G lB / W H sB lA lB / W lB - T lA / W - sA - lA / C - sA lA lG / C - sA lA T",
    "B222 4:4x2 C lB G lA sA / W b sA - lD / W T - sA sB / W - - t -",
    "B223 2l:5x12 W lA u G - / W sA lS sS t / W lA lB - b / C lC sB - u",
    "B224 2:16x3 W lB G lG lC / W - T lG sD / C - - - - / W - lA u - / W b lA lB u",
    "B225 - W - lA - - / W lA T lS u / C sA - - lB / C - - sA lA",
    "B226 1:32x1 C G lB lB lP / W lB lA lB sA / W - lS lA sA / W lA lD lA - / C - sA sA - / W u - - u",
    "B227 0:32x1+1:32x1 C G - - sP / W T lA H b / W - lA sA - / C - - lG lA / W T b - sA",
    "B228 - C lB T sA sB / C lA sD lA lA / C - sA sB T / W - lA - lA",
    "B229 2:16x2+0:32x1 W lA b T - / W G - lS sA / C H - lB sB / W lA lP sB sB",
    "B230 2:16x2+1:32x1 C sB - b G / W lB - lA H / C - T sB - / W - T T lA / C - sA lB lA",
    "B231 1:32x1 C G - - lA / C u lA lA lG / W lB - sA sA",
    "B232 4:4x3 W - lB - G / W - T - lB / W lB - - u",
    "B233 2:16x3 W b - T - / C G lA lA T / W lA u sB u / W lG lB - lS",
    "B234 2:16x3+4:16x2 C lA lA u - / W G T H - / W t t - lA / C - - u b / W sA sD - lR",
    "B235 6:100 C sB - G sP / W - lP u u / C lA b - u / W sB lB lA - / W lC sA u sB / W lA sA - - / W - lB lB -",
    "B236 2:16x6 C lB lA G lA / W lA u t lA / C lA lB - u / W lA b - - / W lA - b lA / C - - - - / C u lA T sS",
    "B237 2l:1x0 C - b - G / W - - sA lS / C b sA sP lA",
    "B238 2:8x6 W lA sS lA lB / W G sB T I / W T - lA lR",
    "B239 - W sA lP lA b / C lB sP lB sA / W u - lA lD / W lB b lB b / W - - lA - / W lA lB - - / W - lA u lB",
    "B240 - W lB - lA u / C lA lB lA lA / C - - sA lB / C lA - lB lP",
    "B241 2:16x3+0:32x1 W - lA G H / C - - - sA / C lB lD u lD / C sB sA sA b / W sA T - - / C u sA lA - / W - b lA - / C - sA lA lA",
    "B242 1:32x1+0:32x1 C - G sA - / C lR - b H / W lG u sB lA / W lA sG lS sB",
    "B243 2:16x3+4:16x2 W lR - u G / C lG b - - / W sB H lA lA / C lR T sA - / W u - lB - / W b lS - sA",
    "B244 2l:6x1 C lA G - sD / W lA - sA sA / C - - lA b / W lA - - - / C lA - - - / W lA u - -",
    "B245 2:16x3+0:32x1 C lA G u - / W lA - lA H / C lA lS lB t / W T - - -",
    "B246 - C - lG lA sA / W lG b - - / C sD - b - / C u - lA lA",
    "B247 2:8x5 C - G - lD / W lA lG t sA / C lB sB - lD / W sD sA - t / W lA lB lB - / C lA lA b lB / C T lA lA -",
    "B248 1:32x1+0:32x1 W sA lG u sG / W G u sA T / W u u H lB",
    "B249 2:16x3 W - - - G / W b lA u - / W - lB lB - / C - u lA lA / C u u lP sA / W b lA lA T / C - lB b u / W - - - lA",
    "B250 4:8x2 W b G - lA / C - u - - / W - u T sA / C lA t u T / C - lA sB lR / C - sP - lA / W - b - -",
    "B251 2:16x2+0:32x1 C sA sA T lS / W G - lA lP / W lA H lA sA / W lS b u I",
    "B252 2:8x2 C b G sB lA / W - - lA lA / W lA sP sA lB / W lB sB - u",
    "B253 1:32x1 W G lA I lP / C - - sA lA / C - u b lG / C lB u lG - / C T - lA - / W - - - lA / C b u u -",
    "B254 1:32x1+0:32x1 C lB G sA sA / C b lR u H / W lA lA lG lS / W lG u - T / W lA - lA sA",
    "B255 - W - lA lA lA / W lA - lA - / W - lB lA lA / W lR sA - sB / W lA lA sA - / C lA t lS -",
    "B256 - W b lA sA - / W b - b - / W lD b u sB / C lP lA b lB / W - lA - lS",
    "B257 4:4x2 W - b T t / C G - b - / W sA - sB - / C sD - lB sA / C - - - lP / W lS lB u lS",
    "B258 - W T lA T - / W lG lA - lB / W lA lD - lB / C lA lB lA sA / C - - lB sA / W - b - - / C lC - u lB / W T lG I lA",
    "B259 1:32x1+0:32x1 W t G H lS / C lC sA sG - / W - lG sA sA / C b - T u / C - u sA T / C lA sB lP - / W sA lP - lB / W lA - lA sB",
    "B260 2:16x5 C G - I sA / C - sA sA - / C T lA lA lB / W b sB T lA / W lA sS u T / C b sA u - / C - - lA -",
    "B261 4:16x2+6:63 W G lA H lA / C b lB - b / W - sA - sB",
    "B262 0:32x1+1:32x1 C sA G - sA / C - H lS b / W lB - I sA",
    "B263 2l:8x12 C lG lB G T / C u - b u / W - lA lA lB / C lB - - lC / W lA sA u lB / W lA lA - lA / C - T - lA / W sA sB - T",
    "B264 0:32x1+1:32x1 W lP - - G / C lS u - lP / C lB H sG - / W b - lA - / C u - - sA / W lB u - lB / W - - - sA",
    "B265 2:16x4+1:32x1 W lP lB lG T / W G b u H / W u T sB - / C u lA lA lA / W - I lD lA / W t sA lG - / W - sA - - / W lA lA lP -",
    "B266 0:32x1+1:32x1 W - lA lG u / C G lA H lD / W lA lA lB sG / W - - u lA",
    "B267 2l:1x12 W G lA lA sA / W T b sA - / W b sA sB - / W u lD lA lA / C t - lP -",
    "B268 - W lB u b - / W - - - b / W - lS lA b / W lB - - sA / W - sA u sA / W sA sA lA lC / W u u sA lA / W lA - - t",
    "B269 2l:2x0 C sD sA G sA / W - lD u - / C - b - lR / W lC - b u / W lA t sB - / W lP sA b - / W T - sA -",
    "B270 - C - lA - T / C - - - lA / W u - - - / W sG - - lA",
    "B271 2c:0,2,32 C G T lA sA / W lB lS - b / W - lG lB - / C t lS - - / W sD sS sA -",
    "B272 - W - sG lB - / W T - lA sA / W sA lS lA - / C lA T u - / C - - - lA / C lG u sA lS",
    "B273 2:16x4+1:32x1 W - lA lB lA / C G lP T H / W lB lA - sB / W T sA lA T / W - sA - lA",
    "B274 2l:4x1 W G lA sD - / W lB sA - u / C - b - sA / W b u - -",
    "B275 0:32x1+1:32x1 W - - G lA / W b lS lA lA / W H u lA lA / W - lS - T",
    "B276 1:32x1+0:32x1 C lA G u H / C - - lA lB / W T - lB lA / C - lD sA - / C - sS lA lG / W - b - u / W - lP lA -",
    "B277 6:200 W lA u G - / C u - sA - / C sA lP sA sA / W T sD t sA / W - lB sA - / C b T u - / C lA lC lA lB / W lA - lA T",
    "B278 2b:16 W lS sB sA b / W G - - - / W lA u T lA / W lA lA lG -",
    "B279 1:32x1 W sA lP lC G / W - lG - b / C lA lA sA lA / C lA lG lA -",
    "B280 0:32x1+1:32x1 W G lA t u / W lS lG H u / C b lA - lA / W lA - lS T",
    "B281 2:16x2+0:32x1 C lA - G lA / C u b H - / W - lA lA sA",
    "B282 6:8 W b G lA sA / C lC sA T - / C b lA lB lG / W b lA lR u / C sS lA lA u / C - T sB sD / C u lA sA -",
    "B283 - C - lB - b / W - b I b / C - sA - lA / C lB lB lB - / C - - - lA / W b T sA lA / W b lA - sA / C - u - -",
    "B284 2l:3x1 C G lA sB lA / C lA lS - - / C sB lA lA b / W lA lA b lA / C - sB u lA / W lB u lA u / W - lP - - / C lA - - -",
    "B285 0:32x1 W - lA G lA / W - T sA sB / W sP - sA lA",
    "B286 2l:1x0 W G b - - / W lB lA - lB / C - b - lR / W - I lA T / C sA sB - -",
    "B287 2l:8x5 W T lB lA - / C G sA lB - / W - lB - lA",
    "B288 4:16x2+6:16 W b sB - lP / W G b - - / W - lA H lA / C - u sB - / W lD lR - - / W T lB lB lB / W lS sA lB - / W lA lA - lA",
    "B289 2:16x5 W - - sB lA / C G sS - t / C sA t lA - / W - b lA - / W lA lB sB lG / C lA sA lA - / C t - - -",
    "B290 0:32x1+1:32x1 C G H lB - / C lB - - - / W t - - lC / C b lB u lA",
    "B291 4:16x2+6:63 C sB G sA lA / W H u sA lS / W T b lA sS / W - lB lA T",
    "B292 0:32x1+1:32x1 C G - - H / W - lA - T / C sA sB lA T / W b - lA u / W b lR lB -",
    "B293 2l:8x1 C - lA sA G / W - lA - lB / W - t u - / W lD sA T - / W lA - I sA / W - - sA u / C - - u sA / C u T - lG",
    "B294 2l:5x4 W - t G - / C T lA - u / W u lR u - / C lB lA lA sA / C T - - - / W b T lA I",
    "B295 - C sD T lA sA / W sB sA lA lA / W u lB sA - / W lA - sB lA / W u - - lG / C - - - lA",
    "B296 2b:16 W T - G t / W - - - sB / W - - - lA / W - lA b t / W - sA I - / C sA lD T sB / C sA lA - lA",
    "B297 4:4x2 W lA G - lA / C - lB sA - / W - sB lB lB",
    "B298 - C sA - T lB / W - - sA - / C lB sB lA sB",
    "B299 2l:5x12 W G lA T sB / C - I lA lA / W sD lB - - / W - T - lS / W lA u b lS / W - T sB -",
    "B300 2l:4x4 W lA G - - / C lD sA T b / C lA sD lA - / C - sA lA b / C - sA lA - / C sB sA - lG / W u sA lD - / C sP lA - lD",
    "B301 1:32x1+0:32x1 C sS sB - sA / C G b - H / W lA - u lG / C u b u sA / W lG lR lA - / W - sG - lG / C sB lA sA lB / C lA sA - -",
    "B302 0:32x1+1:32x1 W lA sG - G / C lG b u H / W lR lG - sS / C lA t - - / C sA - u T / W - - lA t",
    "B303 1:32x1 C sA - lA - / C G - sA - / C T lB lA sA / W lA T sB - / C sB lS lA u / C t - sS sA",
    "B304 - W lA b u T / C lG - - I / C u u - b / W lA lB lB - / W b lB sA sA / C b sB - lB",
    "B305 2l:3x4 W sA lA lA G / W sA u - lS / W - u lA lA / W sA sA - u / C lB sB b t / C u sA sD sB / W lA lG - t / W lG lA lA T",
    "B306 1:32x1+0:32x1 W lB - G H / W - - lP - / C - lA b sA / W T lA sB - / W lA b - lD",
    "B307 0:32x1+1:32x1 C - b - G / C lS t u - / W u H b lP / W - - u lA / W lB - lB lB / W - - lA lG / W lB u sS -",
    "B308 0:32x1+1:32x1 W - G - H / W lA t u sB / W lB t sA sA / W T lA lA u",
    "B309 4:16x2+6:16 C lA lB lA G / W u lB sA lA / W H - sB u / W lA lR sA u / C - I lA u",
    "B310 2:16x1 W lC - - lA / C G sA T sA / W - - - sA",
    "B311 4:16x2+6:16 C G lA - - / W - H - T / W T - sA - / W u sS - - / C - sB u - / W lA u sA t / C lD - - lB",
    "B312 2l:6x5 C sB - lA G / C b - - b / W lA - lA - / W u - lB sA / W - lB u b / W lB sB u u / W lB b lA b / W - sS T -",
    "B313 2l:5x4+6:63 C - sA - lS / W G lA t H / W lB - - u / W lB b T lB / W - lB b lA / W lS lS lA sA / W - lA lC T",
    "B314 2:16x3+4:16x2 W - lG - G / W - - lB - / W lB H u u",
    "B315 - W lA u - lA / C b - - lB / C T lA lA lA / W T sA sA sS / C I - - - / C u - lA - / W sS - u lA / W sA lR - sP",
    "B316 - C b - lP sA / W - u sA lB / C b u sG - / W - - - - / C - sA lR lA",
    "B317 2b:40 W G - lA - / W lB lS - - / C sB sA sB b / W lB b lA lA / W b - lA sD",
    "B318 2b:16 W lA t - G / C lB - b u / W lA lA lA lB / C - b T sP / W u - - lC / W sB sA b - / W - - - u",
    "B319 2:4x2 W G - sA - / C lA sA t lA / C u u lR lA / W sA lA - sP / C lS lA - lA / C T lR lA -",
    "B320 4:4x1 C lS - - u / W G - lB T / W - - - lA / W lA - - - / W lA u sD u / W - lA sG T / W - b lA -",
    "B321 0:32x1+1:32x1 W lA b - lA / C G lA - t / W H u - b / W lB - sB lS",
    "B322 2:16x4 C G - lG u / C sA sA lB - / W - sB u lA / C b u u - / W - lA u sB / W lB b sA sS / C lC lA lB sB",
    "B323 1:32x1 W - sA lB lA / W G - u sA / C lA lP sB lP / C u lA sA T / C - b lA sS / W - sA u - / C lA lA lA -",
    "B324 2:4x2 W - I G sA / W lA - lA - / C b - - lA / W - - b T / W - - - -",
    "B325 2:16x5 C G T u - / W u sA u b / C sA - lA - / W lA sS - t / W u sA t -",
    "B326 2l:1x1 W - G lA t / W lA lA - lP / W sB lS lG sA / W I lA - lA",
    "B327 4:16x3 C - lA sP G / C - u lP b / W - sB - sA / C I u sA -",
    "B328 2l:6x12 W lA - G b / W lB lA - sA / W sB sB - lA / W lD - lR sB / W T lA u sA / W u - lB lB / W - - lA lA / W u lB T lB",
    "B329 - W sS - - b / W - - - - / W lA sA sA - / W sA lA u u / C sA lB - - / W - - sA sA",
    "B330 2:4x3 W - lB G lP / W - lD sA lB / W - u b lA / W - u u b / W u - - lA / C - u lA - / W u lA - lA",
    "B331 - W - lA - - / C sB b u sB / W - - T lD / C T - lA u / C sS u - lA / W u - - lR",
    "B332 0:32x1+1:32x1 W b sA G lA / C H b sG u / C - - sP - / C - - lG lP / W lD sS b lA / C t sA lA T / W T - - lA",
    "B333 2l:2x4 W T lB G lA / W sS sB lA b / C - u lB lA / W lA lA sB - / W - - sA u / W b sA sS sA / W lA sA lA T / W lB sA lA -",
    "B334 2l:8x0 W lA - u - / C G u lP T / W - lC - u / W lA u lB - / W u sA sD -",
    "B335 2l:4x5 W sA lA - sA / W G u - sS / C lB b u lG / W lA lB lA - / W - lA - sS / W T lG T - / C lA lD lB u",
    "B336 2l:3x4+6:63 C - lA lA lA / W G - u - / W H u lA lA / W sA sA sA sA / C lA sA u -",
    "B337 - W - - lA - / W sA T sB u / W - lA lA - / W - lC sD sA / W lA - lP lA / W sA b lA sA",
    "B338 2l:2x4 C - - G - / W sA t - lG / C - lA sD - / W lA lB lA lS",
    "B339 2:16x3 W lA sA lA G / C u lA - lA / W lB sD lA lA",
    "B340 2:16x2+0:32x1 W T lA G - / C b H lS sS / W - lA sA lA / W b u u - / W - - sA lA / C b - b t / C sA sB lA -",
    "B341 1:32x1 W lR lB - lG / W G b lA u / W - sA T b / C u I lA u / C u lA - T / C lA - b - / W lD - I sA",
    "B342 1:32x1 W G b lA b / W sB u lB lC / C lG - lG lA / W lD u t lA / W - lA sB b / W u - sS -",
    "B343 0:32x1+1:32x1 W - lB lA - / W G - - - / W u H b T / W - sS lA - / W - lS lG lA",
    "B344 4:4x3 W sA - lB b / C G lB u lA / W b lA lA - / C T - T lA",
    "B345 0:32x1+1:32x1 W - sA G - / C T lA lA H / W - b t sA / C lA - sB lA / C t lB - sP / W - u - - / C lA lD lB u",
    "B346 - W lA lS lB I / C sA sA sA T / W sA lB - u",
    "B347 2:4x4 C lA - lB G / W sA lA - - / W sB lR lS - / C lA - sA - / C - sB lS sB / C lA lA sA t / W sA lB lA lA",
    "B348 0:32x1+1:32x1 W - sA b G / W H - lA lR / W b sA sA sA / W - sA lA - / W sB lA - lA / C lB u sB lA / W lR lB u T",
    "B349 - W b - lA lB / C - u lA u / W - - - sA / C T - - b / C lP lA - u / W b T lB lA",
    "B350 2:16x3+4:16x1 C lA G - H / C - sB t u / W sP sA sS u / W lD lA sA - / W sA - u -",
    "B351 2c:2,2,32 W lA - b - / C G lA - lA / C sA u sS sB / W T lR sB sB / W sB lA - -",
    "B352 1:32x1+0:32x1 W G lA H lA / W lA - b - / W lB lR lG lR",
    "B353 1:32x1 W G - - lB / W sA lA - lB / W sS - - - / C u b - T / C u - lB lR / W - lB - sB",
    "B354 1:32x1+0:32x1 W - G H - / W lA lA lP lB / W u lA sB lA / W lB u - u / W lA sB lP - / C T lC lG lS",
    "B355 2:4x3 W - lA lB lA / C G lA sA - / C sB t sA -",
    "B356 2l:7x5 C - lB sA sS / C G - sB lB / C lA b lA lA / C b T u u / C b lB lB u / C - lC sA -",
    "B357 1:32x1 C lC G lA lA / W lG u - u / C b - - sB",
    "B358 4:8x1 C sA lA u G / W - lB lB - / W - lA sS lB / W - - lS - / W I lA u lG / W lB lA lA sA / W lB lA I lA / W lA T - -",
    "B359 0:32x1+1:32x1 W - G H - / W lA lA lG sA / C lD u sB lA / W b sA sA - / W u lA b sA / W - lA - lB",
    "B360 2:16x2+1:32x1 W lA lB lB T / W G lS u H / W - - sA lA / W b - lA - / C - - sA lA / W b - b lS / C - sB - - / W - u lS sS",
    "B361 2b:40 C sA T G - / C lB sA u - / W - - sA u / W u - - I / C - - - - / W - lA T u / W u lA sB -",
    "B362 0:32x1 C G lA sP lS / W - - I lA / W lB b sB sA / W lA lA sB I / C - - lA sA / W T u lD sG",
    "B363 2l:3x5 W b lB G lA / W - lS - - / W - T T sD",
    "B364 2l:7x4 W sB lA lA - / W G - u lA / C lA sA - u / C lB T b I / C - sD - lC / C lA lB sA lA / C sB u u -",
    "B365 4:16x3 C sA - lA lB / W G - lA - / C lB lD - -",
    "B366 4:16x3 W G sA - lD / C - lG - u / W sB T sA lG / C - T u b / C u - u T / W lB - lG - / C lA u sA lA",
    "B367 2b:16 C lB G lS lA / C - u u sA / W lA t - - / C - - T lB / C lB sB b lA / W lB lA - -",
    "B368 0:32x1 W G sB lD sS / W b lB T - / W lA - lB sA / W - lD - u",
    "B369 2c:0,5,16 C - lS G sB / W - lA - sA / W sA - lA T / W - sA u - / W sA sA t - / W - sP lA -",
    "B370 2:16x4+4:16x2 C lA - G H / C lA b lB - / W sA lB t sA / C - lR lR lA",
    "B371 4:4x3 W G T lA - / W lA - - u / C lA lS u u / C sB sA lA u / C sA lA - lB / W lA - T - / C lA sA - -",
    "B372 1:32x1+0:32x1 C t b lA G / C u lS lA b / W u H lA u / C - lB u lA / W u - - lA / W lR lD b - / W T lS - u",
    "B373 6:200 W lA sA G - / W lC - - b / W t lA u - / C - - sA sB / C u sB sP lA",
    "B374 6:32 C - lA sB G / W - - - b / C sD sA sA -",
    "B375 4:8x3 W - - G T / C - T lB - / W lA - sA b / W u - sS b / C u T lD b / W lG lS lA -",
    "B376 2l:1x9 C - - b - / C G lB lB sA / W lB u - - / C b sA T lA / C - lB - b / W lA sA - T",
    "B377 0:32x1+1:32x1 C G - lA H / C sA u u - / C sG lB - b / C lA lA lA - / W - - lA sP / C lB lA sB lB / C - lR lB T",
    "B378 2:16x2+1:32x1 W lB lB sB b / C G lB H u / W T t lA T / C sB lP u - / W u b sA u / C sS t - lR / W lB u I T / C lB lD lA lA",
    "B379 - C t lA u u / C lA b - - / W sS sA - u / C - lA sA sA",
    "B380 1:32x1+0:32x1 W - lA T G / W sB b H - / W lA lD - T / W u - b lS / C lC - lB lA",
    "B381 2:16x3+1:32x1 C t - G lA / C lB H t u / W - - lA I / W b lB b - / W sS u sA lB / W b sS b lS / W T lB - lD",
    "B382 2:16x2+4:16x1 W T - - - / W G b sA - / W lG - H u / W lA b lA lC",
    "B383 - W sA - lP - / C - - lA - / W lA - lA -",
    "B384 2:16x6 W sB sA G lA / W u sB lA - / W lA lA lD t",
    "B385 - C - - b - / W lA lA lB lA / C lB b t lS / C sB lA T sA / W - lB sA lA / W lB b - - / W lA - b - / W lR T sA u",
    "B386 - C lB - lA u / C - sS sA lS / W lB T lB I",
    "B387 - C lA u u sB / W b sA - lA / C lA sA - lC / W b - lB - / C u - - u / W lS - T sG / C lA lD lA u / W - lA lA -",
    "B388 2l:3x4 W - G b lA / C lA lA lR lA / W - u T lS",
    "B389 6:200 W b lG lA G / W lS - - lA / W - - - - / W u u - -",
    "B390 0:32x1+1:32x1 W G lA H sB / W lA lB - t / C b - - lA / C lA u sB - / W lB sB u - / W lA b - lA",
    "B391 1:32x1+0:32x1 W - - lA lP / W G H lA lA / W lA - lS lG / W b u sB -",
    "B392 2l:2x0 W - - lA lA / W G - sA lA / W - lA - lB / C - - lA b / W I T lA - / W lA lA sA sA",
    "B393 - C - lA lA lA / C sG sA u T / W lD lG lG lA / C - sB u - / W sG lR sD lA",
    "B394 4:4x3 W lD G u lA / C b sD u sB / W lB lA lA sB / W lA - - lA / C lA sA T lS / W lC lA t u / C sA - - - / W - u - lA",
    "B395 0:32x1 C - T - - / C G - u sA / W u lC lA I / C sA lS lG - / W b lG b u / W lA sG u u",
    "B396 4:4x2 C - G b lA / W lA u lP sP / C u - b lB / C - lB sB - / C lR - - lA",
    "B397 2:16x3+1:32x1 W - lA lB G / C u - H lA / W b lA - lA",
    "B398 2b:200 W sB lA b - / W G - u lA / W b - - - / W t lA lB lS",
    "B399 2l:4x9 C lA - G - / C sA t - u / C I sA - t / W sA lB b sA / W lA sB sA lA / W b - - lA / C lA - T lA",
    "B400 6:100 W lA - lP G / C lA lA - sA / C - lA lB u / C lS lC - - / W - lA T - / W lA lA lP lA / W lC sA lB - / W lD - lB -",
    "B401 0:32x1+1:32x1 W lA G lA H / W lR lA sA sA / W lB lB I T / W lA lG u b / C lP sA lB t / W lR lA - lB / C - - lC sA",
    "B402 1:32x1 W t lB G lB / W T b lB - / W - sA lA sG / W lA b sA lB / W lA t lA lD / W sB - b T / W lD - b sA / W sB lA lR -",
    "B403 2l:7x9 C G lA lG - / W lB - lA lB / C sS - sA b / C lB - u u",
    "B404 2c:4,0,32 C G - - - / W - t - lA / C sA sA - lB / W t lB - b / C - - lA lA / C - - - -",
    "B405 2:16x6 C t lA G - / C - lA lA lA / C - - - lB / W lA lB sA lS / C lA - lA sA / C - sP u lG / W lB - - lB / C - - sA -",
    "B406 4:16x2+6:63 C - lA - b / C G sA lP T / W - - H - / W - sB u sG / C - sA lA -",
    "B407 2:16x5 W lA lA - sB / W G b lA lB / W u u lA b / C lG - sA - / W - - - sS / C lB - lA u / W lA - - sS / W b - - lA",
    "B408 2l:3x4+6:63 W G lB b H / W t lA lB - / W sB u - - / C - lP lA sA / C - - u lP",
    "B409 - W sA lA u u / W sA sB lA lA / W sA - - - / C u sB lA lA / W lG u - - / C - b sA sB",
    "B410 - W lA sA sA - / W T b lA sA / W - u lA lA / C - - - b / W lA u t T",
    "B411 2l:4x1 W sB G lG - / C lB - lA u / W sA - lA b / W lA lR - u",
    "B412 2l:3x5 W - sP - G / C lB b - sS / W lB - b sA / W lS - u sA / W - lA sA - / W lA sD u lA / W u T sA lA",
    "B413 2:16x4+0:32x1 W lA u lA G / C - H lS lB / C lA lA lA u / W sA sB u sA / C lA lB - - / W - u b sP / C u lB lP I / W b - lS lA",
    "B414 - W - sA - - / C b - - - / C lP lA sB - / W - u lG u / C u t lA - / W - sB u u",
    "B415 2:16x5 W G - sB sA / W T - T sP / C b lG lB -",
    "B416 4:16x2+6:16 W lB sD lB G / W b sB - H / W b lA T - / C b lA sA - / W - - lA -",
    "B417 2l:6x1 W lA - G lB / W - - lP - / C b - sB b / C - T u lB / W T - lA T / W - u lG lA / C lA u - sB / W lB lA - -",
    "B418 - W lA lA sD - / C sA sA - - / W lS - - lB / W b - sP sA / W sA - - lA",
    "B419 2:16x2+1:32x1 W t G t lS / W T - - H / W - lA sA u / W - lB sA b / C T sS - lG / W lA - sA lA / W sA lA lA -",
    "B420 0:32x1+1:32x1 W G sB - lA / W H lA lB lA / C b - sB lA / C lG - - - / W b lA lA lA / C T - lB - / W b lB lS - / W u - sP -",
    "B421 2l:5x12 W - b G lA / W lB sA b sB / C lG u sA lR / W sA b t - / W sA u lA sS / W - lA lB lB / C - lC lG lG / W lA u - -",
    "B422 1:32x1 C lA T - - / C G lA - u / W - lA - sA / W lA - sA lR / C lB - sA lG / W sS sB - lB / C - b lA lB / W - lG - lB",
    "B423 1:32x1+0:32x1 W - G lA - / W u H lB - / W - lA lA sB",
    "B424 2:16x5 C G sA - - / C lS - lS sA / W - lB - - / W sD - lB -",
    "B425 0:32x1+1:32x1 W sG lB G lA / C H lA u - / W sS - lA - / W T u lA sA",
    "B426 2:8x4 C sB lS G lA / W - lB lA T / W lA lB - sP / C - - b u / W - - lA lB / C T lA - lG / W sA u t -",
    "B427 2:16x2+1:32x1 C lB G sA - / W sB sB H lA / W - lA lA lG / C lA T lS sB",
    "B428 2l:5x4+6:16 C sA G - lA / W - sA H sA / W u lA u sA / W - lA t lA / C T lA - lA / W b lA - u / C sA lA lA - / C - lS lB -",
    "B429 0:32x1 W T t lB G / C sB - lB - / W b lB lA T / C b lR - lA / C u T lA sP",
    "B430 - W lA lC - - / C lA sA u - / W - b lR T / W lA u lG u / W - - u lB",
    "B431 2c:4,0,32 W I lA u - / W G - - - / W lB - b - / W lA u lA - / W lA lA lA - / C lP - I - / C - - sB - / W lA - lA -",
    "B432 4:16x2+6:16 W G T H lC / W t b - b / W sA u lB lA / W sA u lG -",
    "B433 1:32x1 W - lA - G / W lA lB - lR / W lA - lB sA / C sA lA lS lA / W - - lC sA / C sA u u lB",
    "B434 2l:2x1 W - G lA - / W - u b lA / W sD u - - / W lA - sB u / W sD u - sP / C - - - sA",
    "B435 0:32x1+1:32x1 C G - sS lA / W lD H sA - / W - lS lG T",
    "B436 1:32x1 C sA lG sG G / C - lA - lA / C T - lA - / W u - lB lD / C b - - u / W - - lR sB / W lD T u sA / C - lA lB T",
    "B437 2:16x3+1:32x1 W - lA G - / W H lA lS lB / W lA - sA u / W lA - - lB / C lA lA u -",
    "B438 2:16x4 C lB - - G / C lS lA lA u / W b - lC b / C lS u lA u / W - - lA lB / W sA - - lA",
    "B439 6:32 W lA sS lA T / W G t lB lA / C lA - b - / W - lA - - / W - b lB - / C u - sB lA / C t u lA lA",
    "B440 2l:4x4+6:63 C T T - - / W G sA H b / W - u u u",
    "B441 0:32x1+1:32x1 W - - lA G / C T sA H - / C u T - - / C - T lA lA",
    "B442 2:16x2+1:32x1 W sA G H sA / C lA - u lA / C sA sA - lG / W - - lD - / C u b u lR / W - - - - / W - u lA T",
    "B443 2:16x3+4:16x2 C lA G - u / W lA sA - H / C - lA lG lA / W - u sB sS / C - b u lA",
    "B444 2l:4x9 W G - lS lB / W lA t lC sS / C lS T - lG / C lB lB - sA",
    "B445 2l:5x12 C b sA G lA / W lA lG - lS / C - b - sA / W - lB - - / C sA - lA - / C - - sA sB / C sA lP - sB / C lG - - sA",
    "B446 2:8x3 C sA G lP - / C b - lA sB / W sA - - sA / C t lA lD - / W u sA sA b / C lA lA sB - / W sS - lA sA / W - t - T",
    "B447 2:16x4+4:16x2 W lB G - H / W lA - sA u / W sB lA - lA / W u - lB u / W lA - lA sA / W lA T lB u / C - - - lA",
    "B448 2l:3x1 W G lA lG - / C u - lA - / W - lC - lA / C - - - -",
    "B449 2:8x6 W G lB - lD / W - - sA sD / C lB - lA - / C lA lA - t / W u sA sA - / W - lA lA - / C t b lA sB",
    "B450 2:16x4+1:32x1 W G - lA H / W lP - lA I / W lB lP - u / C lA lC sP lB / W sB - t - / C b u - b / W - sA t u",
    "B451 0:32x1+1:32x1 C sB T - G / C sG sB sB lB / C - H sA lG / C - lA - lA / C lA t - u",
    "B452 1:32x1+0:32x1 W lB - G T / C u lA H lA / W t - - u / C lS lA lB lC / W lA lG T lB / W b lB sB - / W - lG u lB",
    "B453 0:32x1+1:32x1 W lA - G - / W sA sA lG H / W - - sA - / W - T - - / W lA lA T sG / C sA u lA sS",
    "B454 2:8x1 C lA u G lA / C - lA sB lB / W lA lS T - / W lB - sA lA / W - sA lA sA",
    "B455 0:32x1 W T G lC u / W - - lR T / W - sA - - / C sA b lB lA / W lB u sA sA / W sA lB u -",
    "B456 2l:1x0 W T sA - - / W G lA lG sA / C sA lB - - / C - - lB -",
    "B457 0:32x1+1:32x1 W - sA - sB / W G H lA lA / W lA lB - -",
    "B458 1:32x1+0:32x1 C - G - - / W - sA H lA / C lS - lA - / W - b u - / W - lD - sA / C u lA - lS / W sA b - lR",
    "B459 2l:6x5 W - lA - G / C - sA lB - / W lA - sA b / W lA b sA u / W lA lA sS -",
    "B460 2l:1x1 C lB lS G sA / C lA u b sA / W - lA lB t / C t - lB b / C - lB lB lA / W lA u lC sB / W - sA lS lA / W lD u lA -",
    "B461 2:16x4+4:16x2 C G - sA b / W lB - H - / W - b lS T / W lS u sB lB / W lA u u lA / C lP lA - - / C lC lG sA sB",
    "B462 - W lA sG lA lA / C - - T lA / W u - sA - / C - - u - / W u lA - lS / W lS u lB -",
    "B463 - W b lA - u / W lA lB b - / W - sP - lA / C lB sA u T / W - - sA - / W lB T - -",
    "B464 - C b lA b lB / W lA lA u - / C T I lR sA / W - lA - u / W lA u - sA / C b - lS sA / W - - lA sA / C - sD lA T",
    "B465 2:8x5 C lA u G - / W - - lA sA / C lB u sA - / C - lA lB lC / W - lB - - / W - - - lA",
    "B466 2l:4x0 W b lA - G / C sA sA - b / W u sA lA lA",
    "B467 1:32x1+0:32x1 W G lR u lA / W - - H - / C lR - - sB / C sB b - -",
    "B468 2:16x3+1:32x1 W G lB sA lC / C H b lS - / C lA lB - sA / C lB lG lA sA / W lC lA sB sB / W lG lA lS - / C sA I lG - / W sP lA sB lA",
    "B469 - C - - - lA / W b - lA lB / C u - lS sG / C - - sB - / C sB sA - lB / W lB sP lB -",
    "B470 - W b lG lA - / C lP lA - lR / C - sB lG lA",
    "B471 2:16x2+1:32x1 W T lA G sA / W u H - b / W lA lB lB u / W lA sA lB lA / W - lA sB lB",
    "B472 2:16x2+1:32x1 C lA - G sB / W - lA lC - / C H lA lS u",
    "B473 2l:2x1 W - lA - G / C sA sD u - / W lD - lA lA / W sA lR - - / C - u I - / C sS lS lA I / C lA lA b lR / C sA sB u lB",
    "B474 1:32x1+0:32x1 C G - lB I / C lG H lG - / W lB - - lA / W b - u - / C lA - sA lC / C lA lP lD lC / C sA lB - lA",
    "B475 - C lA lA - sA / W - lB u lA / W - - lA -",
    "B476 0:32x1+1:32x1 W sA G lA - / W sA H - - / W lA - u u / C - - lA T / W - u - sA",
    "B477 2l:7x1 W G lA T b / C lA lB sA lA / W lA - - lG / W lA b - b / C lA - lB u",
    "B478 - C b lA u t / C sB b u lA / C lA sA I - / W lA - - lA",
    "B479 2:16x2+4:16x2 W lA - G H / W b sA u lA / W sB I u - / C - b t - / C sA lA b sB / W lA lA - u / W sB - sS -",
    "B480 2:4x3 W lC sP G u / W lA lG u sB / C b - lA lB / W sB - - t / W lD - lS b / C - sD - - / W lG lB T - / C - sA - lA",
    "B481 4:16x3 C - b G - / W lA - lA lA / C - b u lB",
    "B482 2:16x4+4:16x2 W sA lC - G / C - lR - b / W u H u - / W sA - lA lB / C u - sA -",
    "B483 2l:2x9 C I lG u G / W lA lS sB lA / W - - u - / C lA sB lA -",
    "B484 - W - - lB b / W lB - u lA / W T - - - / C - lB lB lB",
    "B485 0:32x1+1:32x1 W t - G b / W lB b u lB / W H sB sA - / W u u I sB / C - lA lB u / C lG sA - lD / W lB sA - lA / W u lA u -",
    "B486 - C lA lA - lA / C - - u lB / C T lB - u / C - - u - / W b - lC lA",
    "B487 2b:40 C - G lA b / W sB lS T - / C T u sB b / C lA lA - lA / W sS - - - / W - u lA u / W T lS lR lS",
    "B488 - C lA lG sA lA / C u sB sA - / C - lP - lA",
    "B489 2:16x3+0:32x1 C T G lB H / W - - - - / W lA t - -",
    "B490 6:100 W G sA T - / W lA lB u - / W lD lA lA lA / C - lA b lA / W lB - - - / W lG lA sS - / C lA u lA u / W u lS sB t",
    "B491 1:32x1 W - lB - G / C t lB lA - / C - lA sA I / C lB lB u - / C T lB lA lB / W - T lA sB / W u - - lR",
    "B492 - W lA - - u / W sA - - b / C lA lA u sA / W u lB - T / C - lA - -",
    "B493 2l:5x4+6:16 W lP sB G I / C lA sA H T / W - - sP lG / W T lR b - / W b sA - sA / W u lA sB sA",
    "B494 4:16x2+6:16 C - G H - / C lA - sB lA / C - sA lA lA / W lB - u b / C sB sA - sB / W b - b sB / C I lA - u / W lP lA T -",
    "B495 2:16x2 W sB lA - lG / W G I sA lB / W - sA lA sA / W u - T -",
    "B496 4:4x2 C sA lA G sA / C lR sB u b / W - lA sA sA / C - sA T - / W - lB u -",
    "B497 2l:5x4+6:63 C lG lS u G / W - - T lA / C H b - lA / W - lR b - / C t I - - / W sA - - sB / W sA sP sA lS / C t - - t",
    "B498 2b:16 C G lA - - / W - sA - - / W lB u u -",
    "B499 2:16x3+0:32x1 W G lA - H / C - b u - / W - - lB sA",
    "B500 2:16x2+4:16x1 W lA lS G - / W H u b - / C u - sB - / W b lA - sA",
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
    printf("\nbus/bus-final\n");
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
    printf("\nbus/bus-final: Done.\n");
    for (;;) VSync(0);
}
