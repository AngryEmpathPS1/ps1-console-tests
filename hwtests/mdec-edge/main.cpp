/*
 * mdec/mdec-edge - which of the MDEC's end edges carries the ~45 cycles the core ends early by (2026-12-11, the MDEC session; the
 * owner is AngryEmpath; an AI's "Three Open Mechanisms" response, section 3, experiments 1 and 2).
 *
 * WHY. v0.377.440 + land_mdecthru: mdec-time2's DMA1 end (CHCR clear) is 30-60 cycles early on the core at 1 to 240 macroblocks, all
 * depths, mono and colour, while the first word out agrees. A flat tail per command, per DMA, or only in what the poll sees? The
 * candidates leave the tail on different edges: the last word ready (output finalisation), busy clear / the next command taken
 * (command retirement, the parser), the last RAM word / CHCR / DICR (DMA1's own end), or only the polled end (the observer).
 *
 * WHAT IT DOES. CPU-fed and CPU-read unless the row says DMA; control 0 (no DMA requests); DC-only blocks; each row run twice, the
 * second (warm) printed; at four sampling skews (0, 7, 14, 21 cached nops between the last input store and the poll) so four boots'
 * worth of loop phases land in one. The poll records every change of MDEC1 (status) with its time, and the reads' first and last.
 *   E  mono 8 bpp, N 1/2/4 blocks, each word read as soon as bit 31 says one is there.
 *   U  mono 8 bpp N 4, nothing read until 8,000 cycles: does busy wait for the reads (backpressure)?
 *   H  mono 8 bpp N 2, the last word held X = 0/32/64/128/256 cycles after it is there: does busy clear follow the last read?
 *   P  mono 8 bpp N 1 + P words of FE00h in the count (P 0/1/2/4/8/16/32), early (fed with the block) or late (after the first word
 *      out): does busy follow the last padding word or the block?
 *   S  4 blocks as 1 x 4, 2 x 2 and 4 x 1 commands, each next command written once busy clears (a) or right after the last read (n).
 *   C  colour 1 macroblock at 15 and 24 bpp, read as they come.
 *   T  a quant table (luma, 16 words): a command with no output, the control.
 *   D  DMA0 + DMA1 (bs 8), mono 8 bpp N 4 and colour 15 bpp 1 MB: changes of (MDEC1, DMA1 CHCR busy, DICR ch1 flag, the last word in
 *      RAM) - the last RAM write, CHCR clear and DICR's flag apart.
 * Times are cycles (Timer 2, system clock) from the command store; the poll's period is ~15-25 cycles, the skews split it.
 *
 * READ IT LIKE THIS. Each line: the row, then per skew `k{skew}` and `t:status` changes (status hex; D rows add c/d/r flags), then
 * R first/last read. Compare per edge against the emulator's: the edge whose console-minus-core difference is ~+45 is the mechanism.
 * No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-edge --raw`.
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
#define DICR      0x1F8010F4
#define MDEC_STAT 0x1F801824
#define LIMIT     40000u
#define NEV       40

static uint32_t in[64];
static uint32_t out[160];

static uint32_t clk; static uint16_t last;
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
static inline uint32_t now() { const uint16_t t = *(volatile uint16_t *)0xBF801120; clk += (uint16_t)(t - last); last = t; return clk; }
static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() {
    mdec_ctrl(1u << 31);
    VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT);
}
static void stopAll() {
    write32(DMA0_CHCR, read32(DMA0_CHCR) & ~0x01000000u);
    write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
}

struct Ev { uint32_t t, s; };
static Ev ev[NEV]; static int nev;
static uint32_t rFirst, rLast, nRead, tIn;
static inline void rec(uint32_t t, uint32_t s) { if (nev < NEV) { ev[nev].t = t; ev[nev].s = s; nev++; } }

// the blocks: DC-only (DC in the low 10 bits, the q scale 1), then the end code FE00h - one word a block
static void block(int b) { in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF); }
static inline void waitIn() { const uint32_t t0 = now(); while ((VR32(MDEC_STAT) & 0x40000000) && now() - t0 < 3000) { } }
static inline void put(uint32_t w) { waitIn(); write32(MDEC_CMD, w); }

static inline void skew(int k) {
    switch (k) {
        case 0: break;
        case 1: __asm__ volatile(".set noreorder\n.rept 7\nnop\n.endr\n.set reorder" ::: "memory"); break;
        case 2: __asm__ volatile(".set noreorder\n.rept 14\nnop\n.endr\n.set reorder" ::: "memory"); break;
        default: __asm__ volatile(".set noreorder\n.rept 21\nnop\n.endr\n.set reorder" ::: "memory"); break;
    }
}

/* the poll: every MDEC1 change; reads `total` words as they come (from readAfter on), holding the last one `hold` cycles after
 * it is there; ends 300 cycles after busy clears with every word read, or at LIMIT */
static void watch(uint32_t total, uint32_t readAfter, int holdLast, uint32_t hold, uint32_t prev) {
    // locals in registers: the loop is two I/O reads and a timer read, so its period splits the edges finer
    uint32_t held = 0, quiet = 0, c = clk, n = nRead, f = rFirst, l = rLast;
    uint16_t lt = last;
    for (;;) {
        const uint16_t t = *(volatile uint16_t *)0xBF801120; c += (uint16_t)(t - lt); lt = t;
        const uint32_t s = VR32(MDEC_STAT);
        if (s != prev) { rec(c, s); prev = s; }
        if (!(s & 0x80000000u) && n < total && c >= readAfter) {
            bool go = true;
            if (holdLast && n == total - 1) { if (!held) held = c; go = (c - held) >= hold; }
            if (go) { VR32(MDEC_CMD); if (!n) f = c; l = c; n++; }
        }
        if (n >= total && !(s & 0x20000000u)) { if (!quiet) quiet = c; else if (c - quiet > 300) break; }
        if (c > LIMIT) { rec(c, 0xDEADDEADu); resetMdec(); break; }
    }
    clk = c; last = lt; nRead = n; rFirst = f; rLast = l;
}
static void start() { nev = 0; nRead = 0; rFirst = rLast = 0; clk = 0; last = readTimer(2); }
static void print(int k) {
    printf(" k%d", k * 7);
    for (int i = 0; i < nev; i++) printf(" %u:%08x", (unsigned)ev[i].t, (unsigned)ev[i].s);
    printf(" R%u/%u/%u I%u;", (unsigned)nRead, (unsigned)rFirst, (unsigned)rLast, (unsigned)tIn);
}

// one decode command, CPU-fed: n blocks, pad FE00FE00h words, late = padding after the first word out
static void __attribute__((noinline)) decode(int depth, int n, int pad, int late, int k, uint32_t readAfter, int holdLast, uint32_t hold) {
    for (int b = 0; b < n; b++) block(b);
    const uint32_t outw = depth >= 2 ? (depth == 2 ? 192u : 128u) * (uint32_t)n / 6u : (uint32_t)n * (depth ? 16u : 8u);
    start();
    write32(MDEC_CMD, (1u << 29) | ((uint32_t)depth << 27) | (uint32_t)(n + pad));
    for (int b = 0; b < n; b++) put(in[b]);
    if (pad && late) { const uint32_t t0 = now(); while ((VR32(MDEC_STAT) & 0x80000000u) && now() - t0 < 3000) { } }
    for (int p = 0; p < pad; p++) put(0xFE00FE00u);
    tIn = now();
    skew(k);
    watch(outw, readAfter, holdLast, hold, 0);
}

static void row(const char *name, int depth, int n, int pad, int late, uint32_t readAfter, int holdLast, uint32_t hold) {
    printf("%s", name);
    for (int k = 0; k < 4; k++) {
        flushCache();
        decode(depth, n, pad, late, k, readAfter, holdLast, hold); resetMdec();
        decode(depth, n, pad, late, k, readAfter, holdLast, hold); print(k); resetMdec();
    }
    printf("\n");
}

// S: 4 blocks as `cmds` commands; the next command after busy clears (wait) or right after the last read
static void __attribute__((noinline)) split(int cmds, int wait, int k) {
    const int per = 4 / cmds;
    for (int b = 0; b < 4; b++) block(b);
    start();
    uint32_t prev = 0;
    for (int c = 0; c < cmds; c++) {
        write32(MDEC_CMD, (1u << 29) | (1u << 27) | (uint32_t)per);
        for (int b = 0; b < per; b++) put(in[c * per + b]);
        if (!c) tIn = now();
        skew(k);
        const uint32_t want = nRead + (uint32_t)per * 16u;
        for (;;) {
            const uint32_t t = now();
            const uint32_t s = VR32(MDEC_STAT);
            if (s != prev) { rec(t, s); prev = s; }
            if (!(s & 0x80000000u) && nRead < want) { VR32(MDEC_CMD); if (!nRead) rFirst = t; rLast = t; nRead++; }
            if (nRead >= want && (!wait || !(s & 0x20000000u))) break;
            if (t > LIMIT) { rec(t, 0xDEADDEADu); resetMdec(); return; }
        }
    }
    watch(nRead, 0, 0, 0, prev);
}
static void srow(const char *name, int cmds, int wait) {
    printf("%s", name);
    for (int k = 0; k < 4; k++) {
        flushCache();
        split(cmds, wait, k); resetMdec();
        split(cmds, wait, k); print(k); resetMdec();
    }
    printf("\n");
}

// T: a luma quant table, 16 words
static void __attribute__((noinline)) table(int k) {
    start();
    write32(MDEC_CMD, 2u << 29);
    for (int i = 0; i < 16; i++) put(((const uint32_t *)quant)[i]);
    tIn = now();
    skew(k);
    watch(0, 0, 0, 0, 0);
}

// D: DMA0 + DMA1; the poll records (MDEC1 top half, CHCR busy, DICR ch1 flag, the last word written) as one value
static void __attribute__((noinline)) dma(int depth, int n, int k) {
    for (int b = 0; b < n; b++) block(b);
    int w = n; while (w < 8) in[w++] = 0xFE00FE00u;
    const uint32_t outw = depth >= 2 ? 128u : (uint32_t)n * 16u;
    for (uint32_t i = 0; i < 160; i++) out[i] = 0xA5A5A5A5u;
    write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00800000u) | (1u << 17) | (1u << 25));   // ch1 enable, its flag cleared
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | (uint32_t)w);
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((outw / 8) << 16) | 8);
    start();
    write32(MDEC_CMD, (1u << 29) | ((uint32_t)depth << 27) | (uint32_t)w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    tIn = now();
    skew(k);
    uint32_t prev = 0, quiet = 0;
    volatile uint32_t *lastw = (volatile uint32_t *)(((uint32_t)&out[outw - 1] & 0x1FFFFFFF) | 0xA0000000);
    for (;;) {
        const uint32_t c = now();
        const uint32_t s = (VR32(MDEC_STAT) & 0xFFFF0000u) | ((VR32(DMA1_CHCR) >> 24) & 1) << 8 | ((VR32(DICR) >> 25) & 1) << 4 | (*lastw != 0xA5A5A5A5u);
        if (s != prev) { rec(c, s); prev = s; }
        if (!(s & 0x100) && !(s & 0x20000000u)) { if (!quiet) quiet = c; else if (c - quiet > 300) break; }
        if (c > LIMIT) { rec(c, 0xDEADDEADu); stopAll(); resetMdec(); break; }
    }
    mdec_ctrl(0);
    write32(DICR, (VR32(DICR) & 0x00FFFFFFu & ~0x00820000u) | (1u << 25));
}
static void drow(const char *name, int depth, int n) {
    printf("%s", name);
    for (int k = 0; k < 4; k++) {
        flushCache();
        dma(depth, n, k); resetMdec();
        dma(depth, n, k); print(k); resetMdec();
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-edge\n");
    printf("MDEC end edges: per row and skew k, t:MDEC1 changes (cycles from the command), R reads/first/last, I last input store.\n");
    printf("D rows: MDEC1 top half | 100 DMA1 busy | 10 DICR ch1 flag | 1 last word in RAM. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, read32(DPCR) | 0x88);
    resetMdec();
    row("E n1", 1, 1, 0, 0, 0, 0, 0);
    row("E n2", 1, 2, 0, 0, 0, 0, 0);
    row("E n4", 1, 4, 0, 0, 0, 0, 0);
    row("U n4", 1, 4, 0, 0, 8000, 0, 0);
    static const uint32_t HX[] = { 0, 32, 64, 128, 256 };
    for (int i = 0; i < 5; i++) { char nm[16]; sprintf(nm, "H x%u", (unsigned)HX[i]); row(nm, 1, 2, 0, 0, 0, 1, HX[i]); }
    static const int PP[] = { 0, 1, 2, 4, 8, 16, 32 };
    for (int i = 0; i < 7; i++) { char nm[16]; sprintf(nm, "P e%d", PP[i]); row(nm, 1, 1, PP[i], 0, 0, 0, 0); }
    for (int i = 1; i < 7; i += 2) { char nm[16]; sprintf(nm, "P l%d", PP[i]); row(nm, 1, 1, PP[i], 1, 0, 0, 0); }
    srow("S 1x4a", 1, 1);
    srow("S 2x2a", 2, 1);
    srow("S 4x1a", 4, 1);
    srow("S 2x2n", 2, 0);
    srow("S 4x1n", 4, 0);
    row("C 15", 3, 6, 0, 0, 0, 0, 0);
    row("C 24", 2, 6, 0, 0, 0, 0, 0);
    printf("T q");
    for (int k = 0; k < 4; k++) { flushCache(); table(k); table(k); print(k); }
    printf("\n");
    mdec_quantTable(quant, true);
    drow("D m4", 1, 4);
    drow("D c15", 3, 6);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-edge: Done.\n");
    for (;;) VSync(0);
}
