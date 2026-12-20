/*
 * mdec/mdec-hold13 - DO THE LATER WORDS OF A RELEASED 8 BPP BLOCK FOLLOW A FREE-RUNNING CLOCK? (2026-12-20, the zero-reach session;
 * the owner is AngryEmpath; KNOWN-OPEN 38254bd9).
 *
 * WHY. hwtests/mdec-hold11 / hold12 (7001 = 7501-u2 = 7502): after an ~8,000-cycle hold, 6 words of the released block come at once,
 * 14 by ~170, 16 by ~425 - yet in a streaming decode (mdec-dma1x B, DMA1 reading as it decodes) the words come at the plain pace, 8
 * then 8 a half-block later. If the later steps sit on a 256-cycle clock that runs on through the hold, the release meets it at any
 * phase: the k = 24 wait then swings with the pre-delay q, a sawtooth of period 256; a fixed restart cost leaves it flat.
 *
 * WHAT IT DOES. hold11's trial (8 bpp n4, 48 out, ~8,000 cycles + q, the CPU reads k words, bit 27 polled; rel from the 16th read):
 * k = 24 (8 words wanted) for q = 0, 16 .. 240, and k = 31 (15 wanted) for q = 0, 32 .. 224. Four trials. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold13 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define MDEC_STAT 0x1F801824
#define MDEC_DATA 0x1F801820
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)

static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void feed(uint32_t v) { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 30)) && ++g < 20000) { } write32(MDEC_DATA, v); }
static void waitc(uint32_t c) { uint32_t acc = 0; uint16_t lt = T2; while (acc < c) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }

static uint32_t __attribute__((noinline)) trial(int depth, int n, uint32_t q, uint32_t p, int k) {
    resetMdec();
    mdec_ctrl(1u << 29);
    write32(MDEC_DATA, (1u << 29) | ((uint32_t)depth << 27) | 32u);
    for (int i = 0; i < 32; i++) feed(i < n ? ((0xFE00u << 16) | (1u << 10) | ((uint32_t)(i * 37 + 11) & 0xFF)) : 0xFE00FE00u);
    waitc(8000 + q);
    uint16_t tk = 0;
    for (int i = 0; i < k; i++) {
        if (p) waitc(p);
        if (i == 15) tk = T2;
        VR32(MDEC_DATA);
    }
    uint32_t rel = 0; uint16_t lt = tk;
    for (;;) {
        const uint16_t t = T2; rel += (uint16_t)(t - lt); lt = t;
        if (VR32(MDEC_STAT) & (1u << 27)) break;
        if (rel > 60000) { rel = 60000; break; }
    }
    { uint32_t g = 0; while (++g < 4000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) VR32(MDEC_DATA); } }
    resetMdec();
    return rel;
}
static void row(int depth, int n, uint32_t q, uint32_t p, int k) {
    printf("H k%d q%u:", k, (unsigned)q);
    for (int r = 0; r < 4; r++) printf(" %u", (unsigned)trial(depth, n, q, p, k));
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold13\n");
    printf("A released 8 bpp block: words at once, and the rest when? bit 27 after k reads, from the 16th. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (uint32_t q = 0; q < 256; q += 16) row(1, 4, q, 0, 24);
    for (uint32_t q = 0; q < 256; q += 32) row(1, 4, q, 0, 31);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold13: Done.\n");
    for (;;) VSync(0);
}
