/*
 * mdec/mdec-phgate41 - FUZZ BATCH 21602 CASE 10'S INPUT RAM, REPLAYED (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate40 (7001 = 7501-u2 = 7502): a 33-store table back to back loses the command 0 .. 6 nops behind (and at 10),
 * a store every 2 cycles 0 .. 2. cold-io (2026-12-21) asks how the window grows with the burst's LENGTH: an extra cycle every N port
 * stores grows with L from the start; an input-FIFO limit shows nothing below ~32 words.
 *
 * WHAT IT DOES. A FE00h FILL and a reset; a colour quant table (40000001h + 32 words) whose last L stores go back to back (F) or one
 * every 2 cycles (G: a nop between), the earlier ones ~11+ cycles apart; at L 40 / 48 the burst starts with a FE00h-only decode command
 * (28000000h | L - 34, then its FE00FE00h words), whose end is no table's; then K nops, then 3E000001h, EDE7FE00h; 2,000 cycles; the
 * status: "<tag> L <L> K <K>: <status>". L 4, 8, 16, 24, 32, 40, 48; K 0 .. 12. One trial (a cache-warm pass first). 8304FE00h = the
 * command lost (EDE7FE00h taken), A785FFFFh = taken. No assertions.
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
static const uint32_t tb[33] = { 0x60000000u, 0x1c131f77u, 0xdc715fdu, 0xe428e1a9u, 0xe7450de9u, 0xb9c1ef2u, 0xf7011329u, 0xf269e722u, 0x8b6f32bu, 0xe90d0d0eu, 0x14150023u, 0x473ea08u, 0x12750cedu, 0x1c7d10f4u, 0x28ae147u, 0x9870acau, 0x13b9ffd6u, 0xfb6711dfu, 0x8401cfbu, 0xd49e2bdu, 0x15321137u, 0xfede06b1u, 0x17c30b13u, 0x18fdefefu, 0x16de05a1u, 0x122111d9u, 0xe87efb54u, 0x4ab0750u, 0xfd03ebe7u, 0xedfe55cu, 0xfb291319u, 0xe30fefd2u, 0xf29f1947u };
#define DLYN(c) do { uint32_t n_ = (c); __asm__ volatile(".set noreorder\n1: bnez %0, 1b\n addiu %0, %0, -1\n.set reorder" : "+r"(n_)); } while (0)
static const uint32_t TW = 0x01010101u;
// the fast tail: the last L stores of a colour quant table (40000001h + 32 words); L > 33: a FE00h-only decode command (28000000h |
// L - 34) and its L - 34 FE00FE00h words first - its end is no table's. Then K nops, then the command.
template <int L, int K, int G> static void __attribute__((noinline)) tail() {
    __asm__ volatile(".set noreorder\n"
        " .if %2 > 33\n  sw %8, 0(%1)\n  .rept %4\n   nop\n  .endr\n"
        "  .rept %2 - 34\n   sw %9, 0(%1)\n   .rept %4\n    nop\n   .endr\n  .endr\n"
        "  sw %5, 0(%1)\n  .rept %4\n   nop\n  .endr\n"
        "  .rept 32\n   sw %0, 0(%1)\n   .rept %4\n    nop\n   .endr\n  .endr\n"
        " .else\n  .rept %2\n   sw %0, 0(%1)\n   .rept %4\n    nop\n   .endr\n  .endr\n .endif\n"
        " .rept %3\n  nop\n .endr\n sw %6, 0(%1)\n sw %7, 0(%1)\n .set reorder"
        :: "r"(TW), "r"(0xBF801820u), "i"(L), "i"(K), "i"(G), "r"(0x40000001u), "r"(0x3E000001u), "r"(0xEDE7FE00u),
           "r"(0x28000000u | (L > 33 ? L - 34 : 0)), "r"(0xFE00FE00u) : "memory");
}
typedef void (*tailf)(void);
#define K13(L, G) tail<L, 0, G>, tail<L, 1, G>, tail<L, 2, G>, tail<L, 3, G>, tail<L, 4, G>, tail<L, 5, G>, tail<L, 6, G>, tail<L, 7, G>, tail<L, 8, G>, tail<L, 9, G>, tail<L, 10, G>, tail<L, 11, G>, tail<L, 12, G>
static const tailf tails[2][7][13] = {
    { { K13(4, 0) }, { K13(8, 0) }, { K13(16, 0) }, { K13(24, 0) }, { K13(32, 0) }, { K13(40, 0) }, { K13(48, 0) } },
    { { K13(4, 1) }, { K13(8, 1) }, { K13(16, 1) }, { K13(24, 1) }, { K13(32, 1) }, { K13(40, 1) }, { K13(48, 1) } },
};
static const int LS[7] = { 4, 8, 16, 24, 32, 40, 48 };
// the slow head: the colour quant table's first 33 - L stores, ~11+ cycles apart (none at L > 33)
static void __attribute__((noinline)) head(int L) {
    volatile uint32_t *const d = (volatile uint32_t *)0xBF801820u;
    for (int i = 0; i < 33 - L; i++) { *d = i == 0 ? 0x40000001u : TW; DLYN(3); }
}
static void __attribute__((noinline)) rows(int g) {
    for (int l = 0; l < 7; l++) {
        for (int k = 0; k <= 12; k++) {
            for (int w = 0; w < 2; w++) {   // the first pass warms the cache, the second is printed
                fe00fill(); mdec_ctrl(0);
                head(LS[l]); tails[g][l][k]();
                { const uint16_t b0 = T2; while ((uint16_t)(T2 - b0) < 2000) {} }
                const uint32_t st = VR32(MDEC_STAT);
                drain(1300);
                if (w) printf("%c L %d K %d: %08x\n", g ? 'G' : 'F', LS[l], k, (unsigned)st);
                resetMdec();
            }
        }
    }
}

int main() {
    printf("\nmdec/mdec-phgate41\n");
    printf("The window by the burst length. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    rows(0);
    rows(1);
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate41: Done.\n");
    for (;;) VSync(0);
}
