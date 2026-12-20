/*
 * mdec/mdec-hold11 - HOW MANY WORDS OF A RELEASED 8 BPP BLOCK COME AT ONCE, AND WHEN THE REST COMES (2026-12-20, the zero-reach session;
 * the owner is AngryEmpath; KNOWN-OPEN 38254bd9).
 *
 * WHY. hwtests/mdec-hold10 (7001 = 7501-u2 = 7502): an 8 bpp n4 decode held at 48 words out; the CPU reads k words and polls status
 * bit 27 (32 out): k = 17, 18, 20 see it 23 cycles after the k-1'th read, k = 24 137 - so 4 to 7 words of the released block come at
 * once and the rest some time later (4 bpp: every k at once).
 *
 * WHAT IT DOES. hold10's trial, rel now timed from the 16th read (the one that leaves 32 out: the release): 8 bpp n4, k = 21, 22, 23,
 * 24, 25, 26 (28 .. 23 left: 4 .. 9 words wanted), four trials each. "H 8bpp k: rel". No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold11 --raw`.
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
    printf("H %dbpp k%d:", depth ? 8 : 4, k);
    for (int r = 0; r < 4; r++) printf(" %u", (unsigned)trial(depth, n, q, p, k));
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold11\n");
    printf("A released 8 bpp block: words at once, and the rest when? bit 27 after k reads, from the 16th. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int k = 21; k <= 26; k++) row(1, 4, 0, 0, k);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold11: Done.\n");
    for (;;) VSync(0);
}
