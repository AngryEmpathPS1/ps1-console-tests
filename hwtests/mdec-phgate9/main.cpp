/*
 * mdec/mdec-phgate9 - DOES DMA0 MOVE WHILE A COLOUR COMMAND'S PHANTOMS DECODE? (2026-12-20, the zero-reach session; the owner is
 * AngryEmpath).
 *
 * WHY. Fuzz batch 21602 case 10 (nine consoles): DMA0 armed for 12 words behind a 1-word 15 bpp command runs at once on the consoles
 * (tWarm 415); this core with the phantoms decoding (land_mdecphdata) holds DMA0's request off and the transfer waits ~1 M cycles
 * (discriminate --inside, experiments/zr/k/phd-fz21602-inside.txt). hwtests/mdec-phgate7: a new command written then is lost.
 *
 * WHAT IT DOES. A 32-block FILL, control bits 29 + 30, a CPU-fed 1-word 15 bpp command, K cycles, then: the status (bit 28 = DMA0's
 * request), DMA0 started for 12 words of FE00FE00 (sync mode 1, BCR 1000Ch), its CHCR polled: "K<k>: st <status> dma <cycles until
 * CHCR clear, 200000 = never> st2 <status after> n <words drained>". Rows Z: the same with no 1-word command (the MDEC idle). Two
 * trials. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate9 --raw`.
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
static void __attribute__((noinline)) row(uint32_t k, int idle) {
    for (int r = 0; r < 2; r++) {
        fill();
        for (int i = 0; i < 16; i++) pad[i] = 0xFE00FE00u;
        write32(DPCR, read32(DPCR) | 0x8u);
        mdec_ctrl((1u << 29) | (1u << 30));
        if (!idle) { write32(MDEC_DATA, (1u << 29) | (3u << 27) | 1u); write32(MDEC_DATA, blk(200)); }
        waitc(k);
        const uint32_t st = VR32(MDEC_STAT);
        write32(DMA0_MADR, (uint32_t)pad & 0xFFFFFF);
        write32(DMA0_BCR, (1u << 16) | 12u);
        write32(DMA0_CHCR, 0x01000201);
        uint32_t c = 0; uint16_t lt = T2;
        while ((VR32(DMA0_CHCR) & 0x01000000u) && c < 200000) { const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t; }
        const uint32_t st2 = VR32(MDEC_STAT);
        write32(DMA0_CHCR, 0);
        const uint32_t n = drain(1300);
        printf("%s%u: st %08x dma %u st2 %08x n %u\n", idle ? "Z" : "K", (unsigned)k, (unsigned)st, (unsigned)(c >= 200000 ? 200000 : c), (unsigned)st2, (unsigned)n);
        resetMdec();
    }
}

int main() {
    printf("\nmdec/mdec-phgate9\n");
    printf("DMA0 while a colour command's phantoms decode. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    static const uint32_t ks[] = { 0, 300, 1500, 4000, 20000 };
    for (int i = 0; i < 5; i++) row(ks[i], 0);
    row(0, 1);
    row(1500, 1);
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate9: Done.\n");
    for (;;) VSync(0);
}
