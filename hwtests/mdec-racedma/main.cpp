/*
 * mdec/mdec-racedma - THE RACE OF THE TWO BLOCK BUFFERS WITHOUT THE CPU IN IT (2026-12-26, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. Behind an odd count of blocks the MDEC shows each place the block before, out of a buffer the block after is being written into (hwtests/mdec-oddmono, mdec-oddcol). There the CPU fed
 * and read, so when a block's words came and when the output stood still were the loop's. Here DMA0 feeds and DMA1 takes: what is left is the decoder's own writing against its own reading
 * (experiments/mdec1/race/DESIGN.md).
 * WHAT IT DOES. A reset; N mono blocks by the CPU (N 0: the control, 1); then one command by DMA0 (blocks of 32 words) with DMA1 armed before it (32 words): 8 mono blocks at 8 bpp, or 2 macroblocks at 24 or
 * 15 bpp (4 for the short ones, the first 2 printed). Blocks at q_scale 0, a level at its place k as it comes:
 *   dense  DC, 62 levels, the end code (32 words)      mid  DC, 30 levels at runs 0, 1, 2, 0 ..., the end code (16 words)      short  DC, 6 levels at runs of 5, the end code (4 words)
 * "N <n> <kind> <depth> w <word>: 8 words"; a second go of each prints only its hash. No assertions.
 */
#include <common.h>
#include <io.h>
#include <mdec.h>
#define MDEC_STAT 0x1F801824
#define MDEC_DATA 0x1F801820
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)
static uint32_t in[512] __attribute__((aligned(64)));
static uint32_t out[1024] __attribute__((aligned(64)));
static uint32_t seed;
static uint32_t rnd() { seed = seed * 1103515245u + 12345u; return (seed >> 16) & 0x7FFF; }
static int block(uint16_t *h, int kind, int id) {
    int n = 0; seed = 1000003u * (uint32_t)(id + 1); rnd();
    h[n++] = (uint16_t)((int)(rnd() % 160 - 80) & 0x3FF);
    if (kind == 0) for (int k = 0; k < 62; k++) h[n++] = (uint16_t)((int)(rnd() % 20 - 10) & 0x3FF);
    if (kind == 1) for (int k = 0; k < 30; k++) h[n++] = (uint16_t)(((k % 4 == 1 ? 1 : k % 4 == 2 ? 2 : 0) << 10) | ((int)(rnd() % 30 - 15) & 0x3FF));
    if (kind == 2) for (int k = 0; k < 6; k++) h[n++] = (uint16_t)((5 << 10) | ((int)(rnd() % 60 - 30) & 0x3FF));
    h[n++] = 0xFE00;
    return n;
}
static void waitc(uint32_t c) { uint32_t a = 0; uint16_t l = T2; while (a < c) { const uint16_t t = T2; a += (uint16_t)(t - l); l = t; } }
/* one mono block by the CPU, padded to 64 words, and all of its output read */
static void cpuMono(int id) {
    static uint16_t h[128]; int n = block(h, 0, id); while (n < 128) h[n++] = 0xFE00;
    VR32(MDEC_DATA) = (1u << 29) | (1u << 27) | 64u;
    for (int i = 0; i < 64; i++) { uint32_t g = 0; while ((VR32(MDEC_STAT) & 0x40000000u) && ++g < 20000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) (void)VR32(MDEC_DATA); } VR32(MDEC_DATA) = h[2 * i] | ((uint32_t)h[2 * i + 1] << 16); }
    uint32_t idle = 0; uint16_t l = T2; while (idle < 25000) { const uint16_t t = T2; idle += (uint16_t)(t - l); l = t; if (!(VR32(MDEC_STAT) & 0x80000000u)) { (void)VR32(MDEC_DATA); idle = 0; } }
}
static const char *const kn[3] = { "dense", "mid", "short" };
static void run(int N, int kind, int depth, int go) {
    const int blocks = depth == 1 ? 8 : kind == 2 ? 24 : 12, words = depth == 1 ? 128 : (blocks / 6) * (depth == 2 ? 192 : 128), show = depth == 1 ? 128 : 2 * (depth == 2 ? 192 : 128);
    int n = 0; uint16_t *hw = (uint16_t *)in; for (int b = 0; b < blocks; b++) n += block(hw + n, kind, 20 + b);
    const int iw = n / 2;
    mdec_reset(); mdec_quantTable(quant, true); mdec_idctTable(idct);
    VR32(0x1F8010F0) = VR32(0x1F8010F0) | 0x88;
    for (int i = 0; i < N; i++) cpuMono(i);
    for (int i = 0; i < words; i++) VR32((uint32_t)&out[i] & 0x1FFFFFFF) = 0xDEAD0000u + i;
    VR32(MDEC_STAT) = 0x60000000u;
    VR32(0x1F801090) = (uint32_t)out & 0xFFFFFF; VR32(0x1F801094) = ((uint32_t)(words / 32) << 16) | 32; VR32(0x1F801098) = 0x01000200;
    VR32(0x1F801080) = (uint32_t)in & 0xFFFFFF; VR32(0x1F801084) = ((uint32_t)(iw / 32) << 16) | 32;
    VR32(MDEC_DATA) = (1u << 29) | ((uint32_t)depth << 27) | (uint32_t)iw;
    VR32(0x1F801088) = 0x01000201;
    waitc(60000);   /* 4 macroblocks take about 13,000; nothing on the bus from here till then but this loop's timer reads */
    const uint32_t c0 = VR32(0x1F801088), c1 = VR32(0x1F801098), st = VR32(MDEC_STAT); const bool bad = ((c0 | c1) & 0x01000000u) != 0;
    if (bad) { VR32(0x1F801088) = 0; VR32(0x1F801098) = 0; }
    const char *const dn = depth == 1 ? "8" : depth == 2 ? "24" : "15";
    uint32_t h = 2166136261u; for (int i = 0; i < show; i++) { h = (h ^ VR32((uint32_t)&out[i] & 0x1FFFFFFF)) * 16777619u; h ^= h >> 13; }
    if (go == 0) for (int i = 0; i < show; i += 8) { printf("N %d %s %s w %d:", N, kn[kind], dn, i); for (int j = 0; j < 8; j++) printf(" %08x", (unsigned)VR32((uint32_t)&out[i + j] & 0x1FFFFFFF)); printf("\n"); }
    printf("N %d %s %s go %d in %d hash %08x status %08x%s\n", N, kn[kind], dn, go, iw, (unsigned)h, (unsigned)st, bad ? " STUCK" : "");
}
int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-racedma\nThe two block buffers' race, fed by DMA0 and taken by DMA1. No assertions.\n\n");
    VR32(0x1F801128) = 0xFFFF; VR32(0x1F801124) = 0;
    for (int kind = 0; kind < 3; kind++) for (int depth = 1; depth <= 3; depth++) for (int N = 0; N < 2; N++) for (int go = 0; go < 4; go++) run(N, kind, depth, go);
    mdec_reset();
    printf("\nmdec/mdec-racedma: Done.\n");
    for (;;) VSync(0);
}
