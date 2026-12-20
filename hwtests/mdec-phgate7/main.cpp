/*
 * mdec/mdec-phgate7 - IS A NEW COMMAND TAKEN WHILE A COLOUR COMMAND'S PHANTOMS DECODE? (2026-12-20, the zero-reach session; the owner is
 * AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate6 (7001 = 7502): a 1-word 15 bpp command after a 32-block FILL puts out 5 macroblocks of the stale words.
 * Fuzz batch 21602 case 10 (9 consoles, tWarm 415): a 1-word 15 bpp command followed at once by a new decode command times as if the
 * new command were taken - while this core (phantoms decoding, the command still busy) loses it (land_mdectaillost's rule).
 *
 * WHAT IT DOES. A 32-block FILL, then a CPU-fed 1-word 15 bpp command, then K cycles, then a new 8 bpp command of 32 blocks (DC 240,
 * no phantoms of its own), then the data port drained. "K<k>: st <status before the new command> n <words out> w0 w127 w639 w640
 * w<n-1>": 640 words of phantoms + 512 = 1,152 if both, 640 if the new command is lost, 512 + a part if it cuts the phantoms. Two
 * trials. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate7 --raw`.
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

static uint32_t out[1300];
#define T2 (*(volatile uint16_t *)0xBF801120)
static void waitc(uint32_t c) { uint32_t acc = 0; uint16_t lt = T2; while (acc < c) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }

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
static void __attribute__((noinline)) row(uint32_t k) {
    for (int r = 0; r < 2; r++) {
        fill();
        mdec_ctrl(0);
        write32(MDEC_DATA, (1u << 29) | (3u << 27) | 1u);
        feed(blk(200));
        waitc(k);
        const uint32_t st = VR32(MDEC_STAT);
        write32(MDEC_DATA, (1u << 29) | (1u << 27) | 32u);
        for (int i = 0; i < 32; i++) feed(blk(240));
        const uint32_t n = drain(1300);
        const uint32_t m = n > 1300 ? 1300 : n;
        printf("K%u: st %08x n %u %08x %08x %08x %08x %08x\n", (unsigned)k, (unsigned)st, (unsigned)n, (unsigned)out[0], (unsigned)out[127],
            (unsigned)out[639], (unsigned)out[640], (unsigned)(m ? out[m - 1] : 0));
        resetMdec();
    }
}

int main() {
    printf("\nmdec/mdec-phgate7\n");
    printf("A new command while a colour command's phantoms decode. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    static const uint32_t ks[] = { 0, 300, 1500, 4000, 8000, 20000 };
    for (int i = 0; i < 6; i++) row(ks[i]);
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate7: Done.\n");
    for (;;) VSync(0);
}
