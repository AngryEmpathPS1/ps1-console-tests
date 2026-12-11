/*
 * mdec/mdec-drain - DMA1 draining an output FIFO that is ALREADY full, by block size (2026-12-11, the MDEC session with the CD
 * session; the owner is AngryEmpath). The CD session's DMA3 (hwtests/cd-dma3len): no excess up to ~9 words, then ~3 cycles every
 * 8 words, restarting with every DMA, CPU-side. mdec-edge2/4: DMA1's later blocks land +27..+54 flat, hidden under the MDEC's pace.
 * Here the decode (4 bpp, DC-only, 1/2/4 blocks = 8/16/32 words, padded DMA0) is done before DMA1 is armed (at 4,096 cycles), so
 * DMA1 runs at its own pace; bs 1, 2, 4, 8, 16, 32 (one block where bs >= the words). Printed per row: E = CHCR seen clear minus
 * the arming (cold and warm, four skews of 0/5/10/15 nops), polled by CHCR only. A per-word cost past ~9 words restarting per DMA:
 * E grows with words, flat in bs; restarting per block: E falls as bs shrinks below 9; a per-block cost: E grows with the blocks.
 * The text below is mdec-dma1late's, whose code this copies.
 *
 * mdec/mdec-dma1late - a mono decode's end by how late DMA1 is armed after DMA0: how far the decoder runs ahead with nobody reading
 * (2026-12-11, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. v0.377.440 (land_mdecmono) left the run-ahead unmeasured ("no row went past 32 words"; the core holds at the output FIFO's
 * words). fuzz-3's pm6 on 440 (experiments/fuzz-all/scoreboard/pm6-440): pair 5 (DMA0 then DMA1, gap = that many ALU instructions
 * between the two CHCR stores) reads -47 / -56 / -72 / -103 at gaps 0 / 4 / 16 / 64 - the console's end follows DMA1's arming, the
 * core's does not.
 *
 * WHAT IT DOES. A padded mono decode (4 bpp 4 and 8 blocks, 8 bpp 4 blocks; DC-only blocks; the command and DMA0 of its 32 words, DMA1
 * in blocks of 8 words): control 60000000h, the command, DMA0's CHCR, then DMA1's CHCR after D: D = 0, 4, 16, 64 nops (cached, as pm6's
 * warm runs) or D = 128 ... 8192 cycles on Timer 2. Each row twice back to back (C: its code from RAM after FlushCache, W: cached).
 * Printed: END (both channels done) and F (DMA1's MADR first seen moved), cycles from the command store.
 *
 * READ IT LIKE THIS. A decoder that runs ahead while DMA1 is off: END flat in D until D passes the decode, then D + the drain. One that
 * waits for DMA1: END = D + a constant. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-dma1late --raw`.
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
#define LIMIT     60000u

static uint32_t in[64];
static uint32_t out[64];

static int build(int n) {
    uint16_t *hw = (uint16_t *)in;
    int h = 0;
    for (int b = 0; b < n; b++) { hw[h++] = (1 << 10) | ((b * 37 + 11) & 0xFF); hw[h++] = 0xFE00; }
    int w = h / 2;
    while (w < 32) in[w++] = 0xFE00FE00;
    return w;
}
static uint32_t clk; static uint16_t last;
static inline uint32_t now() { const uint16_t t = readTimer(2); clk += (uint16_t)(t - last); last = t; return clk; }
static void resetMdec() {
    mdec_ctrl(1u << 31);
    read32(MDEC_STAT); read32(MDEC_STAT); read32(MDEC_STAT);
    write32(DPCR, read32(DPCR) | 0x88);
}
static void stopAll() {
    write32(DMA0_CHCR, read32(DMA0_CHCR) & ~0x01000000u);
    write32(DMA1_CHCR, read32(DMA1_CHCR) & ~0x01000000u);
}

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
struct Res { uint32_t end, first; };
static int g_depth, g_w, g_ow;

static void setup() {
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | g_w);
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((g_ow / 8) << 16) | 8);
    for (int i = 0; i < 64; i++) out[i] = 0xA5A5A5A5u;
}
static int g_bs;
static void finish(Res &r) {
    r.first = 0;
    for (;;) {
        const uint32_t c = now();
        if (!(*(volatile uint32_t *)0xBF801098 & 0x01000000)) { r.end = c; return; }
        if (c > LIMIT) { r.end = 0; stopAll(); resetMdec(); return; }
    }
}
template <int K> static void __attribute__((noinline)) drainAt(Res &r) {
    setup();
    write32(DMA1_BCR, ((g_ow / g_bs) << 16) | g_bs);
    clk = 0; last = readTimer(2);
    write32(MDEC_CMD, (1u << 29) | (g_depth << 27) | (g_w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    while (now() < 4096) { }
    __asm__ volatile(".set noreorder\n.rept %0\nnop\n.endr\n.set reorder" : : "i"(K) : "memory");
    const uint32_t a = now();
    write32(DMA1_CHCR, 0x01000200);
    finish(r);
    r.end = r.end ? r.end - a : 0;
}
template <int N> static void __attribute__((noinline)) armNops(Res &r) {
    setup();
    clk = 0; last = readTimer(2);
    write32(MDEC_CMD, (1u << 29) | (g_depth << 27) | (g_w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    __asm__ volatile(".set noreorder\n.rept %0\nnop\n.endr\n.set reorder" : : "i"(N) : "memory");
    write32(DMA1_CHCR, 0x01000200);
    finish(r);
}
static void __attribute__((noinline)) armTimed(Res &r, uint32_t d) {
    setup();
    clk = 0; last = readTimer(2);
    write32(MDEC_CMD, (1u << 29) | (g_depth << 27) | (g_w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    while (now() < d) { }
    write32(DMA1_CHCR, 0x01000200);
    finish(r);
}
static const int NN = 4;
static const uint32_t DT[] = { 128, 256, 512, 768, 1024, 1536, 2048, 3072, 4096, 6144, 8192 };
static const int NT = sizeof(DT) / sizeof(DT[0]);
typedef void (*Fn)(Res &);
static const Fn FN[NN] = { armNops<0>, armNops<4>, armNops<16>, armNops<64> };
static const int DN[NN] = { 0, 4, 16, 64 };

static void one(int i, Res &r) { if (i < NN) FN[i](r); else armTimed(r, DT[i - NN]); }

static void drainRow(int n, int bs) {
    g_depth = 0; g_w = build(n); g_ow = n * 8; g_bs = bs;
    printf("4bpp w%d bs%d:", g_ow, bs);
    static const Fn DF[4] = { drainAt<0>, drainAt<5>, drainAt<10>, drainAt<15> };
    for (int k = 0; k < 4; k++) {
        Res c, w;
        flushCache();
        DF[k](c); resetMdec();
        DF[k](w); resetMdec();
        printf(" %u/%u", (unsigned)c.end, (unsigned)w.end);
    }
    printf("\n");
}
static void rowSet(int depth, int n) {
    g_depth = depth; g_w = build(n); g_ow = n * (depth ? 16 : 8);
    printf("%s n%d:", depth ? "8bpp" : "4bpp", n);
    for (int i = 0; i < NN + NT; i++) {
        Res c, w;
        flushCache();
        one(i, c);
        one(i, w);
        printf(" D%u %u/%u %u/%u", (unsigned)(i < NN ? DN[i] : DT[i - NN]), (unsigned)c.end, (unsigned)c.first, (unsigned)w.end, (unsigned)w.first);
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-drain\n");
    printf("DMA1 armed at 4096 cycles on a finished 4 bpp decode (w words in the FIFO), by block size: per skew cold/warm cycles\n");
    printf("from DMA1's CHCR store to CHCR seen clear. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    resetMdec();
    static const int BS[] = { 1, 2, 4, 8, 16, 32 };
    for (int n = 1; n <= 4; n *= 2)
        for (int i = 0; i < 6; i++) if (BS[i] <= n * 8) drainRow(n, BS[i]);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-drain: Done.\n");
    for (;;) VSync(0);
}
