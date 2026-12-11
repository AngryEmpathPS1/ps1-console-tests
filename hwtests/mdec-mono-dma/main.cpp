/*
 * mdec/mdec-mono-dma - a MONO (4 / 8 bpp) decode's output, timed chunk by chunk through DMA1 and word by word through the CPU,
 * and whether DMA0 starts on an idle MDEC when the command word is the first word of its data.
 *
 * WHY (2026-12-10, the MDEC session; AngryEmpath's console-fuzzer-3 round pm1, pair 6 "GPU block DMA x MDEC output DMA", the
 * SCPH-7001). A mono decode through DMA1 in 8-word blocks ends, relative to its command, at 1,944 + 512 N cycles at 4 bpp (N =
 * 4, 5, 6, 8; within 4) and 1,159 + 512 N at 8 bpp (N = 2, 3) on the console, where src/psx.js (v0.377.438) ends at 71 + 512 N:
 * the same 512 a block, ~1,870 / ~1,090 cycles earlier. hwtests/mdec-time2's 8-bit mono rows (bs 16 / 32) read the same way:
 * one block's 16 words land at 1,419 after the command, this core 559. The CPU sees the first word 867 / 612 cycles after the
 * command's last word (MDEC_CPU_OUT_4 / _8, experiments/busvalue). The candidates (STATUS "mdec-mono-dma"):
 *   C0 (the core) mono DMA1 on a 512-cycle clock from DMA1's first request, nothing else;
 *   C1 the request wants 32 words in the output FIFO (colour's MDEC_OUT_REQ_WORDS, mdec-time2 C), and a short command's decoder
 *      runs on through stale input (the phantom blocks of mdec-mono-out) so the tail still reaches 32;
 *   C2 a fixed DMA1 latency by depth.
 * C1 says: the chunk times step with whole blocks, the last chunk waits for blocks that are not in the command, a padded command
 * (no phantoms: mdec-mono-out) leaves its tail in the FIFO (STUCK, or a short end), and the CPU reads phantom words after the
 * command's own. C2 says: a constant shift at every N, bs and padding.
 *
 * WHAT IT DOES. Timer 2 at the system clock. Tables once (mdec-time2's), the reset's 7 deaf cycles waited out before every run.
 *   A  DMA1 timeline: depth 4 / 8 bpp, N blocks 1-8, DMA1 bs 8 / 16 / 32 (where it divides N's words), the stream as built
 *      (one word a sparse block: DC + end code) or padded with FE00h to 32 words, sparse or mid density (mdec-time2's).
 *      DMA0 bs = the stream's words in one block (as the fuzz case). Each change of DMA1's MADR stamped (a chunk landed), and the
 *      status at the end. 'IN' DMA0 done, 'c' the chunk times, 'END' DMA1 done.
 *   B  CPU read timeline: the same commands with DMA1 off; the data port read whenever status bit 31 is clear, each word's time
 *      kept, for 6,000 cycles past the last; then how many words came (more than N blocks' = phantoms).
 *   D  the command word as DMA0's first word on an idle MDEC (DMA0 bs = 1 + the stream, one block), 8 bpp N 2 and 4: DMA0's end,
 *      DMA1's end, the status; then the same with the command written by the CPU first (the control).
 * Every wait is bounded (LIMIT); a stuck run prints the MDEC status and both channels, stops them and resets the MDEC.
 *
 * READ IT LIKE THIS. Cycles from the command write (D: from DMA0's start). The poll's resolution is its loop, ~15-25 cycles.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DMA1_MADR 0x1F801090
#define DMA1_BCR  0x1F801094
#define DMA1_CHCR 0x1F801098
#define DPCR      0x1F8010F0
#define MDEC_STAT 0x1F801824
#define LIMIT     400000u
#define MAXEV     72

static uint32_t in[256];
static uint32_t out[512];

enum { SPARSE = 0, MID = 1 };

/* One block's run-level code into hw; returns halfwords. q_scale 1, a DC; MID adds 14 AC at runs 0..3 (mdec-time2's). */
static int block(uint16_t* hw, int kind, int seed) {
    int n = 0;
    hw[n++] = (1 << 10) | ((seed * 37 + 11) & 0xFF);
    if (kind == MID) for (int k = 0; k < 14; k++) hw[n++] = ((k & 3) << 10) | ((((k + seed) % 7) - 3) & 0x3FF);
    hw[n++] = 0xFE00;
    return n;
}
/* N blocks; an odd halfword count gets one FE00h; pad: FE00h words up to 32. Returns words. */
static int build(int kind, int n, bool pad, int lead) {
    uint16_t* hw = (uint16_t*)(in + lead);
    int h = 0;
    for (int b = 0; b < n; b++) h += block(hw + h, kind, b);
    if (h & 1) hw[h++] = 0xFE00;
    int w = h / 2;
    if (pad) while (w < 32) { in[lead + w] = 0xFE00FE00; w++; }
    return w;
}

static uint32_t clk;
static uint16_t last;
static inline uint32_t now() { const uint16_t t = readTimer(2); clk += (uint16_t)(t - last); last = t; return clk; }
static inline void zero() { clk = 0; last = readTimer(2); }

static void stuck(const char* where) {
    const uint32_t st = read32(MDEC_STAT), c0 = read32(DMA0_CHCR), b0 = read32(DMA0_BCR), c1 = read32(DMA1_CHCR), b1 = read32(DMA1_BCR), m1 = read32(DMA1_MADR);
    write32(DMA0_CHCR, c0 & ~0x01000000u);
    write32(DMA1_CHCR, c1 & ~0x01000000u);
    mdec_ctrl(1u << 31);
    printf("    STUCK at %s: MDEC %08x DMA0 %08x/%08x DMA1 %08x/%08x madr %x\n", where, (int)st, (int)c0, (int)b0, (int)c1, (int)b1, (int)(m1 & 0xFFFF));
}
static void setup(bool dma1) {
    mdec_ctrl(1u << 31);
    read32(MDEC_STAT); read32(MDEC_STAT); read32(MDEC_STAT);                       /* past the reset's 7 deaf cycles */
    mdec_ctrl((1u << 30) | (dma1 ? (1u << 29) : 0));
    write32(DPCR, read32(DPCR) | 0x88);
}
static void arm0(int words, int bs) {
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((words / bs) << 16) | bs);
}
static void arm1(int words, int bs) {
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((words / bs) << 16) | bs);
    write32(DMA1_CHCR, 0x01000200);
}
static int wpb(int depth) { return depth ? 16 : 8; }   /* depth 0 4 bpp, 1 8 bpp: words a block */

static uint32_t ev[MAXEV];

/* A: one row */
static void rowA(int depth, int kind, int n, int bs, bool pad) {
    const int w = build(kind, n, pad, 0), ow = n * wpb(depth);
    for (int i = 0; i < ow; i++) out[i] = 0;
    setup(true);
    arm1(ow, bs);
    arm0(w, w);
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    uint32_t mlast = m0, tin = 0, tend = 0; int ne = 0; bool bad = false;
    zero();
    write32(MDEC_CMD, (1u << 29) | (depth << 27) | (w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    for (;;) {
        const uint32_t c = now();
        const uint32_t m = read32(DMA1_MADR) & 0xFFFFFF;
        if (m != mlast) { if (ne < MAXEV) ev[ne++] = c; mlast = m; }
        if (!tin && !(read32(DMA0_CHCR) & 0x01000000)) tin = c;
        if (!(read32(DMA1_CHCR) & 0x01000000)) { tend = c; break; }
        if (c > LIMIT) { bad = true; break; }
    }
    printf("  %d %-6s N%d bs%2d %s in%2d ", depth ? 8 : 4, kind ? "mid" : "sparse", n, bs, pad ? "pad" : "raw", w);
    if (bad) { printf("chunks %d", ne); for (int i = 0; i < ne; i++) printf(" %d", (int)ev[i]); printf("\n"); stuck("A"); return; }
    printf("IN %5d c", (int)tin);
    for (int i = 0; i < ne; i++) printf(" %d", (int)ev[i]);
    printf(" END %d st %08x\n", (int)tend, (int)read32(MDEC_STAT));
}

/* B: CPU reads */
static void rowB(int depth, int kind, int n, bool pad) {
    const int w = build(kind, n, pad, 0);
    setup(false);
    arm0(w, w);
    /* raw registers and Timer 2's own 16 bits (unwrapped at print): a word every ~15 cycles at best, where now() took ~70 */
    volatile uint32_t* const stp = (volatile uint32_t*)MDEC_STAT;
    volatile uint32_t* const dp = (volatile uint32_t*)MDEC_DATA;
    volatile uint32_t* const t2 = (volatile uint32_t*)0x1F801120;
    static uint16_t raw[MAXEV];
    int ne = 0, idle = 0;
    const uint16_t t0 = (uint16_t)*t2;
    write32(MDEC_CMD, (1u << 29) | (depth << 27) | (w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    for (;;) {
        if (!(*stp & 0x80000000u)) { (void)*dp; const uint16_t c = (uint16_t)*t2; if (ne < MAXEV) raw[ne] = c; ne++; idle = 0; }
        else if (++idle > 3000) break;                                              /* ~25,000 cycles with nothing */
    }
    const uint32_t st = read32(MDEC_STAT);
    printf("  %d %-6s N%d %s in%2d words %d (blocks' %d) st %08x t", depth ? 8 : 4, kind ? "mid" : "sparse", n, pad ? "pad" : "raw", w, ne, n * wpb(depth), (int)st);
    uint32_t acc = 0; uint16_t prev = t0;
    for (int i = 0; i < ne && i < MAXEV; i++) { acc += (uint16_t)(raw[i] - prev); prev = raw[i]; printf(" %d", (int)acc); }
    printf("\n");
    write32(DMA0_CHCR, read32(DMA0_CHCR) & ~0x01000000u);
}

/* D: the command inside DMA0's data */
static void rowD(int n, bool cpuCmd) {
    const int w = build(SPARSE, n, false, 1), ow = n * 16;
    in[0] = (1u << 29) | (1u << 27) | (w & 0xFFFF);
    setup(true);
    arm1(ow, 16);
    uint32_t tin = 0, tend = 0; bool bad = false;
    if (cpuCmd) { write32(DMA0_MADR, ((uint32_t)in + 4) & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | w); }
    else { write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | (w + 1)); }
    const uint32_t st0 = read32(MDEC_STAT);
    zero();
    if (cpuCmd) write32(MDEC_CMD, in[0]);
    write32(DMA0_CHCR, 0x01000201);
    for (;;) {
        const uint32_t c = now();
        if (!tin && !(read32(DMA0_CHCR) & 0x01000000)) tin = c;
        if (!(read32(DMA1_CHCR) & 0x01000000)) { tend = c; break; }
        if (c > 60000) { bad = true; break; }
    }
    printf("  N%d %s st0 %08x IN %d ", n, cpuCmd ? "cmd by CPU " : "cmd in DMA0", (int)st0, (int)tin);
    if (bad) { printf("DMA0 madr %x\n", (int)(read32(DMA0_MADR) & 0xFFFF)); stuck("D"); return; }
    printf("END %d st %08x out0 %08x\n", (int)tend, (int)read32(MDEC_STAT), (int)out[0]);
}

int main() {
    printf("\nmdec/mdec-mono-dma\n");
    printf("Mono MDEC output timed through DMA1 and the CPU (Timer 2, system clock). No assertions - compare against your emulator.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();

    printf("A: DMA1 chunk times (depth, density, N, DMA1 bs, stream raw / padded to 32)\n");
    static const int NS[] = { 1, 2, 3, 4, 5, 8 };
    static const int BS[] = { 8, 16, 32 };
    for (int depth = 0; depth < 2; depth++)
        for (int kind = 0; kind < 2; kind++)
            for (int pad = 0; pad < 2; pad++)
                for (int ni = 0; ni < 6; ni++)
                    for (int bi = 0; bi < 3; bi++) {
                        const int n = NS[ni], bs = BS[bi];
                        if ((n * wpb(depth)) % bs) continue;
                        if (kind == MID && n > 3 && pad) continue;   /* a mid stream of 4+ blocks is over 32 words anyway */
                        rowA(depth, kind, n, bs, pad);
                    }

    printf("\nB: CPU reads (word times; words beyond N blocks' are phantoms)\n");
    static const int NB[] = { 1, 3 };
    for (int depth = 0; depth < 2; depth++)
        for (int kind = 0; kind < 2; kind++)
            for (int pad = 0; pad < 2; pad++)
                for (int ni = 0; ni < 2; ni++) rowB(depth, kind, NB[ni], pad);

    printf("\nD: the command word as DMA0's first word, the MDEC idle (8 bpp sparse, DMA1 bs 16)\n");
    rowD(2, false); rowD(2, true); rowD(4, false); rowD(4, true);

    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-mono-dma: Done.\n");
    for (;;) VSync(0);
}
