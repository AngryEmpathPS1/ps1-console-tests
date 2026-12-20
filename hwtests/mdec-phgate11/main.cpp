/*
 * mdec/mdec-phgate11 - DO TABLE LOADS PASS THROUGH THE INPUT RAM? (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate6 .. phgate10 (7001 = 7501-u2 = 7502): a raw 1-word command decodes the input RAM's stale words, every row as
 * land_mdecphdata has it. Fuzz batch 21602 case 10 (nine consoles) loaded the scale table, then sent a 1-word 15 bpp command, and timed
 * as if no phantoms decoded; this core keeps tables out of the input RAM, so its phantoms there are an older stream's words.
 *
 * WHAT IT DOES. A 32-block FILL, then a table load - Q: the quant tables (command 2, bit 0: 32 words), S: the scale table (command 3,
 * 32 words), N: none - its words all FE00FE00h (no block), then a raw CPU-fed 1-word command (DC 200, closed) at 8 bpp and 15 bpp, the
 * data port drained: "<m8|c15> <Q|S|N>: n <words> w0 w<n-1>". If a table's words land in the RAM, no phantoms (8 bpp 16 words,
 * 15 bpp none); if not, the FILL's (512 / 640). The real tables are put back after. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate11 --raw`.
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
    printf("\nmdec/mdec-phgate11\n");
    printf("Table loads and the input RAM. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    static const char *T = "QSN";
    for (int d = 0; d < 2; d++) for (int i = 0; i < 3; i++) {
        fill(32);
        mdec_ctrl(0);
        if (i == 0) { feed((2u << 29) | 1u); for (int j = 0; j < 32; j++) feed(0xFE00FE00u); }
        if (i == 1) { feed(3u << 29); for (int j = 0; j < 32; j++) feed(0xFE00FE00u); }
        { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 29)) && ++g < 20000) { } }
        write32(MDEC_DATA, (1u << 29) | ((uint32_t)(d ? 3 : 1) << 27) | 1u);
        write32(MDEC_DATA, blk(200));
        const uint32_t n = drain(1000);
        printf("%s %c: n %u %08x %08x\n", d ? "c15" : "m8", T[i], (unsigned)n, (unsigned)out[0], (unsigned)(n ? out[(n > 1000 ? 1000 : n) - 1] : 0));
        resetMdec();
        mdec_quantTable(quant, true);
        mdec_idctTable(idct);
    }
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate11: Done.\n");
    for (;;) VSync(0);
}
