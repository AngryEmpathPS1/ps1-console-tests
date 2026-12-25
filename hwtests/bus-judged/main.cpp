/*
 * bus/bus-judged - 500 random blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-judge's blocks, every run steered to its own place of the refresh, all of them printed (Y rows: numbers @ the bytes that gave them).
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> @<Timer 2's low byte at the first reading of the run that is printed> [STUCK: a channel never ended and was stopped; the row does not count]
 *   CAL before / middle / behind: eight cold lines of no-ops without a DMA, each of 160 runs as <low byte>:<first closing read>. The refresh comes every 256 cycles and Timer 2 wraps at 65,536, so the byte stands still against it as long as the program runs; from one start to the next it does not.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-judged --quiet=6000`.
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
    printf("\nbus/bus-judged\n");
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
    printf("\nbus/bus-judged: Done.\n");
    for (;;) VSync(0);
}
