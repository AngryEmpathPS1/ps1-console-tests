/*
 * mdec/mdec-phgate16 - A DMA0 LEFT STALLED BEHIND PHANTOMS, THEN AN MDEC RESET AND A NEW COMMAND (2026-12-20, the zero-reach session;
 * the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate9 / 13 (7001 = 7501-u2 = 7502): DMA0 armed while a 1-word 15 bpp command's phantoms decode waits 200,000+
 * cycles. Fuzz batch 21602 case 10 runs cold, then warm: what the stalled DMA0 does across the host's MDEC reset decides the warm run
 * (tWarm 415 on nine consoles; land_mdecphdata 406).
 *
 * WHAT IT DOES. A 32-block FILL, control 60000000h, the 1-word 15 bpp command, DMA0 armed for 12 words (FE00FE00h) and left; 4,000
 * cycles; then R: an MDEC reset (control 80000000h, then 60000000h) / N: no reset; then a CPU-written 8 bpp command of 4 blocks (DC
 * 240), its 4 words by the CPU only where DMA0 has not sent them: "<R|N>: chcr <DMA0 CHCR after the reset> t <cycles until CHCR
 * clear, 200000 = never> st <status then> n <words drained> w0". Two trials. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate16 --raw`.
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
static uint32_t pad[16];
#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DPCR      0x1F8010F0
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
static void __attribute__((noinline)) row(int rst, char tag) {
    for (int r = 0; r < 2; r++) {
        fill();
        for (int i = 0; i < 16; i++) pad[i] = 0xFE00FE00u;
        write32(DPCR, read32(DPCR) | 0x8u);
        mdec_ctrl(0x60000000u);
        write32(MDEC_DATA, (1u << 29) | (3u << 27) | 1u); write32(MDEC_DATA, blk(200));
        write32(DMA0_MADR, (uint32_t)pad & 0xFFFFFF);
        write32(DMA0_BCR, (1u << 16) | 12u);
        write32(DMA0_CHCR, 0x01000201);
        waitc(4000);
        if (rst) { mdec_ctrl(0x80000000u); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); mdec_ctrl(0x60000000u); }
        const uint32_t ch = VR32(DMA0_CHCR);
        write32(MDEC_DATA, (1u << 29) | (1u << 27) | 4u);
        uint32_t c = 0; uint16_t lt = T2;
        while ((VR32(DMA0_CHCR) & 0x01000000u) && c < 200000) { const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t; }
        const uint32_t st = VR32(MDEC_STAT);
        write32(DMA0_CHCR, 0);
        const uint32_t n = drain(1300);
        printf("%c: chcr %08x t %u st %08x n %u %08x\n", tag, (unsigned)ch, (unsigned)(c >= 200000 ? 200000 : c), (unsigned)st, (unsigned)n, (unsigned)out[0]);
        resetMdec();
    }
}

int main() {
    printf("\nmdec/mdec-phgate16\n");
    printf("A stalled DMA0, an MDEC reset, a new command. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    row(1, 'R');
    row(0, 'N');
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate16: Done.\n");
    for (;;) VSync(0);
}
