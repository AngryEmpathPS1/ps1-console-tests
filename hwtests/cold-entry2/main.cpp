/*
 * cpu/cold-entry2 - 192 blocks of cold and cached lines nobody's model had seen. (2026-12-23, the cold-io session, AngryEmpath's project.)
 *
 * WHY. The blocks were chosen, and their checksum committed, before anyone fitted a model to cold-entry (experiments/coldio/entry/HELDOUT.md); four models' answers were committed before any console ran them.
 *
 * WHAT IT DOES. cold-entry's harness: interrupts off, Timer 2 at the system clock, no disc; three cold lines of no-ops, eight cached lines with the first Timer 2 read in the last, the block, a close; the most common of 160 runs, less the first read.
 *   A block is lines of four words, C cold / W cached: - no-op; lA lB lw from RAM page A / B; sA sB sw to it; T lhu Timer 2; I lhu I_STAT; sS lS sw / lw scratchpad; u an or that reads the register loaded last; t sh to Timer 0's target.
 *   lA lB I lS load t0..t5 in turn, T the first four times a1 a2 a3 t6, later ones as the other loads.
 *   A line: X <block> c<close> h<checksum of the words and cold flags> <first closing read> <second> | <the block's own Timer 2 reads, four at most>
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js cold-entry2 --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE 0x1F801124u
#define RUNS 160
enum { LUI = 0x0F, LW = 0x23, LHU = 0x25, SW = 0x2B, SH = 0x29, LWC2 = 0x32, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16, S1 = 17, S2 = 18, S3 = 19, S4 = 20, T8 = 24, T9 = 25 };
extern "C" { void ce_flush(void); void ce_call(void* code); void ce_cu2(void); extern uint32_t ce_out[8]; extern uint8_t ce_data[]; }
/* the registers a block finds: s0 data A, s3 data B (another DRAM page), s1 the scratchpad, s2 1F801000h, s4 the BIOS, t9 the results; t8 the way back */
__asm__(".text\n.set push\n.set noreorder\n.set noat\n"
    ".global ce_flush\nce_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
    ".global ce_cu2\nce_cu2:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n"
    ".balign 16\n.global ce_call\nce_call:\n  addiu $sp, $sp, -32\n  sw $ra, 0($sp)\n  sw $s0, 4($sp)\n  sw $s1, 8($sp)\n  sw $s2, 12($sp)\n  sw $s3, 16($sp)\n  sw $s4, 20($sp)\n"
    "  lui $s0, %hi(ce_data)\n  addiu $s0, $s0, %lo(ce_data)\n  lui $s3, 1\n  addiu $s3, $s3, -32768\n  addu $s3, $s3, $s0\n  lui $s1, 0x1F80\n  lui $s2, 0x1F80\n  ori $s2, $s2, 0x1000\n  lui $s4, 0x9FC0\n  lui $t9, %hi(ce_out)\n  addiu $t9, $t9, %lo(ce_out)\n"
    "  li $t0, 24\n1:\n  bnez $t0, 1b\n  addiu $t0, $t0, -1\n  jalr $t8, $a0\n  nop\n"
    "  lw $ra, 0($sp)\n  lw $s0, 4($sp)\n  lw $s1, 8($sp)\n  lw $s2, 12($sp)\n  lw $s3, 16($sp)\n  lw $s4, 20($sp)\n  jr $ra\n  addiu $sp, $sp, 32\n.set pop\n"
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
    line(1); line(0, I(SW, T9, V0, 0), I(SW, T9, V1, 4), I(SW, T9, A0, 8), I(SW, T9, A1, 12)); line(0, I(SW, T9, A2, 16), I(SW, T9, A3, 20), I(SW, T9, T6, 24), I(SW, T9, T7, 28)); line(0, R(T8, 0, 0, 0x08));
}
static uint16_t best[8];
__attribute__((noinline, aligned(16))) static void ceRun(const uint32_t* list, int count) {
    static uint16_t got[RUNS][8]; int top = 0, tn = 0;
    for (int r = 0; r < RUNS + 1; r++) {
        if (r) { for (int i = 0; i < count; i++) ((Fn)list[i])(); }   /* r 0 only brings the lines in */
        for (volatile int z = 0; z < (r & 31); z++) {}
        ce_call(code);
        if (!r) continue;
        for (int i = 1; i < 8; i++) got[r - 1][i] = (uint16_t)(ce_out[i] - ce_out[0]);
    }
    for (int r = 0; r < RUNS; r++) {   /* the most common pair of closing times; of two as common, the shorter */
        int k = 0; for (int q = 0; q < RUNS; q++) k += got[q][1] == got[r][1] && got[q][2] == got[r][2];
        if (k > tn || (k == tn && got[r][1] < got[top][1])) { tn = k; top = r; }
    }
    for (int i = 1; i < 8; i++) best[i] = got[top][i];
}
static void run() {
    static uint32_t list[128]; int c = 0;
    for (int i = 0; i < n >> 2; i++) { alias[4 * i] = R(31, 0, 0, 0x08); alias[4 * i + 1] = alias[4 * i + 2] = alias[4 * i + 3] = 0; if (cold[i]) list[c++] = (uint32_t)(alias + 4 * i); }
    ce_flush();
    ceRun(list, c);
}
static const char* const X[] = {
    "D01 W - - I - / C",
    "D02 W - - - I / C",
    "D03 W - I - T / C",
    "D04 W I - - T / C",
    "D05 W - - I u / C",
    "D06 W - - lA u / C",
    "D07 W - lA - u / C",
    "D08 W sA sB sA lA / C",
    "D09 W sA sB sA sB / C sA - - -",
    "D10 W sA sB - - / C - - - lA",
    "D11 W sA sA sA sA / C",
    "D12 W sA - - T / C",
    "D13 W sA sB - T / C",
    "D14 W sA sB sA T / C",
    "D15 C - - - lA / W / C - - - lA / C",
    "D16 C - - - lA / W / W / C - - - lA / C",
    "D17 C - - - I / W / C - - - I / C",
    "D18 C - - - I / W / W - T - - / C",
    "D19 C sA sB sA sB / C / C",
    "D20 C sA sB sA sB / W / C",
    "D21 C sA sB sA sB / W - - - T / C",
    "D22 C - - - lA / C - - - lA / C - - - lA / C",
    "D23 C - - lA lA / C - - lA lA / C",
    "D24 C - lA - lA / C - lA - lA / C",
    "D25 C - lA lA u / C",
    "D26 C lA lA u - / C",
    "D27 C - lA lA u / W / C",
    "D28 C - lA lB u / C",
    "D29 C - I lA u / C",
    "D30 C - lA I u / C",
    "D31 W - - t T / C",
    "D32 W - - sS T / C",
    "R001 C - T lB t / W sA lB sS t / W lS lS I lB / C - sA u lB / C",
    "R002 W - lS - T / W lB - T T / W u lA - - / C T lS sA sS / C",
    "R003 W sS t sB lA / W u sB lS - / C u sB T - / C",
    "R004 C t I T sS / W lS sS - T / C",
    "R005 C - sA lA u / C T lA t - / W sA lA u u / C lA T - - / C",
    "R006 W sA T lS - / W sA t sA lA / W T - - T / C",
    "R007 C lA sA - lS / C u - sA u / C u u sA lA / C",
    "R008 W t sA lA t / C T sS lB sA / C - u T sB / C",
    "R009 W sB sS sS t / W - T lA - / W lS lA lS - / C",
    "R010 C sB - - sS / W I sA - u / C",
    "R011 C - I lA I / C u sS sB - / C",
    "R012 C sA - - lB / W lS lA lS t / W sA - sS - / C",
    "R013 C lA - - lB / C sS I sB lA / C sB t I lB / C sB sS sA lB / C - - - - / C",
    "R014 C t - sA lA / C sS lA t sS / W T - lS u / C",
    "R015 C sB lA T sB / C lS T - lS / C lS - lB u / C",
    "R016 W lB lB t sA / C - I sA T / C u sB sA - / C lA - lA sA / C",
    "R017 W lA u sB - / C lS sA - T / C - T sA lB / C - sB sS lS / C",
    "R018 C I u lB t / W lB lA lA - / W sA u - - / C",
    "R019 C lS - I - / C sS - t u / C u t sB - / C sA lB lA sA / C - sS - lS / C",
    "R020 C sS t lA lS / W - sA sA lA / C",
    "R021 C sA lB u - / W lA u u t / C",
    "R022 C sS sS lS lB / W sS u - sB / W sA lB I u / W - T sA - / C",
    "R023 W sA sS lA lS / W sA I - u / C lA sA t lB / C",
    "R024 W lA lB lA sA / C u I I lA / W lA lB lS sA / C - sA u sB / C lB - u lS / C",
    "R025 W t - - - / C - - sB T / C",
    "R026 W - - lS t / C T lB - sA / W sA I sS lA / C",
    "R027 C - I - I / C sA sA t - / C lS sA sB lA / C",
    "R028 W sA sS T lS / C sB u - lB / C - - sS lB / C",
    "R029 W I T u lA / C sB lA sS u / C sA T t sB / C",
    "R030 C lA - lA - / C sA lS I - / W u I T sS / C",
    "R031 W lB u lS sS / C u lB I lS / C",
    "R032 C - sA sB I / C sA T - u / C",
    "R033 W lA lA t u / W I sB - - / W lB lS T lS / C",
    "R034 C t lS sS - / W lA sB sA lB / C lB u - T / C u sB lB - / C",
    "R035 C sA sA - - / W - T I t / C - u - lB / C - u lA sA / C u I - sA / C",
    "R036 C sB I t t / C - t sA u / C u - T u / C sA - sB sS / C",
    "R037 W I - T sS / C lA sB - sA / C",
    "R038 C sA t - sB / C - sS - - / C t T sS t / W - lA u sS / W T T T I / C",
    "R039 W sS - - lA / C lA sB u - / C I sB u sA / C lB sS - - / C",
    "R040 C - - - lA / W lA - - - / C sA u sA - / C lA - - - / C I - lA sA / C",
    "R041 C lA - sB lS / C sS - sA T / C",
    "R042 C I - t - / C sS sB - u / W - t - lS / C T lA - sA / C",
    "R043 W sS - - lB / C sA sS I u / W sA I sA t / C - sB sA T / W lA - lA u / C",
    "R044 W lS u lA u / W sB u - lB / W u T lA - / C",
    "R045 C T lA sS lS / C - lA sA u / C lA - - u / W - sB - - / C",
    "R046 C - sS t T / C t u lB lA / W - - u t / C lA u - sA / C",
    "R047 C lS - lS T / C lB lS u lA / C",
    "R048 W t sS sA sA / W I sA sA - / C u u t lA / W u - lA - / C",
    "R049 W lS - - - / W lB - - sS / C - T lS u / C",
    "R050 W I - u t / W sS I I t / C",
    "R051 W sB sS - - / C sA sS sA lB / C",
    "R052 W lA sA - T / C u u - - / W lS lA lA lA / C lS I sS - / C",
    "R053 C I T I I / W sA u sB - / C I lS sB - / C sB - u u / C",
    "R054 C - sB lB - / W sB - lS u / W lA sA sB sS / C lB - u sB / C u - lB sA / C",
    "R055 W sA - sA lA / W t - u lA / C lS - T - / C lB u lA t / C",
    "R056 W - - - I / C - lA - - / W T - - sS / W sA sB sA - / C u u u t / C",
    "R057 C lA t sA - / W sA - lS - / C",
    "R058 W I sB u lS / C t - lS - / C lS lB u lB / C sA lA sS - / W u u - u / C",
    "R059 C T lA sA u / C sS sA sS - / W u sA u I / C",
    "R060 C sS lA sA - / C sA sA u sS / C",
    "R061 C I sS sB - / C t lS - - / C lA lS I lS / W lA I - lA / C - I sA lA / C",
    "R062 C I - - - / C lA sA u sS / C sB u sA u / C",
    "R063 C sA lA lA I / W u - lA - / C sS lB - - / W I - t lS / C",
    "R064 W sS sA lB lA / W lB t - I / C u lA - u / C - lS - lB / C",
    "R065 C - lS lA - / C sS sA lB sB / C sA sA sA sA / C - - sB T / C - - lS sA / C",
    "R066 C - lB sS - / W lS - sA T / C - sA lS u / C",
    "R067 W lA u lS sS / W sA sS sS T / C - - sA u / W sB lA lA u / W u sB I u / C",
    "R068 C lA sA - sA / W lS sS lS sB / C",
    "R069 C sS t sS lB / C - u lS u / C",
    "R070 W sA - sS lS / C - - I T / C lA t sA t / C - - t - / C T lB sB lS / C",
    "R071 C - t sA T / W u lS lA - / C",
    "R072 W lA u T I / C t lA I sA / C T - sS t / C",
    "R073 C - - t sS / C lA I - - / C I - I sA / C sS sA u lB / W u - I - / C",
    "R074 W sB I - sA / C u u T u / C",
    "R075 C sA lA lS u / C - lA lA lA / C",
    "R076 C sA lB lA T / C u t - u / W - - - lB / W - - sB - / C - lA sS - / C",
    "R077 C lS - sA lB / C - lS lA lA / C",
    "R078 W - t lA u / C u sA - u / C - - - sA / C lA lS sA lB / C - I - lB / C",
    "R079 W - lB lA I / W I u u u / C sS sA sA lB / C - lS lA I / C T lA lS sS / C",
    "R080 C sA - - - / C - sB - - / C T - lA lS / C",
    "R081 W lA lB - T / W lA - - lB / W I - - lS / W sS lS sA - / W I T u u / C",
    "R082 C lA lA sS - / W T I u - / C sA sB T - / C - sA - - / C",
    "R083 C T sA u - / C u u sA lB / W sS lB lA u / W - sB u u / C",
    "R084 C - lB lB lB / W - - T lS / C lS sA - lA / C",
    "R085 C sB lA sA - / W T sB u - / C sB - lA - / C",
    "R086 C - - - lS / C sB lS - I / C lA lS lS t / C",
    "R087 C lS I lB - / W - t u u / C",
    "R088 W - - - - / C lA - lS u / C",
    "R089 W lS - sA lA / W lA - u sA / C",
    "R090 W sA T sB t / W - T lA - / W u sA sA - / C",
    "R091 C - lA sB lA / W sA sA lB - / C I I lA T / C",
    "R092 C - lB lB T / W u sA u T / C sB I - t / C",
    "R093 C - - - lB / C t sB T sB / C",
    "R094 C - lA - - / W lA sA lS - / W I - - sA / C",
    "R095 C - sA - lB / W sS sA u sB / W I sB sA - / W I - - lS / W - - sA sB / C",
    "R096 C - lB T sA / C t sA sA - / C",
    "R097 W sB - sB lA / W lB sA - lA / C - - T t / C lA u lA sB / C",
    "R098 C - T sA T / C - t lA sA / C sB lS - I / C - lB u u / C",
    "R099 C - lA lB T / C sA u I - / W - sA T sS / C u T sA t / C",
    "R100 W sS lA sB sA / C u lS lS - / C",
    "R101 C lA lA T - / W - lA lA T / C sB - I u / C t I - - / C T - - T / C",
    "R102 W sB T - lA / C - - - sB / C",
    "R103 C lA - I sA / W t - sA sB / C",
    "R104 W - lA sA - / W lA - sB sA / C",
    "R105 C sS lS lA u / C - lA I lB / C - - T sA / C",
    "R106 C lA lA sA u / W I sS sA sA / C T sA sS sB / C",
    "R107 C - lA lA u / W sA sS sS T / W sB lB t u / C - lS lS - / W sA lA sA sB / C",
    "R108 W - lA u - / C u sA sS - / C lS - T - / C",
    "R109 W lS - u lA / C - - t T / C sS I - t / C",
    "R110 W lB u u u / C - T sA u / C - lA sS t / W sS - - lB / C",
    "R111 C sA I sS u / W lS I u - / C",
    "R112 C - - - lS / C u - - sA / C T - lB sB / W lB sS sA u / C",
    "R113 C sS sA - lS / W lB sB u sB / C lS lA t - / C",
    "R114 C - - lA T / W t I - u / W t - T u / C sS T sA - / C",
    "R115 C - - - lS / C - u - lA / C sS sS lA lS / W lS - - - / C sA - t - / C",
    "R116 C sB T lB t / C sS sA - sA / C lA - lA lA / C",
    "R117 C I sS lA u / W sS lS sB lA / W sA sA - t / C lS sB u u / W lS lA lA sS / C",
    "R118 C - - - I / C lS lA t I / C - I sA sA / C T - lA t / C",
    "R119 W - t - t / W sA sS sA - / C - sA lS u / C",
    "R120 C t - sB - / W sA lB lB u / C sS T - u / C sB - lA sB / C",
    "R121 C - lB I lB / W sA lA u sB / C",
    "R122 W lB lS sA sS / C sA lA lA sS / C sB u - - / C",
    "R123 C sS - lB sS / C - lB - lA / W I lB lA u / C - sS lB sS / C",
    "R124 C - - sA - / C - - sB I / W - - - t / W sS u sA t / C",
    "R125 C - - lB - / C lA T lA lA / C",
    "R126 W lA lA I - / C sB - sA lA / W lA - - sS / C sS - lS I / C",
    "R127 C t sS - lB / C u - sB sB / C",
    "R128 W - lS T u / C lA - - - / C",
    "R129 W - - lS sA / W - lA u sA / C t - - sS / C t sA - - / C lS lA u t / C",
    "R130 C T lA lA - / C lS t lA - / W lA u sA u / C",
    "R131 W - lA sS T / C u sB T - / C u - - - / W sA - lB I / C",
    "R132 W sA t sB lA / C lA I - - / C",
    "R133 W sA - - lA / C lS u lA - / W sB lS sS u / W lB sS sS - / W - - u - / C",
    "R134 C sS - - sA / C sB - sS T / W - I sB sS / C",
    "R135 W lS lA sB u / W sA - u - / C lA T - u / C",
    "R136 C sB sA lA T / W lB lB t T / W lB I - lA / C lA sA sA lA / C lS t lS u / C",
    "R137 C lS sA t lA / C sS I u sS / C - - - - / C",
    "R138 W lA - - sB / W sA t lB sB / W - lA sB - / W lA sS - u / C",
    "R139 W - lS lA lA / W lA T - - / W sS - u t / C - u u - / C - T t sA / C",
    "R140 W - - - I / C u lS u - / C",
    "R141 C - lS lA sA / C sS T lB u / C",
    "R142 C t - - lA / C sB u sA sB / C - sS sB - / C u sA lA sB / W u u lA - / C",
    "R143 C sA T u sS / W u I - - / C",
    "R144 C I lA lA - / C sS u I u / C",
    "R145 C sB sS - sA / W - sB - - / W - - T lA / C",
    "R146 C lA - t - / C lB sS - t / C sB sS T u / W u - T I / C sB lS lA - / C",
    "R147 C sS lS T sA / W sA - I sS / C",
    "R148 C lA - sS T / W sS sB sS t / C",
    "R149 W - T lA lB / C u sS u t / C sS - lS u / C T sB u sA / C",
    "R150 C I I t u / C sA - - sB / C",
    "R151 W sA t sB sA / W I u sS I / C - lA u sA / W T lS sB - / C",
    "R152 C - - - sA / C - lS lS t / W - sA u - / C",
    "R153 C - I T - / C lS lB sA lS / C sA u sA sS / W - T lB lS / C",
    "R154 C T I - - / W sA I T lS / C lA lA - sB / C I sS - lS / C sA T u sA / C",
    "R155 W - - - lA / W T lA sS - / C t T sB sA / C lS sB u T / C",
    "R156 W - - - t / C t sS lB - / C - u - lA / C lS lB - sS / W lA sB lS I / C",
    "R157 C - sA t - / C lB T - u / C - sS sB u / C lA lB - lA / C",
    "R158 C lA sA T - / W sA I u lA / C",
    "R159 C lB sB - lB / W sS - sS u / W t sA I I / C",
    "R160 C - t t lA / W sA lB lB - / C u I - - / C - lB lA - / C",
};
static uint32_t block(const char* s, int c) {   /* the words of one shape, the frame round it; returns the checksum */
    static const int VR[4] = { A1, A2, A3, T6 };
    int ld = 0, st = 0, tn = 0, last = T0; uint32_t w[4]; int k = 0, co = -1;
    begin(); line(1); line(1); line(1); for (int i = 0; i < 7; i++) line(0); line(0, TM(T7), 0, MV(V0, T7));
    while (*s && *s != ' ') s++;
    for (;;) {
        while (*s == ' ') s++;
        const char a = *s, b = a ? s[1] : 0;
        if (!a || a == '/') { while (k < 4) w[k++] = 0; line(co, w[0], w[1], w[2], w[3]); k = 0; co = -1; if (!a) break; s++; continue; }
        if (co < 0) { co = a == 'C'; s++; continue; }
        uint32_t x = 0;
        if (a == 'l') { last = T0 + ld % 6; x = b == 'S' ? I(LW, S1, last, 0x20) : I(LW, b == 'A' ? S0 : S3, last, 0x80 + 4 * ld); ld++; }
        else if (a == 'I') { last = T0 + ld++ % 6; x = I(LHU, S2, last, 0x070); }
        else if (a == 'T') { if (tn < 4) last = VR[tn]; else last = T0 + ld++ % 6; tn++; x = TM(last); }
        else if (a == 's') { x = b == 'S' ? I(SW, S1, 0, 0x20) : I(SW, b == 'A' ? S0 : S3, 0, 0x40 + 4 * st++); }
        else if (a == 'u') x = R(last, last, 1, 0x25);
        else if (a == 't') x = I(SH, S2, 0, 0x108);
        w[k++] = x; s += b && b != ' ' ? 2 : 1;
    }
    finish(c);
    uint32_t h = 0x811C9DC5u; for (int i = 0; i < n; i++) h = (h ^ code[i]) * 0x01000193u; for (int i = 0; i < n >> 2; i++) h = (h ^ cold[i]) * 0x01000193u;
    return h;
}

int main() {
    printf("\ncpu/cold-entry2\n");
    const uint32_t lo = ((uint32_t)&ceRun) & 0xFF0, cl = ((uint32_t)&ce_call) & 0xFF0;
    uint32_t off = 0; for (off = 0; off < 0x1000; off += 0x10) { const uint32_t a = (lo - off) & 0xFFF, b = (cl - off) & 0xFFF; if (a >= 0x600 && a < 0xE00 && b >= 0x600 && b < 0xF40) break; }   /* the block's 600h bytes of cache away from what calls it */
    code = pool + off / 4; alias = code + 1024;
    printf("caller at %03x and %03x, block at %03x. Blocks held out; the most common of %d. No assertions - compare against your emulator.\n\n", (unsigned)lo, (unsigned)cl, (unsigned)off, RUNS);
    EnterCriticalSection();
    ce_cu2();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    for (int i = 0; i < 9216; i++) ((uint32_t*)ce_data)[i] = i;
    for (const char* const s : X) for (int c = 0; c < 2; c++) {
        const uint32_t h = block(s, c); run();
        int t = 0; for (const char* p = s; *p; p++) t += *p == 'T';
        printf("X %.4s c%d h%08x %d %d |", s, c, (unsigned)h, best[2], best[1]); for (int i = 0; i < t && i < 4; i++) printf(" %d", best[3 + i]); printf("\n");
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/cold-entry2: Done.\n");
    for (;;) VSync(0);
}
