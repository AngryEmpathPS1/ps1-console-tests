/*
 * mdec/mdec-phgate8 - THE PHANTOM WALK IN A PART-FILLED INPUT RAM (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate6 (7001 = 7502): after a 32-block FILL a raw 1-word command decodes the stale words (8 bpp 512 words, 15 bpp
 * 640). Fuzz batch 21602 case 10 (nine consoles) had only 16 words of blocks with FE00 behind them, and there this core's phantoms read
 * 9 cycles off; hwtests/mdec-phgate7 drained 36 words where it gives 40. How far does the walk go when the RAM is part blocks, part
 * FE00?
 *
 * WHAT IT DOES. A FILL of F whole DC-only blocks (DC 4 + 8 i) then 32 - F words of FE00FE00 (one 32-word command), a reset, then a raw
 * CPU-fed 1-word command (DC 200) at 8 bpp and at 15 bpp, the data port drained. "<m8|c15> F<f>: n <words> w0 w<n-1>", F = 4, 6, 8,
 * 12, 16, 24, 32. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate8 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define MDEC_STAT 0x1F801824
#define MDEC_DATA 0x1F801820
#define DPCR      0x1F8010F0
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))

static uint32_t out[1024];

static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void feed(uint32_t v) { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 30)) && ++g < 20000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) VR32(MDEC_DATA); } write32(MDEC_DATA, v); }
static uint32_t blk(uint32_t dc) { return (0xFE00u << 16) | (1u << 10) | (dc & 0x3FF); }

/* read the data port until ~25,000 cycles pass with nothing to read */
static uint32_t drain(uint32_t max) {
    uint32_t n = 0, idle = 0; uint16_t lt = *(volatile uint16_t *)0xBF801120;
    while (idle < 25000) {
        const uint16_t t = *(volatile uint16_t *)0xBF801120; const uint16_t dt = (uint16_t)(t - lt); lt = t;
        if (!(VR32(MDEC_STAT) & 0x80000000u)) { const uint32_t v = VR32(MDEC_DATA); if (n < max) out[n] = v; n++; idle = 0; } else idle += dt;
        if (n >= 4000) break;
    }
    return n;
}
static void fill(int F) {
    mdec_ctrl(0);
    feed((1u << 29) | (1u << 27) | 32u);
    for (int i = 0; i < 32; i++) feed(i < F ? blk(4 + 8 * i) : 0xFE00FE00u);
    drain(0);
    resetMdec();
}
/* a CPU-fed command of n words (DCs dc[]) at depth d (0 4 bpp, 1 8 bpp, 2 24 bpp, 3 15 bpp) */
static uint32_t cmd(int d, int n, const uint32_t *dc) {
    mdec_ctrl(0);
    write32(MDEC_DATA, (1u << 29) | ((uint32_t)d << 27) | (uint32_t)n);
    for (int i = 0; i < n; i++) feed(blk(dc[i]));
    return drain(1000);
}
int main() {
    printf("\nmdec/mdec-phgate8\n");
    printf("The phantom walk in a part-filled input RAM. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    static const int Fs[] = { 4, 6, 8, 12, 16, 24, 32 };
    const uint32_t d200[] = { 200 };
    for (int i = 0; i < 7; i++) {
        uint32_t n;
        fill(Fs[i]); n = cmd(1, 1, d200); resetMdec(); printf("m8 F%d: n %u %08x %08x\n", Fs[i], (unsigned)n, (unsigned)out[0], (unsigned)(n ? out[(n > 1000 ? 1000 : n) - 1] : 0));
        fill(Fs[i]); n = cmd(3, 1, d200); resetMdec(); printf("c15 F%d: n %u %08x %08x\n", Fs[i], (unsigned)n, (unsigned)out[0], (unsigned)(n ? out[(n > 1000 ? 1000 : n) - 1] : 0));
    }
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate8: Done.\n");
    for (;;) VSync(0);
}
