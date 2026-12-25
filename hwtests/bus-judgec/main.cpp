/*
 * bus/bus-judgec - 500 random blocks where CPU loads and stores, device ports, line fills and one or two DMA channels want main RAM at once. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-judge's blocks, every run steered to its own place of the refresh, all of them printed (Y rows: numbers @ the bytes that gave them).
 *
 * WHAT IT DOES. cold-blocks' harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read, and the least.
 *   B<number> <DMA> <lines>. DMA: - none; 6:<words> an ordering-table clear; 2:<size>x<blocks> GP0 no-ops to the GPU; 2b:<words> the same as one burst; 2c:<d>,<w>,<words> chopped, windows of 2^d words and 2^w cycles; 2l:<nodes>x<words> a linked list of GP0 no-ops; 4:<size>x<blocks> to sound RAM; 0:32x1 a table to the MDEC; 1:32x1 a block out of the MDEC, 32 decoded words waiting; two with + (0:32x1+1:32x1: padding in, decoded words out).
 *   A line of four words, C cold / W cached: - no-op; G / H the store that starts the first / second channel; lA lB lw from RAM page A / B; sA sB sw to it; lS sS scratchpad; T lhu Timer 2; I lhu I_STAT; t sh to Timer 0's target; lD sD DMA1's address; lG GPUSTAT; sG a GP0 no-op; lP SPUSTAT;
 *   sP voice 23's volume; lC the CD's index register; lR a BIOS word; u an or that reads the register loaded last; b a taken branch to two words on.
 *   A line of output: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> <all channels idle, polled from the close on, a turn about 14 cycles; - without a DMA> least <the same three> | <the block's own Timer 2 reads, four at most> @<Timer 2's low byte at the first reading of the run that is printed> [STUCK: a channel never ended and was stopped; the row does not count]
 *   CAL before / middle / behind: eight cold lines of no-ops without a DMA, each of 160 runs as <low byte>:<first closing read>. The refresh comes every 256 cycles and Timer 2 wraps at 65,536, so the byte stands still against it as long as the program runs; from one start to the next it does not.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-judgec --quiet=6000`.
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
    printf("\nbus/bus-judgec\n");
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
    printf("\nbus/bus-judgec: Done.\n");
    for (;;) VSync(0);
}
