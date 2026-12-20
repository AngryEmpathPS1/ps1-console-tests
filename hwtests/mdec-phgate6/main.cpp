/*
 * mdec/mdec-phgate6 - THE MDEC INPUT RAM'S PHANTOMS: WHERE A COMMAND WITH NO RESET BEFORE IT STARTS, AND WHETHER COLOUR AND 4 BPP
 * READ THEM (2026-12-20, the zero-reach session; the owner is AngryEmpath; KNOWN-OPEN 2fe4374f's untested cases).
 *
 * WHY. hwtests/mdec-phgate3 .. phgate5 and mdec-powerup (the 7001 / 7502): behind a raw 8 bpp mono command the decoder reads the
 * input RAM's stale words on to word 31, and every whole block there comes out (mdec-powerup's D rows: 31 flat blocks, each word
 * the one an ordinary decode of that stale word gives). An MDEC reset sends the RAM's pointer to word 0 and keeps the words. Not
 * measured: a command that follows another WITHOUT a reset (does it start at word 0, or where the last one's words stopped?), and
 * colour (15 / 24 bpp) and 4 bpp commands.
 *
 * WHAT IT DOES. Tables loaded once. FILL: a CPU-fed raw 8 bpp command of 32 words, word i one DC-only block of DC 4 + 8i at q 1
 * (a flat block of about 129 + 2i), its output read away, then a reset. Every case below starts with FILL and a reset, then sends
 * CPU-fed 1-word commands (DMA1 off) and reads the data port while status bit 31 is clear, until ~25,000 cycles pass with nothing
 * (at most 1000 words). Each dump prints "<case> words N" and then the words that tell the blocks apart:
 *   m8   an 8 bpp 1-word command (DC 200): the control - expect 32 blocks (word 0 the one sent, 1 .. 31 the FILL's), one word each.
 *   m4   the same at 4 bpp: a block is 8 words; one word each.
 *   c15  a 15 bpp 1-word command (DC 200, the Cr block): a macroblock (Cr Cb Y1 .. Y4) is 128 words; per macroblock the words at
 *        its four 8 x 8 quadrants (0, 4, 64, 68).
 *   c24  the same at 24 bpp: a macroblock 192 words; quadrants at 0, 6, 96, 102.
 *   nr   NO RESET BETWEEN: a 3-word 8 bpp command (DC 200, 210, 220), dumped to idle, then WITHOUT a reset a 1-word one (DC 240),
 *        dumped. Word 3 holds the FILL's block 3 (DC 28): if the second command starts where the first one's words stopped, its
 *        dump is 240 then the FILL's 4 .. 31 (29 blocks); if it starts at word 0, it is 240, 210, 220, then the FILL's 3 .. 31 (32).
 *
 * READ IT LIKE THIS. One word per block (8 bpp: a flat block's four pixels in one word, 0x83838383 ~ DC 11). Raw words by design.
 * No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate6 --raw`.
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
static void fill() {
    mdec_ctrl(0);
    feed((1u << 29) | (1u << 27) | 32u);
    for (int i = 0; i < 32; i++) feed(blk(4 + 8 * i));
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
static void show(const char *tag, uint32_t n, uint32_t stride, const uint32_t *offs, int no) {
    printf("%s words %u\n", tag, (unsigned)n);
    if (n > 1000) n = 1000;
    for (uint32_t b = 0; b * stride < n; b++) {
        printf("%s b%u", tag, (unsigned)b);
        for (int k = 0; k < no; k++) { const uint32_t i = b * stride + offs[k]; if (i < n) printf(" %08x", (unsigned)out[i]); }
        printf("\n");
    }
}

int main() {
    printf("\nmdec/mdec-phgate6\n");
    printf("Input RAM phantoms: no reset between commands, colour, 4 bpp. CPU-fed 1-word commands after a 32-block FILL. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    static const uint32_t o1[] = { 0 }, oc15[] = { 0, 4, 64, 68 }, oc24[] = { 0, 6, 96, 102 };
    const uint32_t d200[] = { 200 }, d3[] = { 200, 210, 220 }, d240[] = { 240 };
    uint32_t n;
    fill(); n = cmd(1, 1, d200); resetMdec(); show("m8", n, 16, o1, 1);
    fill(); n = cmd(0, 1, d200); resetMdec(); show("m4", n, 8, o1, 1);
    fill(); n = cmd(3, 1, d200); resetMdec(); show("c15", n, 128, oc15, 4);
    fill(); n = cmd(2, 1, d200); resetMdec(); show("c24", n, 192, oc24, 4);
    fill(); n = cmd(1, 3, d3); show("nr1", n, 16, o1, 1); n = cmd(1, 1, d240); resetMdec(); show("nr2", n, 16, o1, 1);
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate6: Done.\n");
    for (;;) VSync(0);
}
