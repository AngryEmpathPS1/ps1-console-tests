/*
 * mdec/mdec-oddcol - COLOUR BEHIND N MONO BLOCKS: HOW FAR DOES THE OUTPUT STAGE COUNT? (2026-12-26, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-oddmono (7001 = 9001 = 1001): the output stage goes on counting blocks from the reset while the decoder starts each command
 * anew. Behind ONE mono block a colour macroblock comes out a block late and each quadrant takes the next quadrant's chroma. One block cannot say
 * whether the chroma's count goes round after 2, 4 or 6.
 * WHAT IT DOES. As mdec-oddmono's E: a reset, N mono blocks (8 bpp, N 0 .. 7), then a 24 bpp macroblock (blocks 20-25); every word printed, 16 a line. Then T: N 1 and two
 * macroblocks in one command (20-25, 30-35): does the count stay off for the second? Then R: a macroblock after a reset that follows an odd count: does the reset clear it?
 * Lines as mdec-oddmono's. No assertions.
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
/* two macroblocks in one command */
static void twoMb() {
    nOut = 0; stuck = false; feed((1u << 29) | (2u << 27) | (12u * 64));
    for (int i = 0; i < 6; i++) block(20 + i, 0);
    for (int i = 0; i < 6; i++) block(30 + i, 0);
    drain();
    for (uint32_t i = 0; i < nOut && i < 1024; i++) { if (i % 16 == 0) printf("T N 1 c 1 b %d:", (int)(i / 16)); printf(" %08x", (unsigned)out[i]); if (i % 16 == 15 || i == nOut - 1) printf("\n"); }
    printf("T N 1 c 1 end: %d words, status %08x%s\n", (int)nOut, (unsigned)VR32(MDEC_STAT), stuck ? " STUCK" : "");
}
static void start() { mdec_reset(); VR32(0x1F801824) = 0; mdec_quantTable(quant, true); mdec_idctTable(idct); cmdNo = 0; }
int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-oddcol\nColour behind N mono blocks. No assertions.\n\n");
    VR32(0x1F801128) = 0xFFFF; VR32(0x1F801124) = 0;
    for (int N = 0; N <= 7; N++) { start(); if (N) command("E", N, 1, N, 0, 0); command("E", N, 2, 6, 20, 0); }
    start(); command("T", 1, 1, 1, 0, 0); twoMb();
    start(); command("R", 1, 1, 1, 0, 0); start(); command("R", 1, 2, 6, 20, 0);
    mdec_reset();
    printf("\nmdec/mdec-oddcol: Done.\n");
    for (;;) VSync(0);
}
