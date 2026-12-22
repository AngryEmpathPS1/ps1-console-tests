/*
 * mdec/mdec-phgate47 - FUZZ BATCH 21602 CASE 10'S INPUT RAM, REPLAYED (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate46 (7001 = 7501-u2 = 7502): lost to d 128, the first lost / the second taken at 256, both taken from 512. Before it, phgate45 W: behind a decode command with no block (28000002h + two FE00FE00h, back to
 * back) both 3E000001h and EDE7FE00h are lost at every K 0 .. 16 nops - a window longer than a table's (K 0 .. 6). How long?
 *
 * WHAT IT DOES. A FE00h FILL and a reset; 28000000h | n and n FE00FE00h words stored back to back (n 1, 2, 4), a delay loop of d
 * cycles (d 128, 144 ... 512; a cached 2-cycle loop), then 3E000001h, EDE7FE00h; 2,000 cycles; the status: "N <n> d <d>:
 * <status>". 8204FFFFh = both lost, 8304FE00h = 3E000001h lost (EDE7FE00h taken), A785FFFFh = taken. One trial (a cache-warm pass
 * first). No assertions.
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
static const uint32_t scl[32] = { 0x1c131f77u, 0xdc715fdu, 0xe428e1a9u, 0xe7450de9u, 0xb9c1ef2u, 0xf7011329u, 0xf269e722u, 0x8b6f32bu, 0xe90d0d0eu, 0x14150023u, 0x473ea08u, 0x12750cedu, 0x1c7d10f4u, 0x28ae147u, 0x9870acau, 0x13b9ffd6u, 0xfb6711dfu, 0x8401cfbu, 0xd49e2bdu, 0x15321137u, 0xfede06b1u, 0x17c30b13u, 0x18fdefefu, 0x16de05a1u, 0x122111d9u, 0xe87efb54u, 0x4ab0750u, 0xfd03ebe7u, 0xedfe55cu, 0xfb291319u, 0xe30fefd2u, 0xf29f1947u };
#define W(off, v) (*(volatile uint32_t *)(0x1F801000u + (off)) = (v))
#define R(off) ((void)*(volatile uint32_t *)(0x1F801000u + (off)))
static uint32_t sk[24], st_[24], ss[24], sc[24]; static int sn; static uint16_t sT0;
#define S(k) do { if (sn < 24) { sk[sn] = (k); st_[sn] = (uint16_t)(T2 - sT0); ss[sn] = VR32(MDEC_STAT); sc[sn] = VR32(DMA0_CHCR); sn++; } } while (0)
#include "case10.inc"
static void fe00fill() { mdec_ctrl(0); feed((1u << 29) | (1u << 27) | 32u); for (int i = 0; i < 32; i++) feed(0xFE00FE00u); drain(0); resetMdec(); }
static void __attribute__((noinline)) trial(uint32_t n, uint32_t d) {
    volatile uint32_t *const p = (volatile uint32_t *)0xBF801820u;
    uint32_t c = d >> 1;
    *p = 0x28000000u | n;
    for (uint32_t i = 0; i < n; i++) *p = 0xFE00FE00u;
    __asm__ volatile(".set noreorder\n1: bnez %0, 1b\n addiu %0, %0, -1\n.set reorder" : "+r"(c));
    *p = 0x3E000001u; *p = 0xEDE7FE00u;
}
static void __attribute__((noinline)) rows() {
    static const uint32_t ns[3] = { 1, 2, 4 };
    static uint32_t ds[25]; for (int i = 0; i < 25; i++) ds[i] = 128 + 16 * i;
    for (int q = 0; q < 3; q++)
        for (int k = 0; k < 25; k++)
            for (int w = 0; w < 2; w++) {   // the first pass warms the cache, the second is printed
                fe00fill(); mdec_ctrl(0);
                trial(ns[q], ds[k]);
                { const uint16_t b0 = T2; while ((uint16_t)(T2 - b0) < 2000) {} }
                const uint32_t st = VR32(MDEC_STAT);
                drain(1300);
                if (w) printf("N %u d %u: %08x\n", (unsigned)ns[q], (unsigned)ds[k], (unsigned)st);
                resetMdec();
            }
}

int main() {
    printf("\nmdec/mdec-phgate47\n");
    printf("How long the window behind a decode command lasts. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    rows();
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate47: Done.\n");
    for (;;) VSync(0);
}
