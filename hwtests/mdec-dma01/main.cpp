/*
 * mdec/mdec-dma01 - DMA0 (MDEC in) and DMA1 (MDEC out) wanting main RAM at the same moment, a CPU read beside them, and the DRAM refresh
 * inside each one's block (2026-12-24, the MDEC session, main's order for the shared-bus model; the owner is AngryEmpath).
 *
 * WHY. No test had both channels ask at once: which goes first, what lies between their blocks, whether the CPU gets in there, and what
 * DPCR's priorities do are unmeasured (experiments/bus-model/from-mdec.md). hwtests/mdec-dmathru's logs read as if a refresh costs a DMA1
 * block 10 cycles; here that is swept on purpose.
 *
 * THE STATE BEFORE EACH TRY, still and the same every time: the MDEC reset; a 4 bpp decode command of 64 words; 32 of them (4 blocks of
 * 8 words, no padding) stored by the CPU; 4,000 cycles' wait. 32 output words stand in the FIFO (DMA1's request) and the command wants 32 words more, all
 * FE00h (DMA0's request). Row "tab": a quant table command instead, its 32 words by DMA0.
 *
 * THE START, from cached code at a chosen phase of the 256-cycle refresh (Timer 2's low byte; a run of nops entered by a jump):
 *   C  the channel's own CHCR store (one channel)
 *   P  both CHCRs stored with DPCR's enables off, then ONE store to DPCR turns both on
 *   M  both CHCRs stored with the MDEC's two request enables off, then ONE store of 60000000h to MDEC1
 *   S  two CHCR stores, d nops between them, either order
 * THEN K cached nops and ONE probe: T Timer 2; 0 / 1 CHCR0 / CHCR1; R an uncached RAM word, used two instructions on; each but T has a Timer 2
 * read behind it. T counts from the chosen phase, the nops before it taken off. A dummy run just ahead fills the cache lines.
 *
 * WHAT IT PRINTS.
 *   F  refresh rows: T at a fixed K for all 256 phases, "phase:T" where T changes
 *   G  grid rows at a phase with no refresh near: K 0-127, "K:T" where T's step (T - the last T) changes, "K=b" where the busy bit does
 *   E  S rows: per d the first K (searched by halves) with CHCR0 / CHCR1 clear, and T there: "d:K0/T0,K1/T1"
 * pr 0>1, 1>0, eq are DPCR's priorities (0 and 7, 7 and 0, 3 and 3). bs a/b: DMA0's and DMA1's block size, always 32 words in all.
 * Every wait is bounded. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-dma01 --raw`. FORECAST.md is committed before any console run.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2_MODE 0x1F801124u
#define T2_ADDR 0xBF801120u
#define DPCR    0x1F8010F0u
#define MADR0   0x1F801080u
#define BCR0    0x1F801084u
#define CHCR0   0x1F801088u
#define MADR1   0x1F801090u
#define BCR1    0x1F801094u
#define CHCR1   0x1F801098u
#define MDEC0   0x1F801820u
#define MDEC1   0x1F801824u
#define GO0     0x01000201u
#define GO1     0x01000200u
#define BUSY    0x01000000u

/* two passes in one call: [0] the dummy (its store to a RAM word, the pad forced to its longest, so every line of the path is cached), [1] the real one */
struct Pass { uint32_t addr, val, phase, k, probe, addr2, val2, d, force, next, v, t2, t0, pad; };
extern "C" void fire1(Pass* p);
extern "C" void fire2(Pass* p);

/* align to the phase, one store, K nops, the probe; fire2: a second store d nops behind the first. */
#define HEAD \
" lw $a1, 4($a0)\n lw $a2, 8($a0)\n lw $a3, 12($a0)\n lw $t8, 16($a0)\n lw $t4, 20($a0)\n lw $t5, 24($a0)\n lw $v0, 28($a0)\n lw $t6, 32($a0)\n lw $v1, 0($a0)\n li $t9, 0xBF801120\n"
#define ALIGN \
" lhu $t0, 0($t9)\n nop\n subu $t1, $a2, $t0\n andi $t1, $t1, 0xff\n or $t1, $t1, $t6\n sll $t2, $t1, 2\n subu $t3, $t3, $t2\n jr $t3\n nop\n .rept 256\n nop\n .endr\n"
#define TAIL \
" .rept 128\n nop\n .endr\n7: lw $v0, 0($t8)\n nop\n addu $t5, $v0, $v0\n lhu $v1, 0($t9)\n nop\n nop\n" \
" sw $v0, 40($a0)\n sw $v1, 44($a0)\n sw $t0, 48($a0)\n sw $t1, 52($a0)\n lw $t2, 36($a0)\n nop\n bnez $t2, 1b\n addiu $a0, $a0, 56\n jr $ra\n nop\n"
__asm__(
".set push\n.set noreorder\n.set noat\n.text\n.balign 16\n.globl fire1\nfire1:\n1:\n" HEAD
" la $t7, 7f\n sll $a3, $a3, 2\n subu $t7, $t7, $a3\n la $t3, 5f\n" ALIGN
"5: sw $a1, 0($v1)\n jr $t7\n nop\n" TAIL
".balign 16\n.globl fire2\nfire2:\n1:\n" HEAD
" la $t7, 7f\n sll $a3, $a3, 2\n subu $t7, $t7, $a3\n la $t2, 6f\n sll $v0, $v0, 2\n subu $a2, $t2, $v0\n lw $t2, 8($a0)\n la $t3, 5f\n"
" move $v0, $a2\n move $a2, $t2\n" ALIGN
"5: sw $a1, 0($v1)\n jr $v0\n nop\n .rept 64\n nop\n .endr\n"
"6: sw $t5, 0($t4)\n jr $t7\n nop\n" TAIL
".set pop\n");

static uint32_t in1[32] __attribute__((aligned(16))), pads[32] __attribute__((aligned(16))), quant[32] __attribute__((aligned(16)));
static uint32_t out[64] __attribute__((aligned(16)));
static int16_t scale[64] __attribute__((aligned(16)));
static uint32_t dummy, ramWord = 0x12345678u, g_dpcr;

static void idle(uint32_t turns) { __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(turns)); }
/* by Timer 2, and by turns should it stand still */
static void waitCycles(uint32_t c) { uint32_t clk = 0, g = 0; uint16_t t = *(volatile uint16_t*)T2_ADDR; while (clk < c && ++g < 20000) { const uint16_t u = *(volatile uint16_t*)T2_ADDR; clk += (uint16_t)(u - t); t = u; } }
static void waitDone(uint32_t chcr) { uint32_t g = 0; while ((VR32(chcr) & BUSY) && ++g < 20000) { } }

enum { SEL0 = 1, SEL1 = 2, SELTAB = 4 };
enum { M_C, M_P, M_M, M_S01, M_S10 };
struct Cfg { int sel, mode, prio, bs0, bs1; };
static uint32_t prioBits(int p) { return p == 0 ? 0x70u : p == 1 ? 0x07u : 0x33u; }

/* The still state, the channels ready but for the start. Returns the status just before it. */
static uint32_t setup(const Cfg& c) {
    VR32(CHCR0) = 0; VR32(CHCR1) = 0;
    VR32(MDEC1) = 0x80000000u;
    idle(12);
    VR32(MDEC1) = c.mode == M_M ? 0 : 0x60000000u;
    if (c.sel & SELTAB) VR32(MDEC0) = 0x40000001u;
    else {
        VR32(MDEC0) = 0x20000000u | 64u;               /* decode, 4 bpp, 64 words */
        for (int i = 0; i < 32; i++) VR32(MDEC0) = in1[i];
    }
    waitCycles((c.sel & SELTAB) ? 200 : 4000);
    const uint32_t base = (g_dpcr & ~0xFFu) | prioBits(c.prio);
    VR32(DPCR) = c.mode == M_P ? base : base | 0x88u;
    VR32(MADR0) = (uint32_t)((c.sel & SELTAB) ? quant : pads) & 0x1FFFFFu; VR32(BCR0) = ((32u / c.bs0) << 16) | c.bs0;
    VR32(MADR1) = (uint32_t)out & 0x1FFFFFu; VR32(BCR1) = ((32u / c.bs1) << 16) | c.bs1;
    if (c.mode == M_P || c.mode == M_M) {
        if (c.sel & (SEL0 | SELTAB)) VR32(CHCR0) = GO0;
        if (c.sel & SEL1) VR32(CHCR1) = GO1;
    }
    return VR32(MDEC1);
}
static uint32_t g_v, g_t;
static void fire(const Cfg& c, uint32_t phase, uint32_t k, uint32_t probe, uint32_t d) {
    static Pass ps[2]; const uint32_t dm = 0xA0000000u | (uint32_t)&dummy;
    const uint32_t on = (g_dpcr & ~0xFFu) | prioBits(c.prio) | 0x88u;
    uint32_t a1 = 0, v1 = 0, a2 = 0, v2 = 0;
    switch (c.mode) {
        case M_C: a1 = (c.sel & SEL1) ? CHCR1 : CHCR0; v1 = (c.sel & SEL1) ? GO1 : GO0; if (!c.sel) { a1 = CHCR0; v1 = 0; } break;
        case M_P: a1 = DPCR; v1 = on; break;
        case M_M: a1 = MDEC1; v1 = 0x60000000u; break;
        case M_S01: a1 = CHCR0; v1 = GO0; a2 = CHCR1; v2 = GO1; break;
        case M_S10: a1 = CHCR1; v1 = GO1; a2 = CHCR0; v2 = GO0; break;
    }
    ps[0] = Pass{ dm, 0, phase, k, probe, dm, 0, d, 255, 1, 0, 0, 0, 0 };
    ps[1] = Pass{ 0xA0000000u | a1, v1, phase, k, probe, 0xA0000000u | a2, v2, d, 0, 0, 0, 0, 0, 0 };
    if (c.mode < M_S01) fire1(ps); else fire2(ps);
    const Pass& r = ps[1];
    const uint32_t t = probe == T2_ADDR ? r.v : r.t2;
    g_v = r.v; g_t = (t - r.t0 - r.pad) & 0xFFFFu;
    idle(200);
}
static uint32_t probeAddr(char p) { return p == 'T' ? T2_ADDR : p == '0' ? (0xA0000000u | CHCR0) : p == '1' ? (0xA0000000u | CHCR1) : (0xA0000000u | (uint32_t)&ramWord); }
static const char* const MODE[5] = { "C", "P", "M", "S01", "S10" };
static const char* const PRIO[3] = { "0>1", "1>0", "eq" };
static const char* selName(int s) { return s == 0 ? "none" : s == SEL0 ? "in" : s == SEL1 ? "out" : s == SELTAB ? "tab" : "both"; }

static uint32_t g_quiet = 0;
/* every phase at one K; with cal, the quiet phase: 30 past the last slow one */
static void rowF(const Cfg& c, char p, uint32_t k, bool cal) {
    static uint16_t ts[256];
    uint32_t st = 0;
    for (uint32_t ph = 0; ph < 256; ph++) { st = setup(c); fire(c, ph, k, probeAddr(p), 0); ts[ph] = (uint16_t)g_t; }
    printf("F %s %s %s bs %d/%d K %u %c st %08x:", selName(c.sel), MODE[c.mode], PRIO[c.prio], c.bs0, c.bs1, (unsigned)k, p, (unsigned)st);
    uint32_t last = 0xFFFFFFFFu, lo = 0xFFFF;
    for (int i = 0; i < 256; i++) { if (ts[i] != last) printf(" %d:%u", i, (unsigned)ts[i]); last = ts[i]; if (ts[i] < lo) lo = ts[i]; }
    printf("\n");
    if (cal) {
        for (int i = 0; i < 256; i++) if (ts[i] >= lo + 5 && ts[(i + 1) & 255] < lo + 5) g_quiet = (uint32_t)(i + 31) & 255u;
        printf("quiet phase %u\n", (unsigned)g_quiet);
    }
}
static void rowG(const Cfg& c) {
    static const char PR[4] = { 'T', '0', '1', 'R' };
    for (int q = 0; q < 4; q++) {
        if (PR[q] == '0' && !(c.sel & (SEL0 | SELTAB))) continue;
        if (PR[q] == '1' && !(c.sel & SEL1)) continue;
        printf("G %s %s %s bs %d/%d %c:", selName(c.sel), MODE[c.mode], PRIO[c.prio], c.bs0, c.bs1, PR[q]);
        int32_t lt = 0, ls = 0x7FFF; uint32_t lb = 2;
        for (uint32_t k = 0; k < 128; k++) {
            setup(c); fire(c, g_quiet, k, probeAddr(PR[q]), 0);
            const int32_t s = k ? (int32_t)g_t - lt : 0x7FFE;
            if (s != ls) printf(" %u:%u", (unsigned)k, (unsigned)g_t);
            if (PR[q] == '0' || PR[q] == '1') { const uint32_t b = (g_v >> 24) & 1; if (b != lb) printf(" %u=%u", (unsigned)k, (unsigned)b); lb = b; }
            ls = s; lt = (int32_t)g_t;
        }
        printf("\n");
    }
}
static void rowE(const Cfg& c) {
    printf("E %s %s bs %d/%d:", MODE[c.mode], PRIO[c.prio], c.bs0, c.bs1);
    for (uint32_t d = 0; d <= 64; d += d < 32 ? 1 : 4) {
        printf(" %u:", (unsigned)d);
        for (int ch = 0; ch < 2; ch++) {
            int lo = -1, hi = 128; uint32_t th = 0;
            while (hi - lo > 1) {
                const int mid = (lo + hi) >> 1;
                setup(c); fire(c, g_quiet, (uint32_t)mid, probeAddr(ch ? '1' : '0'), d);
                if (g_v & BUSY) lo = mid; else { hi = mid; th = g_t; }
            }
            printf("%s%d/%u", ch ? "," : "", hi, (unsigned)th);
        }
    }
    printf("\n");
}

int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-dma01\n");
    printf("DMA0 and DMA1 asking for the bus at once, a CPU read beside them, a refresh inside each block. Cycles from the start store's phase. No assertions.\n\n");
    for (int i = 0; i < 32; i++) { pads[i] = 0xFE00FE00u; quant[i] = 0x10101010u; }
    for (int b = 0; b < 4; b++) for (int h = 0; h < 16; h++) ((uint16_t*)in1)[b * 16 + h] = h == 0 ? 0x0400 | (b * 37 + 11) : h == 15 ? 0xFE00 : (uint16_t)(((h & 1) << 10) | ((h * 3 + b) & 0x1F));
    for (int i = 0; i < 64; i++) scale[i] = (int16_t)(i == 0 ? 0x5A82 : (i % 9 == 0 ? 0x4000 : 0));
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    g_dpcr = VR32(DPCR);
    VR32(DPCR) = g_dpcr | 0x88u;
    VR32(CHCR0) = 0; VR32(CHCR1) = 0; VR32(MDEC1) = 0x80000000u; idle(12); VR32(MDEC1) = 0x60000000u;
    VR32(MDEC0) = 0x40000001u; VR32(MADR0) = (uint32_t)quant & 0x1FFFFFu; VR32(BCR0) = 0x00010020u; VR32(CHCR0) = GO0; waitDone(CHCR0);
    VR32(MDEC0) = 0x60000000u; VR32(MADR0) = (uint32_t)scale & 0x1FFFFFu; VR32(BCR0) = 0x00010020u; VR32(CHCR0) = GO0; waitDone(CHCR0);

    /* did the words move at all: DMA1's 32 output words */
    { const Cfg c = { SEL0 | SEL1, M_P, 0, 32, 32 }; for (int i = 0; i < 64; i++) out[i] = 0xDEADBEEFu;
      const uint32_t st = setup(c); fire(c, 0, 127, T2_ADDR, 0); idle(2000);
      int n = 0; for (int i = 0; i < 64; i++) if (VR32((uint32_t)&out[i]) != 0xDEADBEEFu) n++;
      printf("control: status before %08x, DMA1 wrote %d words, CHCR0 %08x CHCR1 %08x, status after %08x\n", (unsigned)st, n, (unsigned)VR32(CHCR0), (unsigned)VR32(CHCR1), (unsigned)VR32(MDEC1)); }

    /* the wait: the status, change by change, from the 32nd word stored */
    { VR32(CHCR0) = 0; VR32(CHCR1) = 0; VR32(MDEC1) = 0x80000000u; idle(12); VR32(MDEC1) = 0x60000000u; VR32(MDEC0) = 0x20000000u | 64u;
      for (int i = 0; i < 32; i++) VR32(MDEC0) = in1[i];
      static uint32_t ws[24], wt[24]; int n = 0; uint32_t clk = 0, last = 1; uint16_t t = *(volatile uint16_t*)T2_ADDR;
      while (clk < 12000 && n < 24) { const uint32_t x = VR32(MDEC1); const uint16_t u = *(volatile uint16_t*)T2_ADDR; clk += (uint16_t)(u - t); t = u; if (x != last) { ws[n] = x; wt[n++] = clk; last = x; } }
      printf("W the still state coming:"); for (int i = 0; i < n; i++) printf(" %u:%08x", (unsigned)wt[i], (unsigned)ws[i]); printf("\n"); }

    { const Cfg c = { 0, M_C, 0, 32, 32 }; rowF(c, 'T', 8, false); rowF(c, 'R', 8, false); }
    { const Cfg c = { SEL0, M_C, 0, 32, 32 }; rowF(c, 'T', 8, true); }
    { const Cfg c = { SELTAB, M_C, 0, 32, 32 }; rowF(c, 'T', 8, false); }
    { const Cfg c = { SEL1, M_C, 0, 32, 32 }; rowF(c, 'T', 8, false); rowF(c, 'R', 8, false); }
    { const Cfg c = { SEL1, M_C, 0, 32, 16 }; rowF(c, 'T', 8, false); }
    { const Cfg c = { SEL1, M_C, 0, 32, 8 }; rowF(c, 'T', 8, false); rowF(c, 'T', 56, false); }
    { const Cfg c = { SEL0 | SEL1, M_P, 0, 32, 32 }; rowF(c, 'T', 8, false); rowF(c, 'T', 60, false); }
    { const Cfg c = { SEL0 | SEL1, M_P, 1, 32, 32 }; rowF(c, 'T', 8, false); rowF(c, 'T', 60, false); }

    { const Cfg c = { 0, M_C, 0, 32, 32 }; rowG(c); }
    { const Cfg c = { SELTAB, M_C, 0, 32, 32 }; rowG(c); }
    static const int BS[3] = { 32, 16, 8 };
    for (int s = 0; s < 2; s++) for (int m = 0; m < 3; m++) for (int b = 0; b < 3; b++) { const Cfg c = { s ? SEL1 : SEL0, m, 0, BS[b], BS[b] }; rowG(c); }
    static const int B0[5] = { 32, 16, 8, 32, 8 }, B1[5] = { 32, 16, 8, 8, 32 };
    for (int m = M_P; m <= M_M; m++) for (int p = 0; p < 3; p++) for (int b = 0; b < 5; b++) { const Cfg c = { SEL0 | SEL1, m, p, B0[b], B1[b] }; rowG(c); }
    for (int m = M_S01; m <= M_S10; m++) for (int p = 0; p < 2; p++) for (int b = 0; b < 3; b++) { const Cfg c = { SEL0 | SEL1, m, p, b ? 8 : 32, b == 2 ? 32 : b ? 8 : 32 }; rowE(c); }

    VR32(CHCR0) = 0; VR32(CHCR1) = 0; VR32(MDEC1) = 0x80000000u;
    VR32(DPCR) = g_dpcr;
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nmdec/mdec-dma01: Done.\n");
    for (;;) {}   /* park after Done. */
}
