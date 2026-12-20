/*
 * mdec/mdec-phgate14 - FUZZ BATCH 21602 CASE 10'S INPUT RAM, REPLAYED (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. Case 10 (nine consoles, tWarm 415) arms DMA0 behind a 1-word 15 bpp command, and the consoles time it as if DMA0 ran at once;
 * this core with land_mdecphdata decodes phantoms there and holds DMA0 off (discriminate --inside). hwtests/mdec-phgate7 .. phgate13
 * (7001 = 7501-u2 = 7502) match the phantom core in every feature taken apart. Either the core's RAM at case 10 is not the consoles'
 * (an earlier case left other words) or the walk over these exact words differs.
 *
 * WHAT IT DOES. The input RAM loaded with the core's image at case 10 (words 0 .. 15 as traced, FE00FE00h after: a 32-word 8 bpp
 * command, drained, reset), then case 10's sequence: command 3E000001h, data EDE7FE00h, control 60000000h, DMA0 for 12 words (FE00FE00h):
 * "<tag>: st <status before DMA0> dma <cycles until CHCR clear, 200000 = never> st2 <status after> n <words drained>". X: as above;
 * F: the RAM a 32-block FILL instead (phgate13's A). Two trials. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate14 --raw`.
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
static const uint32_t img[16] = { 0x8022fe00u, 0xa7499138u, 0xd1b35803u, 0x85ee33d0u, 0x15f956a1u, 0xfe00cc3au, 0xa425d943u, 0x00302c0du,
    0xfe001420u, 0x97a0df05u, 0xb43ac80cu, 0x0c012c8fu, 0x4400b5f2u, 0xfe002c3fu, 0x583d3018u, 0x6efe1029u };
static void loadimg() {
    mdec_ctrl(0);
    feed((1u << 29) | (1u << 27) | 32u);
    for (int i = 0; i < 32; i++) feed(i < 16 ? img[i] : 0xFE00FE00u);
    drain(0);
    resetMdec();
}
static void __attribute__((noinline)) row(uint32_t before, uint32_t after, char tag) {
    for (int r = 0; r < 2; r++) {
        if (tag == 'X') loadimg(); else fill();
        for (int i = 0; i < 16; i++) pad[i] = 0xFE00FE00u;
        write32(DPCR, read32(DPCR) | 0x8u);
        mdec_ctrl(before);
        write32(MDEC_DATA, 0x3E000001u); write32(MDEC_DATA, 0xEDE7FE00u);
        if (after) mdec_ctrl(after);
        const uint32_t st = VR32(MDEC_STAT);
        write32(DMA0_MADR, (uint32_t)pad & 0xFFFFFF);
        write32(DMA0_BCR, (1u << 16) | 12u);
        write32(DMA0_CHCR, 0x01000201);
        uint32_t c = 0; uint16_t lt = T2;
        while ((VR32(DMA0_CHCR) & 0x01000000u) && c < 200000) { const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t; }
        const uint32_t st2 = VR32(MDEC_STAT);
        write32(DMA0_CHCR, 0);
        const uint32_t n = drain(1300);
        printf("%c: st %08x dma %u st2 %08x n %u\n", tag, (unsigned)st, (unsigned)(c >= 200000 ? 200000 : c), (unsigned)st2, (unsigned)n);
        resetMdec();
    }
}

int main() {
    printf("\nmdec/mdec-phgate14\n");
    printf("Fuzz 21602 case 10's RAM replayed. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    row(0, 0x60000000u, 'X');
    row(0, 0x60000000u, 'F');
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate14: Done.\n");
    for (;;) VSync(0);
}
