/*
 * mdec/mdec-rules2 - the two rows of mdec-rules its print could not explain (2026-12-23, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. mdec-rules on the 7001 and 9001 (three lock phases alike): a CPU read of 1, 4 or 40 words changes nothing in what DMA1 then gets, but its blocks
 * were flat, so the words' order is not known; what DMA1 gets past the output's end is not zeros, and not known; and 21 mono blocks whose DC is not 0,
 * under a luma table with entry 0 = 0, came out as 20.
 *
 * WHAT IT DOES. Every row from a reset with both tables loaded; every wait bounded.
 *   REF  one 15 bpp macroblock of blocks with a gradient, all 128 words read by the CPU, in order
 *   P n  the CPU reads n words, DMA1 takes 32 x k; then the CPU's rest: each word as its place in REF (the first place that holds it; -- = nowhere)
 *   Z    dc / table entry / blocks: words out, and per block the first word and a hash
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js mdec-rules2 --raw`.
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
#define MDEC_DATA 0x1F801820
#define MDEC_STAT 0x1F801824
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)
#define BUSY 0x01000000u
#define FILL 0xA5A5A5A5u
#define OUTW (512)

static uint32_t in[256];
static uint32_t tab[32];
static uint32_t out[OUTW] __attribute__((aligned(16)));

static void waitc(uint32_t c) { uint32_t acc = 0; uint16_t lt = T2; while (acc < c) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }
/* until (reg & mask) == want, at most c cycles; true = it came */
static bool waitFor(uint32_t reg, uint32_t mask, uint32_t want, uint32_t c) {
    uint32_t acc = 0; uint16_t lt = T2;
    for (;;) { if ((VR32(reg) & mask) == want) return true; const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; if (acc >= c) return false; }
}
static void feed(uint32_t v) { waitFor(MDEC_STAT, 1u << 30, 0, 20000); write32(MDEC_DATA, v); }
static void stopDma() { write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~BUSY); write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~BUSY); }
static void resetMdec() { stopDma(); mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void tables(int q0) {
    feed(0x40000001u);
    for (int i = 0; i < 32; i++) { uint32_t w = quant[i * 4] | (quant[i * 4 + 1] << 8) | (quant[i * 4 + 2] << 16) | ((uint32_t)quant[i * 4 + 3] << 24); if (q0 >= 0 && !(i & 15)) w = (w & ~0xFFu) | (uint32_t)q0; feed(w); }
    feed(0x60000000u);
    for (int i = 0; i < 32; i++) feed((uint16_t)idct[i * 2] | ((uint32_t)(uint16_t)idct[i * 2 + 1] << 16));
    waitFor(MDEC_STAT, 1u << 29, 0, 20000);
}
static uint32_t cpu[512], ref[128];
static int drain(uint32_t *to, int max) {
    int n = 0; uint32_t idle = 0; uint16_t lt = T2;
    while (idle < 25000 && n < max) { const uint16_t t = T2; idle += (uint16_t)(t - lt); lt = t; if (!(VR32(MDEC_STAT) & 0x80000000u)) { to[n++] = VR32(MDEC_DATA); idle = 0; } }
    return n;
}
/* six blocks, each a DC and a horizontal and a vertical slope of its own: no two words of the macroblock alike, as far as 15 bits allow */
static void begin() {
    uint16_t *h = (uint16_t *)in; int n = 0;
    /* DC, then the first two ACs (across, down) and the fourth: DC Cr / Cb 0 */
    static const int16_t C[6][4] = { { 0, 170, -150, 60 }, { 0, -140, 180, 50 }, { -170, 120, 90, 40 }, { -60, -110, 130, -45 }, { 60, 140, -100, 35 }, { 170, -90, -120, -50 } };
    for (int b = 0; b < 6; b++) { h[n++] = (1u << 10) | (C[b][0] & 0x3FF); h[n++] = C[b][1] & 0x3FF; h[n++] = C[b][2] & 0x3FF; h[n++] = (1 << 10) | (C[b][3] & 0x3FF); h[n++] = 0xFE00; }
    while (n < 64) h[n++] = 0xFE00;
    resetMdec(); mdec_ctrl(0); tables(-1); for (int i = 0; i < OUTW; i++) out[i] = FILL;
    mdec_ctrl(0x60000000u);
    write32(MDEC_DATA, (1u << 29) | (3u << 27) | 32);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | 32); write32(DMA0_CHCR, 0x01000201);
}
static void place(uint32_t v) { for (int i = 0; i < 128; i++) if (ref[i] == v) { printf(" %d", i); return; } printf(" --"); }
static void rowP(int n, int k) {
    begin(); int got = 0;
    for (; got < n; got++) { if (!waitFor(MDEC_STAT, 1u << 31, 0, 20000)) break; cpu[got] = VR32(MDEC_DATA); }
    waitc(3000);
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF); write32(DMA1_BCR, (k << 16) | 32); write32(DMA1_CHCR, 0x01000200);
    const bool ok = waitFor(DMA1_CHCR, BUSY, 0, 40000);
    const uint32_t s = VR32(MDEC_STAT); stopDma();
    const int left = drain(cpu + 128, 256);
    printf("P %d then 32x%d: got %d %s status %08x left %d\n  cpu:", n, k, got, ok ? "done" : "WAITS", (unsigned)s, left);
    for (int i = 0; i < got && i < 8; i++) place(cpu[i]);
    for (int i = 0; i < 160; i += 32) { bool any = false; for (int j = 0; j < 32; j++) if (((volatile uint32_t *)out)[i + j] != FILL) any = true; if (!any) continue; printf("\n  ram %d:", i); for (int j = 0; j < 32; j++) { if (((volatile uint32_t *)out)[i + j] == FILL) printf(" ."); else place(out[i + j]); } }
    printf("\n  rest:"); for (int i = 0; i < left && i < 8; i++) place(cpu[128 + i]);
    if (left > 8) { printf(" ..."); for (int i = left - 4; i < left; i++) place(cpu[128 + i]); }
    printf("\n");
}
static void rowZ(int dc, int q0, int blocks) {
    uint16_t *h = (uint16_t *)in; int n = 0;
    resetMdec(); mdec_ctrl(0); tables(q0);
    for (int b = 0; b < blocks; b++) { h[n++] = (1u << 10) | (dc & 0x3FF); h[n++] = (uint16_t)(((b % 5) << 10) | (3 + b)); h[n++] = 0xFE00; }
    while (n < 64) h[n++] = 0xFE00;
    write32(MDEC_DATA, (1u << 29) | (1u << 27) | 32);
    for (int k = 0; k < 32; k++) feed(((volatile uint32_t *)in)[k]);
    const int w = drain(cpu, 512);
    printf("Z dc %d q0 %d blocks %d: words %d status %08x\n ", dc, q0, blocks, w, (unsigned)VR32(MDEC_STAT));
    for (int b = 0; b * 16 < w; b++) { uint32_t x = 2166136261u; for (int i = 0; i < 16; i++) x = (x ^ cpu[b * 16 + i]) * 16777619u; printf(" %08x/%04x", (unsigned)cpu[b * 16], (unsigned)(x >> 16)); }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-rules2\n");
    printf("Which words DMA1 gets after a CPU read and past the end; mono blocks under a zero table entry. No assertions.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    begin(); const int rn = drain(ref, 128); int twin = 0;
    for (int i = 0; i < 128; i++) for (int j = 0; j < i; j++) if (ref[i] == ref[j]) { twin++; break; }
    printf("REF words %d, %d of them like an earlier one\n", rn, twin);
    rowP(0, 3); rowP(1, 3); rowP(4, 3); rowP(31, 3); rowP(32, 3); rowP(40, 3); rowP(4, 4); rowP(40, 4); rowP(0, 5);
    rowZ(0, 0, 21); rowZ(0, 0, 21); rowZ(100, 0, 21); rowZ(100, 0, 21); rowZ(-100, 0, 21); rowZ(1, 0, 21); rowZ(100, 0, 20); rowZ(100, 0, 4); rowZ(100, 1, 21); rowZ(100, -1, 21); rowZ(0, -1, 21);
    resetMdec(); mdec_ctrl(0);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-rules2: Done.\n");
    for (;;) VSync(0);
}
