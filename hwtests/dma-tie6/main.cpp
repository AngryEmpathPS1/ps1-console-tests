/*
 * dma/dma-tie6 - WHO GOES FIRST AFTER A THIRD CHANNEL: two channels waiting at one DPCR priority while DMA6 (OTC) has the bus (2026-12-25, the MDEC session,
 * for clock-map's bus rules; the owner is AngryEmpath).
 *
 * WHY. At equal priorities the channel served last goes second (hwtests/mdec-dma01, dma-tie24p). When the last one served is a THIRD channel, does the tie remember
 * the pair, or start afresh at the higher number? hwtests/mdec-cddma cannot say (only one channel waits when its DMA3 ends). Pairs 0 1, 2 0 and 2 1: with
 * 0 1 alone "the higher number" and "DMA1" look the same. It measures "after DMA6" and no more: that DMA3 does the same is not shown by it.
 *
 * THE STATE BEFORE A TRY. Primed: each channel of the pair moves 32 words by itself, the PRIMED one last (no other DMA behind it). Then mdec-dma01's still state, by the
 * CPU alone: 32 output words waiting for DMA1, a command wanting 32 words more from DMA0; DMA2 has 32 words of GP0(00h) to send. All three CHCRs (N words of OTC,
 * one block of 32 words each for the pair) stored with DPCR's enables off. Then ONE store to DPCR turns them on, DMA6 at priority 0, the pair at 3 3, 2 5 or 5 2.
 * N 0: no DMA6 (the control: the known rule). K cached nops behind the store, then ONE probe, as mdec-dma01: T Timer 2; A / B the CHCRs of the pair's first /
 * second channel; R an uncached RAM word used two instructions on. T counts from a chosen place of the 256-cycle refresh, the nops before it taken off.
 *
 * TRAPS KEPT OUT (clock-map's): every buffer inside one 1 KB line of RAM, the addresses printed; the dummy pass that fills the cache runs inside the same assembly call as
 * the real one, so no code of the test's loop comes between them; the refresh's place is printed (row F) and the grids run at the quiet phase (the 256-word OTC
 * holds a refresh wherever it starts: the same one in every row).
 *
 * WHAT IT PRINTS. F mdec-dma01's refresh rows. G rows "G <pair> pr <p> last <primed> N <words> <probe>:", "K:T" where T's step changes, "K=b" where the busy bit does.
 *   K runs from 0 to N + 100, in steps of 16 up to N - 12, then of 1.
 *   W rows: the winner in one word: at K = N + 30 (inside the first of the pair's blocks) which CHCR reads clear: "a", "b", "-" (none) or "ab".
 * Every wait is bounded. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js dma-tie6 --raw`. FORECAST.md is committed before any console run.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <stdio.h>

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
" .rept 368\n nop\n .endr\n7: lw $v0, 0($t8)\n nop\n addu $t5, $v0, $v0\n lhu $v1, 0($t9)\n nop\n nop\n" \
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

static struct { uint32_t in1[32], pads[32], quant[32], nops[32]; int16_t scale[64]; } rd __attribute__((aligned(1024)));
static uint32_t out[256] __attribute__((aligned(1024)));
static uint32_t ot[256] __attribute__((aligned(1024)));
#define in1 rd.in1
#define pads rd.pads
#define quant rd.quant
#define scale rd.scale
static uint32_t dummy, ramWord = 0x12345678u, g_dpcr;

static void idle(uint32_t turns) { __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(turns)); }
/* by Timer 2, and by turns should it stand still */
static void waitCycles(uint32_t c) { uint32_t clk = 0, g = 0; uint16_t t = *(volatile uint16_t*)T2_ADDR; while (clk < c && ++g < 20000) { const uint16_t u = *(volatile uint16_t*)T2_ADDR; clk += (uint16_t)(u - t); t = u; } }
static void waitDone(uint32_t chcr) { uint32_t g = 0; while ((VR32(chcr) & BUSY) && ++g < 20000) { } }

#define MADR2 0x1F8010A0u
#define BCR2  0x1F8010A4u
#define CHCR2 0x1F8010A8u
#define MADR6 0x1F8010E0u
#define BCR6  0x1F8010E4u
#define CHCR6 0x1F8010E8u
#define GP1   0x1F801814u
#define GO2   0x01000201u
#define GO6   0x11000002u
static uint32_t chcr(int c) { return c == 0 ? CHCR0 : c == 1 ? CHCR1 : CHCR2; }
static uint32_t go(int c) { return c == 1 ? GO1 : GO0; }
static void dpcr(uint32_t clear, uint32_t set) { VR32(DPCR) = (g_dpcr & ~clear) | set; }
static void resetMdec(uint32_t ctrl) { VR32(MDEC1) = 0x80000000u; idle(12); VR32(MDEC1) = ctrl; }
static void feed() { VR32(MDEC0) = 0x20000000u | 64u; for (int i = 0; i < 32; i++) VR32(MDEC0) = in1[i]; }
static void aim(int c) {
    if (c == 0) { VR32(MADR0) = (uint32_t)pads & 0x1FFFFFu; VR32(BCR0) = 0x00010020u; }
    if (c == 1) { VR32(MADR1) = (uint32_t)out & 0x1FFFFFu; VR32(BCR1) = 0x00010020u; }
    if (c == 2) { VR32(MADR2) = (uint32_t)rd.nops & 0x1FFFFFu; VR32(BCR2) = 0x00010020u; }
}
static uint32_t g_primes, g_stuck;
/* one channel moves 32 words by itself */
static void prime(int c) {
    if (c != 2) { resetMdec(0x60000000u); if (c == 1) { feed(); waitCycles(4000); } else VR32(MDEC0) = 0x40000001u; }
    aim(c); if (c == 0) VR32(MADR0) = (uint32_t)quant & 0x1FFFFFu;
    VR32(chcr(c)) = go(c); waitDone(chcr(c)); g_primes++; if (VR32(chcr(c)) & BUSY) g_stuck++;
}
struct Cfg { int a, b, prio, last, n; };
static uint32_t g_v, g_t, g_st;
static const uint32_t PA[3] = { 3, 2, 5 }, PB[3] = { 3, 5, 2 };
static void setup(const Cfg& c) {
    VR32(CHCR0) = 0; VR32(CHCR1) = 0; VR32(CHCR2) = 0; VR32(CHCR6) = 0;
    dpcr(0x0F000FFFu, 0x08000888u);
    if (c.last >= 0) { prime(c.last == c.a ? c.b : c.a); prime(c.last); }
    resetMdec(0x60000000u); feed(); waitCycles(4000);
    dpcr(0x0F000FFFu, 0);
    if (c.a >= 0) { aim(c.a); VR32(chcr(c.a)) = go(c.a); aim(c.b); VR32(chcr(c.b)) = go(c.b); }
    if (c.n) { VR32(MADR6) = ((uint32_t)ot + (uint32_t)c.n * 4 - 4) & 0x1FFFFFu; VR32(BCR6) = (uint32_t)c.n; VR32(CHCR6) = GO6; }
    g_st = VR32(MDEC1);
}
static void shoot(uint32_t addr, uint32_t val, uint32_t phase, uint32_t k, uint32_t probe) {
    static Pass ps[2]; const uint32_t dm = 0xA0000000u | (uint32_t)&dummy;
    ps[0] = Pass{ dm, 0, phase, k, probe, dm, 0, 0, 255, 1, 0, 0, 0, 0 };
    ps[1] = Pass{ 0xA0000000u | addr, val, phase, k, probe, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    fire1(ps);
    const Pass& r = ps[1]; const uint32_t t = probe == T2_ADDR ? r.v : r.t2;
    g_v = r.v; g_t = (t - r.t0 - r.pad) & 0xFFFFu;
    idle(300);
}
static void fire(const Cfg& c, uint32_t phase, uint32_t k, uint32_t probe) {
    uint32_t on = c.n ? 0x08000000u : 0;
    if (c.a >= 0) on |= (8u | PA[c.prio]) << (c.a * 4) | (8u | PB[c.prio]) << (c.b * 4);
    shoot(DPCR, (g_dpcr & ~0x0F000FFFu) | on, phase, k, probe);
}
static uint32_t probeAddr(const Cfg& c, char p) { return p == 'T' ? T2_ADDR : p == 'A' ? (0xA0000000u | chcr(c.a)) : p == 'B' ? (0xA0000000u | chcr(c.b)) : (0xA0000000u | (uint32_t)&ramWord); }
static const char* const PRIO[3] = { "eq", "a>b", "b>a" };
static uint32_t g_quiet = 0;
/* the refresh's place: T at K 8 over all 256 phases, nothing started (R) and one block of DMA0 (T); the quiet phase is 30 past the last slow one */
static void rowF(bool dma) {
    static uint16_t ts[256]; const Cfg none = { -1, -1, 0, -1, 0 };
    for (uint32_t ph = 0; ph < 256; ph++) {
        setup(none); if (dma) { dpcr(0x0F000FFFu, 0x8u); aim(0); }
        shoot(CHCR0, dma ? GO0 : 0, ph, 8, dma ? T2_ADDR : (0xA0000000u | (uint32_t)&ramWord)); ts[ph] = (uint16_t)g_t;
    }
    printf("F %s:", dma ? "in T" : "none R"); uint32_t last = 0xFFFFFFFFu, lo = 0xFFFF;
    for (int i = 0; i < 256; i++) { if (ts[i] != last) printf(" %d:%u", i, (unsigned)ts[i]); last = ts[i]; if (ts[i] < lo) lo = ts[i]; }
    printf("\n");
    if (dma) { for (int i = 0; i < 256; i++) if (ts[i] >= lo + 5 && ts[(i + 1) & 255] < lo + 5) g_quiet = (uint32_t)(i + 31) & 255u; printf("quiet phase %u\n", (unsigned)g_quiet); }
}
static void rowsG(const Cfg& c) {
    static const char PR[4] = { 'T', 'A', 'B', 'R' };
    char tag[64]; sprintf(tag, "%d%d pr %s last %d N %d", c.a, c.b, PRIO[c.prio], c.last, c.n);
    uint32_t w = 0;
    for (int q = 0; q < 2; q++) { setup(c); fire(c, g_quiet, (uint32_t)c.n + 30, probeAddr(c, PR[q + 1])); if (!(g_v & BUSY)) w |= 1u << q; }
    printf("W %s: %s st %08x\n", tag, w == 0 ? "-" : w == 1 ? "a" : w == 2 ? "b" : "ab", (unsigned)g_st);
    for (int q = 0; q < 4; q++) {
        printf("G %s %c:", tag, PR[q]);
        int32_t lt = 0, ls = 0x7FFF, lk = 0; uint32_t lb = 2; bool first = true;
        for (int32_t k = 0; k <= c.n + 100; k += k + 16 <= c.n - 12 ? 16 : 1) {
            setup(c); fire(c, g_quiet, (uint32_t)k, probeAddr(c, PR[q]));
            const int32_t s = first ? 0x7FFE : (int32_t)g_t - lt;
            if (s != ls || k - lk > 1) printf(" %d:%u", (int)k, (unsigned)g_t);
            if (PR[q] == 'A' || PR[q] == 'B') { const uint32_t bb = (g_v >> 24) & 1; if (bb != lb) printf(" %d=%u", (int)k, (unsigned)bb); lb = bb; }
            ls = s; lt = (int32_t)g_t; lk = k; first = false;
        }
        printf("\n");
    }
}

int main() {
    initVideo(320, 240);
    printf("\ndma/dma-tie6\n");
    printf("Two channels waiting at one DPCR priority behind an OTC: which goes first, by which of the two was served last. Cycles from the start store's phase. No assertions.\n\n");
    for (int i = 0; i < 32; i++) { pads[i] = 0xFE00FE00u; quant[i] = 0x10101010u; rd.nops[i] = 0; }
    for (int b = 0; b < 4; b++) for (int h = 0; h < 16; h++) ((uint16_t*)in1)[b * 16 + h] = h == 0 ? 0x0400 | (b * 37 + 11) : h == 15 ? 0xFE00 : (uint16_t)(((h & 1) << 10) | ((h * 3 + b) & 0x1F));
    for (int i = 0; i < 64; i++) scale[i] = (int16_t)(i == 0 ? 0x5A82 : (i % 9 == 0 ? 0x4000 : 0));
    printf("at: read %08x, out %08x, ot %08x, timed code %08x\n", (unsigned)&rd, (unsigned)out, (unsigned)ot, (unsigned)&fire1);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    g_dpcr = VR32(DPCR);
    VR32(GP1) = 0x04000002u;   /* DMA direction: CPU to GP0 */
    dpcr(0x0F000FFFu, 0x08000888u);
    VR32(CHCR0) = 0; VR32(CHCR1) = 0; VR32(CHCR2) = 0; VR32(CHCR6) = 0; resetMdec(0x60000000u);
    VR32(MDEC0) = 0x40000001u; VR32(MADR0) = (uint32_t)quant & 0x1FFFFFu; VR32(BCR0) = 0x00010020u; VR32(CHCR0) = GO0; waitDone(CHCR0);
    VR32(MDEC0) = 0x60000000u; VR32(MADR0) = (uint32_t)scale & 0x1FFFFFu; VR32(BCR0) = 0x00010020u; VR32(CHCR0) = GO0; waitDone(CHCR0);
    rowF(false); rowF(true);
    static const int PAIR[3][2] = { { 0, 1 }, { 2, 0 }, { 2, 1 } }, NS[3] = { 0, 16, 256 };
    for (int p = 0; p < 3; p++) for (int n = 0; n < 3; n++) for (int pr = 0; pr < 3; pr++) for (int l = 0; l < 2; l++) { const Cfg c = { PAIR[p][0], PAIR[p][1], pr, PAIR[p][l], NS[n] }; rowsG(c); }
    VR32(CHCR0) = 0; VR32(CHCR1) = 0; VR32(CHCR2) = 0; VR32(CHCR6) = 0; VR32(MDEC1) = 0x80000000u; VR32(GP1) = 0x04000000u;
    VR32(DPCR) = g_dpcr;
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("primed %u times, %u not finished\n", (unsigned)g_primes, (unsigned)g_stuck);
    printf("\ndma/dma-tie6: Done.\n");
    for (;;) {}   /* park after Done. */
}
