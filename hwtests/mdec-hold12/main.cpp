/*
 * mdec/mdec-hold12 - THE REST OF A RELEASED 8 BPP BLOCK: ALL AT ONCE, AND WHEN (2026-12-20, the zero-reach session; the owner is
 * AngryEmpath; KNOWN-OPEN 38254bd9).
 *
 * WHY. hwtests/mdec-hold11 (7001 = 7501-u2 = 7502): from the read that leaves 32 out (the release), status bit 27 comes at 53 / 61
 * for k = 21 / 22 (6 words of the held block at once) and at a flat ~170-183 for k = 23 .. 26 (7 to 10 words wanted).
 *
 * WHAT IT DOES. hold11's trial (8 bpp n4, 48 out, rel from the 16th read) for k = 22 .. 32 (6 .. 16 words wanted; k 32 leaves 16:
 * bit 27 then needs the whole block), and 4 bpp n8 (40 out, the 8th read the release) for k = 9 .. 16 as a control. Four trials.
 * No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold12 --raw`.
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
        if (i == (depth ? 15 : 7)) tk = T2;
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
    printf("\nmdec/mdec-hold12\n");
    printf("A released 8 bpp block: words at once, and the rest when? bit 27 after k reads, from the 16th. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int k = 22; k <= 32; k++) row(1, 4, 0, 0, k);
    for (int k = 9; k <= 16; k++) row(0, 8, 0, 0, k);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold12: Done.\n");
    for (;;) VSync(0);
}
