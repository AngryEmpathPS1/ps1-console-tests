/*
 * mdec/mdec-drawn - DRAWN RUNS OF MONO AND COLOUR COMMANDS, NO RESET BETWEEN (2026-12-26, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. The rule of the two block buffers and the 2-bit count (hwtests/mdec-oddmono, mdec-oddcol) was read off those two tests: it has never met data it was
 * not made from. Main, 2026-12-26: "a drawn test that ends on odd counts would be the unseen one". And hwtests/mdec-pad counts 123 wrong words in a
 * picture behind one extra block where this core has 130, and prints no pixels.
 * WHAT IT DOES. D: 24 runs; a reset, then 4 to 7 commands drawn by a fixed seed: 1 to 5 mono blocks (8 or 4 bpp) or 1 or 2 macroblocks (24 or 15 bpp), dense blocks of drawn numbers, fed by the CPU.
 *   "D <run> c <command> <depth> n <blocks> o <words out> b <block out>: 8 row hashes" (16 bits each; at 24 bpp the low halves of words 16 and 40 of a block are left out: CPU reads take the next block's there).
 * P: a macroblock, K 0, 1, 2 extra blocks and 192 words of FE00h, then a second macroblock without a reset; the second's 192 words. No assertions.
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
static uint32_t dseed; static uint32_t draw(uint32_t n) { dseed = dseed * 1103515245u + 12345u; return ((dseed >> 16) & 0x7FFF) % n; }
static const char *const dn[4] = { "4", "8", "24", "15" }; static const int wpb[4] = { 8, 16, 48, 32 };
static void drawn(int run, int c, int depth, int blocks, int id) {
    nOut = 0; stuck = false; feed((1u << 29) | ((uint32_t)depth << 27) | (uint32_t)(blocks * 64));
    for (int i = 0; i < blocks; i++) block(id + i, 0);
    drain();
    const int w = wpb[depth], r = w / 8; const int nb = (int)nOut / w;
    if (nb * w != (int)nOut || nOut > 1024 || stuck) printf("D %d c %d %s n %d o %d ODD OUT status %08x%s\n", run, c, dn[depth], blocks, (int)nOut, (unsigned)VR32(MDEC_STAT), stuck ? " STUCK" : "");
    for (int b = 0; b < nb && (b + 1) * w <= 1024; b++) {
        printf("D %d c %d %s n %d o %d b %d:", run, c, dn[depth], blocks, (int)nOut, b);
        for (int y = 0; y < 8; y++) { uint32_t h = 2166136261u; for (int x = 0; x < r; x++) { const int k = y * r + x; uint32_t v = out[b * w + k]; if (depth == 2 && (k == 16 || k == 40)) v &= 0xFFFF0000u; h = (h ^ v) * 16777619u; h ^= h >> 13; } printf(" %04x", (unsigned)((h ^ (h >> 16)) & 0xFFFF)); }
        printf("\n");
    }
}
static void behind(int K) {
    start(); nOut = 0; stuck = false; feed((1u << 29) | (2u << 27) | (uint32_t)((6 + K) * 64 + 192));
    for (int i = 0; i < 6 + K; i++) block(20 + i, 0);
    for (int i = 0; i < 192; i++) feed(0xFE00FE00u);
    drain(); printf("P K %d first: %d words, status %08x%s\n", K, (int)nOut, (unsigned)VR32(MDEC_STAT), stuck ? " STUCK" : "");
    nOut = 0; stuck = false; feed((1u << 29) | (2u << 27) | (6u * 64)); for (int i = 0; i < 6; i++) block(30 + i, 0); drain();
    for (uint32_t i = 0; i < nOut && i < 1024; i++) { if (i % 12 == 0) printf("P K %d w %d:", K, (int)i); printf(" %08x", (unsigned)out[i]); if (i % 12 == 11 || i == nOut - 1) printf("\n"); }
    printf("P K %d second: %d words, status %08x%s\n", K, (int)nOut, (unsigned)VR32(MDEC_STAT), stuck ? " STUCK" : "");
}
int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-drawn\nDrawn runs of mono and colour, no reset between. No assertions.\n\n");
    VR32(0x1F801128) = 0xFFFF; VR32(0x1F801124) = 0;
    for (int run = 0; run < 24; run++) {
        start(); dseed = 777001u + 7919u * (uint32_t)run; draw(9);
        const int cn = 4 + (int)draw(4); int id = 40;
        for (int c = 0; c < cn; c++) { const bool col = draw(3) == 0; const int depth = col ? 2 + (int)draw(2) : (int)draw(2); const int blocks = col ? 6 * (1 + (int)draw(2)) : 1 + (int)draw(5); drawn(run, c, depth, blocks, id); id += blocks; }
    }
    for (int K = 0; K <= 2; K++) behind(K);
    mdec_reset();
    printf("\nmdec/mdec-drawn: Done.\n");
    for (;;) VSync(0);
}
