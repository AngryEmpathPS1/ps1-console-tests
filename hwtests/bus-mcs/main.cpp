/*
 * bus/bus-mcs - a store to a memory-control register, then a slow-region load: does the load wait (2026-12-15, cold-io;
 * experiments/coldio/mcs/FORECAST.md, which holds the forecast frozen before the first console run).
 *
 * WHY. The SCPH-7001 fuzz ladders r3 and r4 (warm single-op steps, no CD cases) read a delay-register store directly followed by a
 * CD / SPU / other off-die load +1.1 .. +1.8 cycles a step longer on the console than on this core (exactly 0 in only 0-3 of ~90 a
 * pair); one instruction between, mostly 0; a delay-register store before another delay-register load, and GPU / MDEC / timer / I_MASK
 * stores, none. The core applies a memory-control write at once and charges the next load nothing. psx-spx (both copies) and the SDK
 * docs give the registers' bits only, nothing on what a write does to the next access. Candidates (the forecast):
 *   MCS     - any memory-control store, then a delay-governed load right behind it: +1 a turn; one nop between: 0.
 *   MCS-chg - the same, only when the value written differs from the register's (a rewrite of the same value: 0).
 *   MCS-wb  - any on-die store (I_MASK, a timer) waits in the write buffer for the bus before the off-die load: those +1 too.
 *
 * WHAT IT DOES. Loops of 64 turns in cached code, interrupts off, timed on Timer 2 (the system clock), five passes:
 *     xor v, v, x ; <sw|sh|sb> v, 0(a) ; n nops ; <lbu|lhu|lw> t4, 0(g) ; addiu ; bnez ; nop
 * a the register stored, v its value as found (x 0: the same value every turn; x non-zero: a new value every turn, back to the
 * found value after 64), g the load's address. Regions as bus-coldslow reads them: BIOS BFC00100h, EXP1 BF000100h, CD 1F801800h
 * (index/status), SPU 1F801DAEh (SPUSTAT, lhu), EXP2 1F802041h. Value changes touch only bits no loaded region uses (EXP3's access
 * time; CD_DELAY bit 0, "Unknown (R/W)"). Every register is written back to the value found at the end.
 *   R <store> <addr> <x> <load> <region> n <n>   t t t t t
 * No assertions. As cpu-store-load2: console - emulator, over 64 turns. THE RULE: run here first: `node hwtests/run.js bus-mcs`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP1 0x1F801814u

typedef uint32_t (*fn_t)(uint32_t a, uint32_t v, uint32_t x, uint32_t g);

#define N0 ""
#define N1 "nop\n"
#define N2 "nop\nnop\n"
#define N3 "nop\nnop\nnop\n"
#define DEF(NAME, ST, LD, NOPS) \
static uint32_t __attribute__((noinline)) NAME(uint32_t a, uint32_t v, uint32_t x, uint32_t g) { \
    const uint16_t t0 = read16(T2_COUNT); \
    __asm__ volatile(".set push\n.set noreorder\nli $t3, 64\n1:\nxor %[v], %[v], %[x]\n" ST " %[v], 0(%[a])\n" NOPS LD " $t4, 0(%[g])\n" \
        "addiu $t3, $t3, -1\nbnez $t3, 1b\nnop\n.set pop\n" : [v] "+r"(v) : [a] "r"(a), [x] "r"(x), [g] "r"(g) : "t3", "t4", "memory"); \
    const uint16_t t1 = read16(T2_COUNT); \
    return (uint16_t)(t1 - t0); \
}
#define DEF4(P, ST, LD) DEF(P##0, ST, LD, N0) DEF(P##1, ST, LD, N1) DEF(P##2, ST, LD, N2) DEF(P##3, ST, LD, N3)
DEF4(f_sw_b, "sw", "lbu") DEF4(f_sw_h, "sw", "lhu") DEF4(f_sw_w, "sw", "lw")
DEF4(f_sh_b, "sh", "lbu") DEF4(f_sh_h, "sh", "lhu") DEF4(f_sh_w, "sh", "lw")
DEF4(f_sb_b, "sb", "lbu") DEF4(f_sb_h, "sb", "lhu") DEF4(f_sb_w, "sb", "lw")
static const fn_t FN[3][3][4] = {
    { { f_sw_b0, f_sw_b1, f_sw_b2, f_sw_b3 }, { f_sw_h0, f_sw_h1, f_sw_h2, f_sw_h3 }, { f_sw_w0, f_sw_w1, f_sw_w2, f_sw_w3 } },
    { { f_sh_b0, f_sh_b1, f_sh_b2, f_sh_b3 }, { f_sh_h0, f_sh_h1, f_sh_h2, f_sh_h3 }, { f_sh_w0, f_sh_w1, f_sh_w2, f_sh_w3 } },
    { { f_sb_b0, f_sb_b1, f_sb_b2, f_sb_b3 }, { f_sb_h0, f_sb_h1, f_sb_h2, f_sb_h3 }, { f_sb_w0, f_sb_w1, f_sb_w2, f_sb_w3 } } };
static const char* const STN[3] = { "sw", "sh", "sb" };
static const char* const LDN[3] = { "lbu", "lhu", "lw" };

static volatile uint32_t ramWord = 0x12345678u;
static volatile uint32_t ramDst = 0;

/* the loaded regions: g, its name, the load width (0 lbu, 1 lhu, 2 lw) */
enum { G_BIOS, G_EXP1, G_CD, G_SPU, G_EXP2, G_RAM, G_GPUSTAT, G_ISTAT, NG };
static uint32_t GA[NG];
static const char* const GN[NG] = { "bios", "exp1", "cd", "spu", "exp2", "ram", "gpustat", "istat" };
static const uint8_t GW[NG] = { 0, 0, 0, 1, 0, 2, 2, 2 };

struct Row { uint32_t a; uint32_t x; uint8_t st; uint8_t g; uint8_t n; };
#define MAXR 128
static Row R[MAXR];
static int nr = 0;
static void row(uint32_t a, uint32_t x, int st, int g, int n) { if (nr < MAXR) { R[nr].a = a; R[nr].x = x; R[nr].st = (uint8_t)st; R[nr].g = (uint8_t)g; R[nr].n = (uint8_t)n; nr++; } }
static uint16_t T[MAXR][5];

static const uint32_t MC = 0x1F801000u, IMASK = 0x1F801074u, T1TGT = 0x1F801118u;
static const uint32_t REGS[7] = { 0x08, 0x0C, 0x10, 0x14, 0x18, 0x1C, 0x20 };
static const int SLOW[5] = { G_BIOS, G_EXP1, G_CD, G_SPU, G_EXP2 };

static uint32_t valueAt(uint32_t a) { return a == (uint32_t)&ramDst ? ramDst : a == T1TGT ? read16(a) : a == IMASK ? read16(a) : read32(a); }

int main() {
    printf("\nbus/bus-mcs\n");
    printf("A memory-control store, n nops, a slow-region load: 64 turns in cached code, Timer 2, five passes: R store addr x load region n t*5. No assertions.\n\n");
    GA[G_BIOS] = 0xBFC00100u; GA[G_EXP1] = 0xBF000100u; GA[G_CD] = 0x1F801800u; GA[G_SPU] = 0x1F801DAEu; GA[G_EXP2] = 0x1F802041u;
    GA[G_RAM] = (uint32_t)&ramWord; GA[G_GPUSTAT] = GP1; GA[G_ISTAT] = 0x1F801070u;
    /* A: every delay register rewritten with its own value (sw), then each slow region at once */
    for (int r = 0; r < 7; r++) for (int g = 0; g < 5; g++) row(MC + REGS[r], 0, 0, SLOW[g], 0);
    /* B: CD_DELAY and COM_DELAY, one to three nops between */
    for (int r = 4; r < 7; r += 2) for (int g = 0; g < 5; g++) for (int n = 1; n < 4; n++) row(MC + REGS[r], 0, 0, SLOW[g], n);
    /* C: CD_DELAY by sh and sb (full 32 bits on the bus, psx-spx "I/O Write Datasize": MEMCTRL (w32)) */
    for (int st = 1; st < 3; st++) for (int g = G_CD; g <= G_SPU; g++) for (int n = 0; n < 2; n++) row(MC + 0x18, 0, st, g, n);
    /* D: a new value every turn - EXP3's access time (no loaded region uses it), CD_DELAY's bit 0 */
    for (int g = G_BIOS; g <= G_SPU; g++) if (g != G_EXP1) for (int n = 0; n < 2; n++) row(MC + 0x0C, 0x10, 0, g, n);
    for (int g = G_CD; g <= G_SPU; g++) for (int n = 0; n < 2; n++) row(MC + 0x18, 0x01, 0, g, n);
    /* E: controls - CD_DELAY rewritten, then a load the delay registers do not govern */
    for (int g = G_RAM; g <= G_ISTAT; g++) for (int n = 0; n < 2; n++) row(MC + 0x18, 0, 0, g, n);
    /* F: controls - another store (RAM, I_MASK, Timer 1's target, each its own value), then the CD and the SPU */
    const uint32_t CA[3] = { (uint32_t)&ramDst, IMASK, T1TGT };
    for (int c = 0; c < 3; c++) for (int g = G_CD; g <= G_SPU; g++) for (int n = 0; n < 2; n++) row(CA[c], 0, 0, g, n);

    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {}
    uint32_t keep[9]; for (int i = 0; i < 9; i++) keep[i] = read32(MC + 4 * i);
    for (int p = 0; p < 5; p++) for (int i = 0; i < nr; i++) {
        const Row& w = R[i];
        T[i][p] = (uint16_t)FN[w.st][GW[w.g]][w.n](w.a, valueAt(w.a), w.x, GA[w.g]);
    }
    for (int i = 2; i < 9; i++) write32(MC + 4 * i, keep[i]);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < nr; i++) {
        const Row& w = R[i];
        printf("R %s %08X %02X %s %s n %d   %u %u %u %u %u\n", STN[w.st], (unsigned)w.a, (unsigned)w.x, LDN[GW[w.g]], GN[w.g], w.n,
               (unsigned)T[i][0], (unsigned)T[i][1], (unsigned)T[i][2], (unsigned)T[i][3], (unsigned)T[i][4]);
    }
    printf("\nbus/bus-mcs: Done.\n");
    for (;;) VSync(0);
}
