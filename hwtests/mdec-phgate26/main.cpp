/*
 * mdec/mdec-phgate26 - FUZZ BATCH 21602 CASE 10'S INPUT RAM, REPLAYED (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. Fuzz batch 21602 case 10 cut out alone (experiments/zr/fz/fz21602-c10.exe): 889 / 415 on the 7001, 7501-u2 and 7502, and on
 * the core without land_mdecphdata; with it 889 / 406 - its warm run's 1-word command decodes phantoms, fills the output FIFO and holds
 * DMA0 off. hwtests/mdec-phgate14 / 19 / 20 (the same command over case 10's RAM image put in by a FILL) side with land_mdecphdata on
 * the consoles. This replays the case itself.
 *
 * WHAT IT DOES. Case 10's 1-word 15 bpp command (3E000001h / EDE7FE00h) after control 60000000h, in two states - A: the RAM case 10's
 * cold run leaves (the core's dump: 18 words, then FE00FE00h) put in by a 32-word FILL that finishes; B: case 10's cold run and the fuzz host's between-runs code
 * (hwtests/mdec-phgate22: DMA0 goes in) - then the status polled for 3,000 cycles with nothing read: "<tag>: <cycles>=<status> ..." at
 * each change (the first read, then every change), then drained: "| n <words> sum <a rotate-xor of them>". Two trials. No assertions.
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
static const uint32_t img10[16] = { 0x8022fe00u, 0xa7499138u, 0xd1b35803u, 0x85ee33d0u, 0x15f956a1u, 0xfe00cc3au, 0xa425d943u, 0x00302c0du,
    0xfe001420u, 0x97a0df05u, 0xb43ac80cu, 0x0c012c8fu, 0x4400b5f2u, 0xfe002c3fu, 0x583d3018u, 0x6efe1029u };
static void loadimg() {
    mdec_ctrl(0);
    feed((1u << 29) | (1u << 27) | 32u);
    for (int i = 0; i < 32; i++) feed(i < 16 ? img10[i] : 0xFE00FE00u);
    drain(0);
    resetMdec();
}
static const uint32_t scl[32] = { 0x1c131f77u, 0xdc715fdu, 0xe428e1a9u, 0xe7450de9u, 0xb9c1ef2u, 0xf7011329u, 0xf269e722u, 0x8b6f32bu, 0xe90d0d0eu, 0x14150023u, 0x473ea08u, 0x12750cedu, 0x1c7d10f4u, 0x28ae147u, 0x9870acau, 0x13b9ffd6u, 0xfb6711dfu, 0x8401cfbu, 0xd49e2bdu, 0x15321137u, 0xfede06b1u, 0x17c30b13u, 0x18fdefefu, 0x16de05a1u, 0x122111d9u, 0xe87efb54u, 0x4ab0750u, 0xfd03ebe7u, 0xedfe55cu, 0xfb291319u, 0xe30fefd2u, 0xf29f1947u };
#define W(off, v) (*(volatile uint32_t *)(0x1F801000u + (off)) = (v))
#define R(off) ((void)*(volatile uint32_t *)(0x1F801000u + (off)))
#include "case10.inc"
static void fe00fill() { mdec_ctrl(0); feed((1u << 29) | (1u << 27) | 32u); for (int i = 0; i < 32; i++) feed(0xFE00FE00u); drain(0); resetMdec(); }
static const uint32_t ram10[18] = { 0xede7fe00u, 0x3a00000bu, 0x68097421u, 0x0801a03cu, 0x4424b032u, 0x6020a825u, 0x2261fe00u, 0x1932ec0eu, 0x273d73eeu,
    0x2c27e3c9u, 0x3a75438bu, 0xa00ce3e7u, 0x200eb43bu, 0xbc253016u, 0x181d869cu, 0xfe0011d2u, 0xfe008c26u, 0xfe00f03du };
static uint32_t ts[64], sv[64];
static void __attribute__((noinline)) row(char tag) {
    for (int r = 0; r < 2; r++) {
        if (tag == 'A') {
            mdec_ctrl(0); feed((1u << 29) | (1u << 27) | 32u);
            for (int i = 0; i < 32; i++) feed(i < 18 ? ram10[i] : 0xFE00FE00u);
            drain(0); resetMdec();
        } else {
            fe00fill();
            write32(DPCR, read32(DPCR) | 0x8u);
            D_reset(); case10(); D_reset();
            { const uint32_t dp = read32(DPCR), di = read32(0x1F8010F4u); write32(0x1F801824u, 0x80000000u); write32(DPCR, dp); write32(0x1F8010F4u, di); }
            { const uint16_t b0 = T2; while ((uint16_t)(T2 - b0) < 1000) {} }
            write32(DMA0_CHCR, 0);
        }
        mdec_ctrl(0x60000000u);
        const uint16_t t0 = T2;
        write32(MDEC_DATA, 0x3E000001u); write32(MDEC_DATA, 0xEDE7FE00u);
        int k = 0; uint32_t last = 0xFFFFFFFFu, el = 0; uint16_t lt = t0;
        while (el < 3000 && k < 64) { const uint32_t v = VR32(MDEC_STAT); const uint16_t t = T2; el += (uint16_t)(t - lt); lt = t; if (v != last) { ts[k] = el; sv[k] = v; k++; last = v; } }
        printf("%c:", tag); for (int i = 0; i < k; i++) printf(" %u=%08x", (unsigned)ts[i], (unsigned)sv[i]);
        const uint32_t n = drain(1300); uint32_t x = 0; for (uint32_t i = 0; i < n && i < 1300; i++) x = (x << 1 | x >> 31) ^ out[i];
        printf(" | n %u sum %08x\n", (unsigned)n, (unsigned)x); resetMdec();
    }
}

int main() {
    printf("\nmdec/mdec-phgate26\n");
    printf("The status after case 10's command, two states. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    row('A');
    row('B');
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate26: Done.\n");
    for (;;) VSync(0);
}
