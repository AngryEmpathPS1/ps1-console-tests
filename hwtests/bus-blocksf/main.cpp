/*
 * bus/bus-blocksf - 500 random blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-blocks's blocks, every run steered to its own place of the refresh, all of them printed (Y rows: numbers @ the bytes that gave them).
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> @<Timer 2's low byte at the first reading of the run that is printed> [STUCK: a channel never ended and was stopped; the row does not count]
 *   CAL before / middle / behind: eight cold lines of no-ops without a DMA, each of 256 runs as <low byte>:<first closing read>. The refresh comes every 256 cycles and Timer 2 wraps at 65,536, so the byte stands still against it as long as the program runs; from one start to the next it does not.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-blocksf --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE 0x1F801124u
#define RUNS 256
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
static uint8_t have[256];
static uint32_t nextByte(int r, const uint8_t* have) { static int m, back; if (r <= 256) { m = 0; back = 1; return r; } while (m < 256 && (have[m] || back > 12)) { m++; back = 1; } return m == 256 ? 0x1000u : (uint32_t)(m - back++) & 255u; }
__attribute__((noinline, aligned(16))) static void ceRun(const uint32_t* list, int count) {
    int top = 0, tn = 0;
    for (int b = 0; b < 256; b++) have[b] = 0;
    for (int r = 0; ; r++) {
        const uint32_t t = nextByte(r, have); if (t == 0x1000u) break;
        prep();
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        steer(t);
        ce_call(code, go[0], go[1]);
        if (ch1 >= 0) { const uint32_t a = 0x1F801088u + 16 * ch1, b = ch2 >= 0 ? 0x1F801088u + 16 * ch2 : a; if ((r32(a) | r32(b)) & 0x01000000u) { w32(a, 0); w32(b, 0); stuck = 1; } }
        if (!r) continue;
        const int at = (uint8_t)ce_out[0]; if (have[at]) continue; have[at] = 1; low[at] = (uint8_t)at;
        for (int i = 1; i < 8; i++) got[at][i] = (uint16_t)(ce_out[i] - ce_out[0]); got[at][8] = ch1 >= 0 ? (uint16_t)(ce_out[7] - ce_out[0]) : 0;
    }
    { int h = 0; while (h < 255 && !have[h]) h++; for (int b = 0; b < 256; b++) if (!have[b]) for (int i = 1; i < 9; i++) got[b][i] = got[h][i]; }   /* a byte never reached: not printed, and no number of its own */
    for (int r = 0; r < RUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < RUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][1] < got[top][1])) { tn = k; top = r; }
    }
    for (int i = 1; i < 9; i++) best[i] = got[top][i];
    lowb = low[top];
    for (int q = 0; q < 3; q++) { const int f = q == 2 ? 8 : 2 - q; uint16_t lo = 0xFFFF; for (int r = 0; r < RUNS; r++) if (got[r][f] < lo) lo = got[r][f]; best[9 + q] = lo; }   /* the least of the closing times and of the end */
}
/* the calibration's own loop: every byte of Timer 2 once. A run whose steering meets the refresh lands some cycles late, so a byte still missing is tried again from 1 to 12 cycles before it */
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
    printf("\nbus/bus-blocksf\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a <= 0xA40 && b >= 0x600 && b < 0xF40) break; }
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
        printf("Y %.4s c%d h%08x least %d %d %d", s, c, (unsigned)h, best[9], best[10], ch1 >= 0 ? best[11] : -1); const int nt = t < 4 ? t : 4; static uint8_t done[RUNS]; for (int r = 0; r < RUNS; r++) done[r] = !have[r];
        for (int r = 0; r < RUNS; r++) { if (done[r]) continue; printf(" | %d %d ", got[r][2], got[r][1]); if (ch1 >= 0) printf("%d", got[r][8]); else printf("-"); for (int i = 0; i < nt; i++) printf(" %d", got[r][3 + i]); printf(" @");
            for (int q = r; q < RUNS; q++) { if (done[q]) continue; int same = got[q][2] == got[r][2] && got[q][1] == got[r][1] && (ch1 < 0 || got[q][8] == got[r][8]); for (int i = 0; i < nt; i++) same = same && got[q][3 + i] == got[r][3 + i]; if (same) { done[q] = 1; printf("%02x", low[q]); } } }
        printf(stuck ? " STUCK\n" : "\n");
    }
    calibrate("behind");
    ch1 = ch2 = -1; w32(0x1F801814u, 0x04000000u); w16(0x1F801DAAu, cnt); w16(0x1F801104u, m0); w32(0x1F801824u, 0x80000000u); w32(0x1F8010F0u, dpcr); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nbus/bus-blocksf: Done.\n");
    for (;;) VSync(0);
}
