/*
 * mdec/mdec-phgate12 - DOES A RUN PAST COEFFICIENT 63 END A BLOCK? (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. This core ends a block when an AC's run carries the index to 63 or past it (rleStep, and land_mdecphdata's phantom walk). No test
 * has measured a run PAST 63. Fuzz batch 21602 case 10 (nine consoles) walks stale blocks five of eight of which end that way, and times
 * as if no phantoms decoded; hwtests/mdec-phgate6 .. phgate11 (blocks ending on FE00 or at 63 exactly) match the phantom walk row for row.
 *
 * WHAT IT DOES. R: a CPU-fed 8 bpp command of 4 words, halfwords DC 200, AC run 40, AC run 40 (index 82), DC 300, FE00, DC 400, FE00,
 * FE00 - this core 3 blocks (48 words), a decoder that ends only on FE00 2 (32 words). E: the same with the second AC run 21 (index 63
 * exactly: closed). P8 / P15: the RAM filled with DC, AC run 40, AC run 40 repeated (no FE00 anywhere), then a raw 1-word command (DC
 * 200, closed) at 8 / 15 bpp - this core 21 phantom blocks. "<tag>: st <status after> n <words> w0 w<n-1>". No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate12 --raw`.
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
    printf("\nmdec/mdec-phgate12\n");
    printf("A run past coefficient 63. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    const uint16_t DC2 = (1u << 10) | 200u, A40 = (40u << 10) | 5u, A21 = (21u << 10) | 5u;
    for (int e = 0; e < 2; e++) {
        const uint16_t h[8] = { DC2, A40, e ? A21 : A40, (uint16_t)((1u << 10) | 300u), 0xFE00u, (uint16_t)((1u << 10) | 400u), 0xFE00u, 0xFE00u };
        fill(32);
        mdec_ctrl(0);
        write32(MDEC_DATA, (1u << 29) | (1u << 27) | 4u);
        for (int i = 0; i < 4; i++) write32(MDEC_DATA, (uint32_t)h[2 * i] | ((uint32_t)h[2 * i + 1] << 16));
        const uint32_t st = VR32(MDEC_STAT);
        const uint32_t n = drain(1000);
        printf("%s: st %08x n %u %08x %08x\n", e ? "E" : "R", (unsigned)st, (unsigned)n, (unsigned)out[0], (unsigned)(n ? out[(n > 1000 ? 1000 : n) - 1] : 0));
        resetMdec();
    }
    for (int d = 0; d < 2; d++) {
        mdec_ctrl(0);
        feed((1u << 29) | (1u << 27) | 32u);
        for (int i = 0; i < 32; i++) {
            const uint16_t seq[3] = { DC2, A40, A40 };
            feed((uint32_t)seq[(2 * i) % 3] | ((uint32_t)seq[(2 * i + 1) % 3] << 16));
        }
        drain(0);
        resetMdec();
        mdec_ctrl(0);
        write32(MDEC_DATA, (1u << 29) | ((uint32_t)(d ? 3 : 1) << 27) | 1u);
        write32(MDEC_DATA, blk(200));
        const uint32_t st = VR32(MDEC_STAT);
        const uint32_t n = drain(1000);
        printf("%s: st %08x n %u %08x %08x\n", d ? "P15" : "P8", (unsigned)st, (unsigned)n, (unsigned)out[0], (unsigned)(n ? out[(n > 1000 ? 1000 : n) - 1] : 0));
        resetMdec();
    }
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate12: Done.\n");
    for (;;) VSync(0);
}
