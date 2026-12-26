/*
 * mdec/mdec-racedraw2 - THE SAME ON NEW DRAWS, AND A LADDER OF EMPTY TAILS (2026-12-26, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-racedraw gave the one rule (experiments/mdec1/race/ONERULE.md) two of its numbers and showed a hole: the picture rows want a block's end code used up as it is read, DMA0's times want it behind the block's empty tail
 * (11 places 42 cycles, 27 places 106). Main: new draws, both numbers written down before the run, and tails of 5 to 40 places in steps - a slope, a slope with a floor, or a step?
 * WHAT IT DOES. R: as mdec-racedraw's, 32 runs of other draws, tails from the ladder among them. T: DMA0's and DMA1's counts against Timer 2, 4 macroblocks at 24 bpp, every block alike: 32 halfwords with t empty places behind the last level
 *   (t 0, 5 .. 30: two blocks fill a DMA0 block, so the end code of every second one is the last thing in it), and 16 halfwords with t 20, 30, 40, 49 (four fill one).
 * Kinds: 0 dense, 1 mid, 2 short, 3 the DC alone, 100 + t, 200 + t. No assertions.
 */
#include <common.h>
#include <io.h>
#include <mdec.h>
#define MDEC_STAT 0x1F801824
#define MDEC_DATA 0x1F801820
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)
static uint32_t in[1024] __attribute__((aligned(64)));
static uint32_t out[1024] __attribute__((aligned(64)));
static uint32_t seed;
static uint32_t rnd() { seed = seed * 1103515245u + 12345u; return (seed >> 16) & 0x7FFF; }
static uint32_t dseed; static uint32_t draw(uint32_t n) { dseed = dseed * 1103515245u + 12345u; return ((dseed >> 16) & 0x7FFF) % n; }
/* kind 0 dense (62 levels), 1 mid (30, runs 0 1 2 0), 2 short (6, runs of 5), 3 the DC alone; all end on the end code, an even count of halfwords */
static int block(uint16_t *h, int kind, int id, int q) {
    int n = 0; seed = 1000003u * (uint32_t)(id + 1); rnd(); const int a0 = q ? 5 : 20, a1 = q ? 7 : 30, a2 = q ? 9 : 60;
    h[n++] = (uint16_t)((q << 10) | ((int)(rnd() % 160 - 80) & 0x3FF));
    if (kind == 0) for (int k = 0; k < 62; k++) h[n++] = (uint16_t)((int)(rnd() % a0 - a0 / 2) & 0x3FF);
    if (kind == 1) for (int k = 0; k < 30; k++) h[n++] = (uint16_t)(((k % 4 == 1 ? 1 : k % 4 == 2 ? 2 : 0) << 10) | ((int)(rnd() % a1 - a1 / 2) & 0x3FF));
    if (kind == 2) for (int k = 0; k < 6; k++) h[n++] = (uint16_t)((5 << 10) | ((int)(rnd() % a2 - a2 / 2) & 0x3FF));
    if (kind >= 100) { const int lv = kind >= 200 ? 14 : 30, t = kind % 100, e = 63 - t - lv; for (int k = 0; k < lv; k++) h[n++] = (uint16_t)((((k + 1) * e / lv - k * e / lv) << 10) | ((int)(rnd() % a1 - a1 / 2) & 0x3FF)); }
    h[n++] = 0xFE00;
    return n;
}
static void waitc(uint32_t c) { uint32_t a = 0; uint16_t l = T2; while (a < c) { const uint16_t t = T2; a += (uint16_t)(t - l); l = t; } }
/* one mono block by the CPU, padded to 64 words, and all of its output read */
static void cpuMono(int id) {
    static uint16_t h[128]; int n = block(h, 0, id, 0); while (n < 128) h[n++] = 0xFE00;
    VR32(MDEC_DATA) = (1u << 29) | (1u << 27) | 64u;
    for (int i = 0; i < 64; i++) { uint32_t g = 0; while ((VR32(MDEC_STAT) & 0x40000000u) && ++g < 20000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) (void)VR32(MDEC_DATA); } VR32(MDEC_DATA) = h[2 * i] | ((uint32_t)h[2 * i + 1] << 16); }
    uint32_t idle = 0; uint16_t l = T2; while (idle < 25000) { const uint16_t t = T2; idle += (uint16_t)(t - l); l = t; if (!(VR32(MDEC_STAT) & 0x80000000u)) { (void)VR32(MDEC_DATA); idle = 0; } }
}
static const char *const dn[4] = { "4", "8", "24", "15" }; static const int wpb[4] = { 8, 16, 48, 32 };
static uint32_t OW(int i) { return VR32((uint32_t)&out[i] & 0x1FFFFFFF); }
static int build(const int *kinds, int blocks, int id, int q) { int n = 0; uint16_t *hw = (uint16_t *)in; for (int b = 0; b < blocks; b++) n += block(hw + n, kinds[b], id + b, q); while (n & 63) hw[n++] = 0xFE00; return n / 2; }
static void arm(int depth, int iw, int words) {
    VR32(MDEC_STAT) = 0x60000000u;
    VR32(0x1F801090) = (uint32_t)out & 0xFFFFFF; VR32(0x1F801094) = ((uint32_t)(words / 32) << 16) | 32; VR32(0x1F801098) = 0x01000200;
    VR32(0x1F801080) = (uint32_t)in & 0xFFFFFF; VR32(0x1F801084) = ((uint32_t)(iw / 32) << 16) | 32;
    VR32(MDEC_DATA) = (1u << 29) | ((uint32_t)depth << 27) | (uint32_t)iw;
}
static void run(int r, int N, int depth, int q, const int *kinds, int go) {
    const int col = depth >= 2, blocks = col ? 12 : 8, no = col ? 8 : 8, words = no * wpb[depth], rw = wpb[depth] / 8, iw = build(kinds, blocks, 20 + 12 * r, q);
    mdec_reset(); mdec_quantTable(quant, true); mdec_idctTable(idct); VR32(0x1F8010F0) = VR32(0x1F8010F0) | 0x88;
    for (int i = 0; i < N; i++) cpuMono(i);
    for (int i = 0; i < words; i++) VR32((uint32_t)&out[i] & 0x1FFFFFFF) = 0xDEAD0000u + i;
    arm(depth, iw, words); VR32(0x1F801088) = 0x01000201; waitc(40000);
    const uint32_t c0 = VR32(0x1F801088), c1 = VR32(0x1F801098), st = VR32(MDEC_STAT); const bool bad = ((c0 | c1) & 0x01000000u) != 0; if (bad) { VR32(0x1F801088) = 0; VR32(0x1F801098) = 0; }
    uint32_t all = 2166136261u; for (int i = 0; i < words; i++) { all = (all ^ OW(i)) * 16777619u; all ^= all >> 13; }
    if (go == 0) for (int b = 0; b < no; b++) {
        printf("R %d N %d %s q %d k ", r, N, dn[depth], q); for (int i = 0; i < blocks; i++) printf("%s%d", i ? "," : "", kinds[i]); printf(" b %d:", b);
        for (int y = 0; y < 8; y++) { uint32_t h = 2166136261u; for (int x = 0; x < rw; x++) { const int w = col ? (b >> 2) * 4 * wpb[depth] + (((b >> 1) & 1) * 8 + y) * 2 * rw + (b & 1) * rw + x : b * wpb[depth] + y * rw + x; h = (h ^ OW(w)) * 16777619u; h ^= h >> 13; } printf(" %04x", (unsigned)((h ^ (h >> 16)) & 0xFFFF)); }
        printf("\n");
    }
    printf("R %d go %d in %d all %08x status %08x%s\n", r, go, iw, (unsigned)all, (unsigned)st, bad ? " STUCK" : "");
}
static uint16_t tl[200]; static uint32_t bl[200];
static void times(const char *name, const int *kinds, int go) {
    const int iw = build(kinds, 24, 500, 0), words = 768; mdec_reset(); mdec_quantTable(quant, true); mdec_idctTable(idct); VR32(0x1F8010F0) = VR32(0x1F8010F0) | 0x88;
    int n = 0; volatile uint32_t *const b0 = (volatile uint32_t *)0xBF801084, *const b1 = (volatile uint32_t *)0xBF801094;
    for (int pass = 0; pass < 2; pass++) {   /* the first pass warms the loop's code; the second is printed */
        VR32(MDEC_STAT) = 0x80000000u; for (int i = 0; i < 8; i++) (void)VR32(MDEC_STAT); mdec_quantTable(quant, true); mdec_idctTable(idct);
        arm(2, iw, words); n = 0; const uint16_t t0 = T2; VR32(0x1F801088) = 0x01000201; uint32_t last = 0xFFFFFFFF; uint16_t t = t0;
        while ((uint16_t)(t - t0) < 24000) { const uint32_t v = ((*b0 >> 16) << 16) | (*b1 >> 16); t = T2; if (v != last && n < 200) { tl[n] = (uint16_t)(t - t0); bl[n++] = v; last = v; } }
        VR32(0x1F801088) = 0; VR32(0x1F801098) = 0;
    }
    printf("T %s go %d in %d DMA0 left/time:", name, go, iw / 32); uint32_t p = 0xFFFF; for (int i = 0; i < n; i++) if ((bl[i] >> 16) != p) { p = bl[i] >> 16; printf(" %d/%d", (int)p, (int)tl[i]); }
    printf("\nT %s go %d DMA1 left/time:", name, go); p = 0xFFFF; for (int i = 0; i < n; i++) if ((bl[i] & 0xFFFF) != p) { p = bl[i] & 0xFFFF; printf(" %d/%d", (int)p, (int)tl[i]); }
    printf("\n");
}
int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-racedraw2\nThe two block buffers' race on drawn commands, fed by DMA0 and taken by DMA1. No assertions.\n\n");
    VR32(0x1F801128) = 0xFFFF; VR32(0x1F801124) = 0;
    int kinds[24]; static const int lad[11] = { 100, 105, 110, 115, 120, 125, 130, 220, 230, 240, 249 };
    for (int r = 0; r < 32; r++) {
        dseed = 902107u + 7907u * (uint32_t)r; draw(5); const int depth = r % 4, N = r % 8 == 7 ? 2 : (draw(2) ? 1 : 3), q = (int)draw(3), mode = (int)draw(3);
        for (int i = 0; i < 12; i++) kinds[i] = mode == 0 ? (int)draw(2) : mode == 1 ? (int)draw(4) : lad[draw(11)];
        run(r, N, depth, q, kinds, 0); run(r, N, depth, q, kinds, 1);
    }
    for (int g = 0; g < 2; g++) for (int k = 0; k < 11; k++) { for (int i = 0; i < 24; i++) kinds[i] = lad[k]; char nm[8]; sprintf(nm, "%d", lad[k]); times(nm, kinds, g); }
    mdec_reset();
    printf("\nmdec/mdec-racedraw2: Done.\n");
    for (;;) VSync(0);
}
