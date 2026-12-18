/*
 * mdec/mdec-pollph - does an MDEC command's end move with where the CPU's poll loop stands? (zero-reach, 2026-12-18)
 *
 * The same command (mdec-time2's run(): DMA1 armed, DMA0 bs 32, decode) is timed by a loop polling DMA1's CHCR, with a filler F in the
 * loop: F0 none, F1 a scratchpad load, F2 one BIOS ROM load (uncached: a long bus access), F3 four; each started K = 0..7 nops after the
 * command, run twice, the second printed (the first warms the cache). The device's work is identical; what differs is the CPU access
 * in flight while the MDEC decodes on its own between DMA blocks.
 *
 * SHAPES (forecast before any run). The poll's read of DMA1's CHCR waits behind DMA1's last block, so END sits at that block's end
 * plus a fixed tail, whatever K is (the emulator prints one END for every K of F0 - the K shift alone cannot decide, 2026-12-18).
 * A device whose internal steps run on its own clock (the due-time model, experiments/zr/_mkmnow.js / _mkddue.js) ends at one D for
 * every filler: END(F) - END(F0) = only the poll's own tail (under one ROM access). A device whose steps wait for the CPU's access in
 * flight (the emulator's scheduler at v0.377.501: an event runs after the instruction it fell in, experiments/zr/k/late-handlers.md)
 * ends later the longer the filler's access: END(F3) - END(F0) grows with the number of the MDEC's steps, well past one access.
 *
 * Timer 2 at the system clock as in mdec-time2. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define MAXMB 240
#define MAX_IN_WORDS  32760
#define MAX_OUT_WORDS (MAXMB * 192)
#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DMA1_MADR 0x1F801090
#define DMA1_BCR  0x1F801094
#define DMA1_CHCR 0x1F801098
#define DPCR      0x1F8010F0
#define MDEC_STAT 0x1F801824
#define LIMIT     20000000u

static uint32_t in[MAX_IN_WORDS];
static uint32_t out[MAX_OUT_WORDS];

enum { SPARSE = 0, MID = 1, DENSE = 2 };
static const char* const KIND[] = { "sparse", "mid", "dense" };

/* One block's run-level code into hw; returns halfwords (even). */
static int block(uint16_t* hw, int kind, int seed) {
    int n = 0;
    hw[n++] = (1 << 10) | ((seed * 37) & 0xFF);                                   /* q_scale 1, a DC */
    if (kind == MID) for (int k = 0; k < 14; k++) hw[n++] = ((k & 3) << 10) | ((((k + seed) % 7) - 3) & 0x3FF);   /* runs 0..3: 14 + 1.5 x 14 = 35 < 63 */
    if (kind == DENSE) for (int k = 1; k <= 62; k++) hw[n++] = (0 << 10) | ((((k + seed) & 3) - 1) & 0x3FF);
    hw[n++] = 0xFE00;
    return n;
}
static int build(int kind, int units, int blocksPer) {
    uint16_t* hw = (uint16_t*)in;
    int n = 0;
    for (int u = 0; u < units; u++) for (int b = 0; b < blocksPer; b++) n += block(hw + n, kind, u * 7 + b);
    return n / 2;
}
static int bsFor(int words, int want) { for (int b = want; b > 1; b--) if (words % b == 0) return b; return 1; }

/* the clock: Timer 2 at the system clock, wraps counted by each read */
static uint32_t clk;
static uint16_t last;
static inline uint32_t now() { const uint16_t t = readTimer(2); clk += (uint16_t)(t - last); last = t; return clk; }
static inline void zero() { clk = 0; last = readTimer(2); }
static void waitCycles(uint32_t g) { const uint32_t t0 = now(); while (now() - t0 < g) {} }

static uint32_t stuckSt;
static void stuck(const char* where) {
    const uint32_t st = read32(MDEC_STAT), c0 = read32(DMA0_CHCR), b0 = read32(DMA0_BCR), c1 = read32(DMA1_CHCR), b1 = read32(DMA1_BCR);
    write32(DMA0_CHCR, c0 & ~0x01000000u);
    write32(DMA1_CHCR, c1 & ~0x01000000u);
    mdec_ctrl(1u << 31);
    printf("    STUCK at %s: MDEC %08x DMA0 %08x/%08x DMA1 %08x/%08x\n", where, (int)st, (int)c0, (int)b0, (int)c1, (int)b1);
    stuckSt = st;
}

static void setup() {
    mdec_ctrl(1u << 31);
    read32(MDEC_STAT); read32(MDEC_STAT); read32(MDEC_STAT);                       /* past the reset's 7 deaf cycles */
    mdec_ctrl((1u << 30) | (1u << 29));
    write32(DPCR, read32(DPCR) | 0x88);
}
static void arm1(uint32_t addr, int words, int bs) {
    write32(DMA1_MADR, addr & 0xFFFFFF);
    write32(DMA1_BCR, ((words / bs) << 16) | bs);
    write32(DMA1_CHCR, 0x01000200);
}

struct Times { uint32_t in, out1, end; bool bad; };

/* One command, DMA1 armed for all of it. depth 1 8-bit, 2 24-bit, 3 15-bit. */
static Times run(int depth, int inWords, int bs0, int outWords, int bs1) {
    Times t = { 0, 0, 0, false };
    setup();
    arm1((uint32_t)out, outWords, bs1);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((inWords / bs0) << 16) | bs0);
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    zero();
    write32(MDEC_CMD, (1u << 29) | (depth << 27) | (inWords & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    for (;;) {
        const uint32_t c = now();
        if (!t.in && !(read32(DMA0_CHCR) & 0x01000000)) t.in = c;
        if (!t.out1 && read32(DMA1_MADR) != m0) t.out1 = c;
        if (!(read32(DMA1_CHCR) & 0x01000000)) { t.end = c; break; }
        if (c > LIMIT) { stuck("run"); t.bad = true; return t; }
    }
    if (!t.in) t.in = t.end;
    if (!t.out1) t.out1 = t.end;
    return t;
}

static void row(const char* name, int units, const Times& t) {
    if (t.bad) { printf("  %-34s STUCK\n", name); return; }
    printf("  %-34s IN %7d  OUT1 %7d  END %7d  per %5d\n", name, (int)t.in, (int)t.out1, (int)t.end, (int)(t.end / units));
}

static int wordsOut(int depth) { return depth == 2 ? 192 : depth == 3 ? 128 : 16; }   /* 8-bit mono: one block, 64 bytes */

/* ---- mdec-pollph ---------------------------------------------------------------------------------------------------------------- */
/* The poll loop of family F, started K nops late: F0 polls DMA1's CHCR alone, F1 adds a scratchpad load, F2 one BIOS ROM load (uncached,
 * a long bus access), F3 four. The device's work is the same in each; what differs is the CPU access in flight when its events come due. */
#define FILL0 ""
#define FILL1 " lw $0, 0(%2)\n"
#define FILL2 " lw $0, 0(%3)\n"
#define FILL3 " lw $0, 0(%3)\n lw $0, 4(%3)\n lw $0, 8(%3)\n lw $0, 12(%3)\n"
#define POLL(F, K)                                                                                                                    \
    static uint32_t poll##F##_##K(uint32_t addr) {                                                                                    \
        uint32_t v;                                                                                                                   \
        __asm__ volatile(".set noreorder\n .rept " #K "\n nop\n .endr\n1:" FILL##F " lw %0, 0(%1)\n nop\n srl %0, %0, 24\n"         \
                         " andi %0, %0, 1\n bnez %0, 1b\n nop\n .set reorder\n"                                                     \
                         : "=&r"(v) : "r"(addr), "r"(0x1F800000u), "r"(0xBFC00100u) : "memory");                                      \
        return now();                                                                                                                 \
    }
#define K8(M, F) M(F, 0) M(F, 1) M(F, 2) M(F, 3) M(F, 4) M(F, 5) M(F, 6) M(F, 7)
K8(POLL, 0) K8(POLL, 1) K8(POLL, 2) K8(POLL, 3)
typedef uint32_t (*PollFn)(uint32_t);
#define PF(F, K) poll##F##_##K,
static PollFn const POLLS[4][8] = { { K8(PF, 0) }, { K8(PF, 1) }, { K8(PF, 2) }, { K8(PF, 3) } };

/* the command as mdec-time2's run(), timed by the K-shifted loop on DMA1's CHCR */
static uint32_t once(PollFn f, int depth, int inWords, int bs0, int outWords, int bs1) {
    setup();
    arm1((uint32_t)out, outWords, bs1);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((inWords / bs0) << 16) | bs0);
    zero();
    write32(MDEC_CMD, (1u << 29) | (depth << 27) | (inWords & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    return f(DMA1_CHCR);
}

int main() {
    printf("\nmdec/mdec-pollph\n");
    printf("One MDEC command, timed by a poll loop with a filler F, started K = 0..7 nops later (Timer 2, system clock). No assertions.\n");
    printf("F0 poll alone, F1 + a scratchpad load, F2 + a BIOS ROM load, F3 + four; K = 0..7 nops before the loop.\n\n");    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, read32(DPCR) | 0x88);
    struct Case { const char* name; int kind, n, depth; };
    static const Case CASES[] = { { "mid 1 MB 24bpp", MID, 1, 2 }, { "mid 6 MB 15bpp", MID, 6, 3 }, { "dense 6 MB 24bpp", DENSE, 6, 2 } };
    for (int fam = 0; fam < 4; fam++) {
        for (unsigned c = 0; c < sizeof CASES / sizeof CASES[0]; c++) {
            const Case& C = CASES[c];
            const int w = build(C.kind, C.n, 6), b0 = bsFor(w, 32), ow = C.n * wordsOut(C.depth);
            printf("F%d %-18s", fam, C.name);
            for (int k = 0; k < 8; k++) {
                PollFn f = POLLS[fam][k];
                once(f, C.depth, w, b0, ow, 32);                                   /* the first warms the cache */
                const uint32_t e = once(f, C.depth, w, b0, ow, 32);
                printf(" %d", (int)e);
            }
            printf("\n");
        }
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\nDone\n");
    return 0;
}
