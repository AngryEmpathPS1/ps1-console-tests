/*
 * mdec/mdec-dma1late2 - a mono decode's DMA1 blocks one by one when DMA1 is armed late: how the blocks the decoder held come out
 * (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-dma1late (SCPH-7001 / 7501-u2 / 7502): with DMA1 armed D >= 2048 after DMA0, an 8 bpp 4-block decode ends ~308
 * cycles after DMA1's first move on every console, this core's 635; a 4 bpp 8-block one ~892, here 884. The core's decoder holds at 45
 * words (2 blocks at 8 bpp, 5 at 4 bpp) and steps the rest at its 512-cycle block clock. Holding by blocks or by more words fits one
 * depth and not the other (experiments/zr/_mkmonocap.js: 3 blocks deadlocks 4 bpp, 48 words 8 bpp 187 and 4 bpp 380). So the question
 * is how the held and remaining blocks reach DMA1 once it runs: F and END alone cannot say.
 *
 * WHAT IT DOES. mdec-dma1late's padded mono decodes (DC-only blocks; DMA0 the command's 32 words, DMA1 in 8-word blocks), DMA1 armed
 * at once (D0) or D = 2048 / 4096 / 8192 cycles after DMA0 on Timer 2. A tight poll of DMA1's MADR prints every move: the cycle (from
 * the command store) and the words moved so far, then END (both channels done). 4 bpp n4 / n8, 8 bpp n2 / n3 / n4; each row cold
 * (after FlushCache) and warm.
 *
 * READ IT LIKE THIS. "R depth nN Dd arm: t:words ... END e". The poll costs ~20 cycles a turn. No assertions - compare against your
 * emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-dma1late2 --raw`.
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
struct Res { uint32_t end, n, t[20], w[20]; };
static int g_depth, g_w, g_ow;

static void setup() {
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | g_w);
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((g_ow / 8) << 16) | 8);
    for (int i = 0; i < 64; i++) out[i] = 0xA5A5A5A5u;
}
static void finish(Res &r) {
    r.n = 0;
    const uint32_t o = (uint32_t)out & 0xFFFFFF;
    uint32_t lastM = o;
    for (;;) {
        const uint32_t m = read32(DMA1_MADR);
        const uint32_t c = now();
        if (m != lastM && r.n < 20) { r.t[r.n] = c; r.w[r.n] = (m - o) >> 2; r.n++; lastM = m; }
        if (m - o >= (uint32_t)g_ow * 4 || (c & 7) == 0) {
            if (!(read32(DMA0_CHCR) & 0x01000000) && !(read32(DMA1_CHCR) & 0x01000000)) { r.end = now(); return; }
        }
        if (c > LIMIT) { r.end = 0; stopAll(); resetMdec(); return; }
    }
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
static const uint32_t DT[] = { 2048, 4096, 8192 };
static const int NT = sizeof(DT) / sizeof(DT[0]);
static void one(int i, Res &r) { if (i == 0) armNops<0>(r); else armTimed(r, DT[i - 1]); }
static void pr(const char *arm, Res &r) {
    printf(" %s:", arm);
    for (uint32_t k = 0; k < r.n; k++) printf(" %u:%u", (unsigned)r.t[k], (unsigned)r.w[k]);
    printf(" END %u", (unsigned)r.end);
}

static void rowSet(int depth, int n) {
    g_depth = depth; g_w = build(n); g_ow = n * (depth ? 16 : 8);
    for (int i = 0; i < 1 + NT; i++) {
        Res c, w;
        flushCache();
        one(i, c);
        one(i, w);
        printf("R %s n%d D%u", depth ? "8bpp" : "4bpp", n, (unsigned)(i ? DT[i - 1] : 0));
        pr("C", c); pr("W", w);
        printf("\n");
    }
}

int main() {
    printf("\nmdec/mdec-dma1late2\n");
    printf("A padded mono decode, DMA1 armed D after DMA0: every DMA1 MADR move (cycle:words), then END. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    resetMdec();
    rowSet(0, 4);
    rowSet(0, 8);
    rowSet(1, 2);
    rowSet(1, 3);
    rowSet(1, 4);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-dma1late2: Done.\n");
    for (;;) VSync(0);
}
