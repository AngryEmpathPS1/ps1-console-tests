/*
 * bus/bus-blocksa - 500 random blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-blocks's blocks, every run steered to its own place of the refresh, all of them printed (Y rows: numbers @ the bytes that gave them).
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> @<Timer 2's low byte at the first reading of the run that is printed> [STUCK: a channel never ended and was stopped; the row does not count]
 *   CAL before / middle / behind: eight cold lines of no-ops without a DMA, each of 256 runs as <low byte>:<first closing read>. The refresh comes every 256 cycles and Timer 2 wraps at 65,536, so the byte stands still against it as long as the program runs; from one start to the next it does not.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-blocksa --quiet=6000`.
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
    printf("\nbus/bus-blocksa\n");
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
    printf("\nbus/bus-blocksa: Done.\n");
    for (;;) VSync(0);
}
