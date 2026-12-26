/*
 * mdec/mdec-oddmono - MONO BLOCKS BEHIND AN ODD COUNT OF THEM (2026-12-26, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. The words that came out past a mono block in hwtests/mdec-qbias and mdec-round (old words left in the input buffer, 51 logs) fit one rule
 * (experiments/findings2/fresh-dma-b/REPORT.md, M59): once the mono blocks put out since the reset add up to an odd number, row r (0-7) of a block is
 * made from its own coefficients at 0 .. 16r-3 only and from the block BEFORE's at all the places after. There the block behind was always
 * flat and nobody chose it. Here every block is chosen, all 64 coefficients of it, and nothing is left over from before.
 *
 * WHAT IT DOES. Blocks of a DC and 63 random levels (q_scale 0: a level goes to its place k as it is), padded with FE00h to 64 words each. A
 * reset; a command of N blocks; when it is out and the MDEC idle, a command of 4 more, no reset between. Every word is printed.
 *   A  8 bpp, N 0 .. 4        B  4 bpp, N 0 .. 3
 *   C  a colour macroblock (24 bpp) first, then as A with N 0, 1
 *   D  five commands of one block each
 *   E  N 0, 1 and then a COLOUR macroblock (24 bpp): do six blocks behind an odd count come out right? (what a movie would see)
 *   Q  as A with q_scale 1, N 0, 1: the levels come in zigzag order, so a cut by place and a cut by order of arrival differ
 * "<case> N <n> c <command> b <block>: <words>"; E prints its 192 words 16 a line. No assertions.
 */
#include <common.h>
#include <io.h>
#include <mdec.h>
#define MDEC_STAT 0x1F801824
#define MDEC_DATA 0x1F801820
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)
static uint32_t out[1024]; static uint32_t nOut;
static uint32_t seed;
static uint32_t rnd() { seed = seed * 1103515245u + 12345u; return (seed >> 16) & 0x7FFF; }
static void take() { const uint32_t v = VR32(MDEC_DATA); if (nOut < 1024) out[nOut] = v; nOut++; }
static bool stuck;
static void feed(uint32_t v) {   /* bounded: input full and nothing to read for 20,000 looks = given up */
    uint32_t g = 0;
    for (;;) { const uint32_t s = VR32(MDEC_STAT); if (!(s & 0x40000000u)) break; if (!(s & 0x80000000u)) { take(); g = 0; } else if (++g > 20000) { stuck = true; return; } }
    VR32(MDEC_DATA) = v;
}
static void drain() {   /* till ~25,000 cycles pass with nothing to read */
    uint32_t idle = 0; uint16_t lt = T2;
    while (idle < 25000 && nOut < 4000) { const uint16_t t = T2; idle += (uint16_t)(t - lt); lt = t; if (!(VR32(MDEC_STAT) & 0x80000000u)) { take(); idle = 0; } }
}
/* a level of -10 .. 9 and a DC of -80 .. 79: larger ones (40, 200) saturated most pixels, which hides a row made of two blocks */
static void block(int id, int q) {
    uint16_t h[128]; seed = 1000003u * (uint32_t)(id + 1); rnd();
    h[0] = (uint16_t)((q << 10) | ((rnd() % 160 - 80) & 0x3FF));
    for (int k = 1; k < 64; k++) h[k] = (uint16_t)((int)(rnd() % 20 - 10) & 0x3FF);
    for (int k = 64; k < 128; k++) h[k] = 0xFE00;
    for (int i = 0; i < 128; i += 2) feed(h[i] | ((uint32_t)h[i + 1] << 16));
}
static int cmdNo;
/* n blocks from block id; depth 0 4 bpp, 1 8 bpp, 2 24 bpp */
static void command(const char *name, int N, int depth, int n, int id, int q) {
    nOut = 0; stuck = false;
    feed((1u << 29) | ((uint32_t)depth << 27) | (uint32_t)(n * 64));
    for (int i = 0; i < n; i++) block(id + i, q);
    drain();
    const uint32_t per = depth == 0 ? 8 : 16;
    for (uint32_t i = 0; i < nOut && i < 1024; i++) {
        if (i % per == 0) printf("%s N %d c %d b %d:", name, N, cmdNo, (int)(i / per));
        printf(" %08x", (unsigned)out[i]);
        if (i % per == per - 1 || i == nOut - 1) printf("\n");
    }
    printf("%s N %d c %d end: %d words, status %08x%s\n", name, N, cmdNo, (int)nOut, (unsigned)VR32(MDEC_STAT), stuck ? " STUCK" : "");
    cmdNo++;
}
static void start() { mdec_reset(); VR32(0x1F801824) = 0; mdec_quantTable(quant, true); mdec_idctTable(idct); cmdNo = 0; }
int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-oddmono\nMono blocks behind an odd count of them. No assertions.\n\n");
    VR32(0x1F801128) = 0xFFFF; VR32(0x1F801124) = 0;
    for (int N = 0; N <= 4; N++) { start(); if (N) command("A", N, 1, N, 0, 0); command("A", N, 1, 4, 10, 0); }
    for (int N = 0; N <= 3; N++) { start(); if (N) command("B", N, 0, N, 0, 0); command("B", N, 0, 4, 10, 0); }
    for (int N = 0; N <= 1; N++) { start(); command("C", N, 2, 6, 20, 0); if (N) command("C", N, 1, N, 0, 0); command("C", N, 1, 4, 10, 0); }
    start(); for (int i = 0; i < 5; i++) command("D", 1, 1, 1, i, 0);
    for (int N = 0; N <= 1; N++) { start(); if (N) command("E", N, 1, N, 0, 0); command("E", N, 2, 6, 20, 0); }
    for (int N = 0; N <= 1; N++) { start(); if (N) command("Q", N, 1, N, 0, 1); command("Q", N, 1, 4, 10, 1); }
    mdec_reset();
    printf("\nmdec/mdec-oddmono: Done.\n");
    for (;;) VSync(0);
}
