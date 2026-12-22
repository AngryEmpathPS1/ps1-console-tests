/*
 * mdec/mdec-phgate45 - FUZZ BATCH 21602 CASE 10'S INPUT RAM, REPLAYED (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate44 (7001 = 7501-u2 = 7502): right after a decode command's last word the consoles read busy with data-in full,
 * and with a mono block's output unread every later word is lost. (1) Is the word right behind a DECODE command's last word lost, as
 * behind a table's (phgate38: 0 .. 2 nops lost, 3+ taken)? (2) How many of the mono block's output words must be read before a word
 * is taken again?
 *
 * WHAT IT DOES. A FE00h FILL and a reset each trial.
 *   W  28000002h, FE00FE00h, FE00FE00h stored back to back (a decode command with no block), then K nops, then 3E000001h, EDE7FE00h;
 *      2,000 cycles; the status. K 0 .. 16. 8304FE00h = 3E000001h lost (EDE7FE00h taken), A785FFFFh = taken.
 *   Q  the same behind a quant table (40000000h + 16 words back to back) - phgate38's control in this program.
 *   H  28000002h, FE000005h, FE00FE00h (one mono 8 bpp block); 2,000 cycles; r of its 16 output words read (r 0 .. 16); then
 *      28000001h; the status at once and 2,000 cycles on: "H r <r>: <status> <status>" - low halfword 0000h = the new command taken.
 * One trial each (W / Q after a cache-warm pass). No assertions.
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
// W: a decode command with no block, back to back, then K nops, the command; Q: a quant table, back to back, the same
template <int K, int Q> static void __attribute__((noinline)) tail() {
    __asm__ volatile(".set noreorder\n"
        " .if %3\n  sw %6, 0(%0)\n  .rept 16\n   sw %7, 0(%0)\n  .endr\n"
        " .else\n  sw %1, 0(%0)\n  sw %2, 0(%0)\n  sw %2, 0(%0)\n .endif\n"
        " .rept %8\n  nop\n .endr\n sw %4, 0(%0)\n sw %5, 0(%0)\n .set reorder"
        :: "r"(0xBF801820u), "r"(0x28000002u), "r"(0xFE00FE00u), "i"(Q), "r"(0x3E000001u), "r"(0xEDE7FE00u), "r"(0x40000000u),
           "r"(0x01010101u), "i"(K) : "memory");
}
typedef void (*tailf)(void);
static const tailf tails[2][17] = { { tail<0, 0>, tail<1, 0>, tail<2, 0>, tail<3, 0>, tail<4, 0>, tail<5, 0>, tail<6, 0>, tail<7, 0>, tail<8, 0>, tail<9, 0>, tail<10, 0>, tail<11, 0>, tail<12, 0>, tail<13, 0>, tail<14, 0>, tail<15, 0>, tail<16, 0> }, { tail<0, 1>, tail<1, 1>, tail<2, 1>, tail<3, 1>, tail<4, 1>, tail<5, 1>, tail<6, 1>, tail<7, 1>, tail<8, 1>, tail<9, 1>, tail<10, 1>, tail<11, 1>, tail<12, 1>, tail<13, 1>, tail<14, 1>, tail<15, 1>, tail<16, 1> } };
static void __attribute__((noinline)) rowsWQ() {
    for (int q = 0; q < 2; q++)
        for (int k = 0; k <= 16; k++)
            for (int w = 0; w < 2; w++) {   // the first pass warms the cache, the second is printed
                fe00fill(); mdec_ctrl(0);
                tails[q][k]();
                { const uint16_t b0 = T2; while ((uint16_t)(T2 - b0) < 2000) {} }
                const uint32_t st = VR32(MDEC_STAT);
                drain(1300);
                if (w) printf("%c K %d: %08x\n", q ? 'Q' : 'W', k, (unsigned)st);
                resetMdec();
            }
}
static void __attribute__((noinline)) rowsH() {
    for (int r = 0; r <= 16; r++) {
        fe00fill(); mdec_ctrl(0);
        VR32(MDEC_DATA) = 0x28000002u; VR32(MDEC_DATA) = 0xFE000005u; VR32(MDEC_DATA) = 0xFE00FE00u;
        { const uint16_t b0 = T2; while ((uint16_t)(T2 - b0) < 2000) {} }
        for (int i = 0; i < r; i++) (void)VR32(MDEC_DATA);
        VR32(MDEC_DATA) = 0x28000001u;
        const uint32_t s1 = VR32(MDEC_STAT);
        { const uint16_t b0 = T2; while ((uint16_t)(T2 - b0) < 2000) {} }
        const uint32_t s2 = VR32(MDEC_STAT);
        printf("H r %d: %08x %08x\n", r, (unsigned)s1, (unsigned)s2);
        drain(1300);
        resetMdec();
    }
}

int main() {
    printf("\nmdec/mdec-phgate45\n");
    printf("Behind a decode command's last word; a mono block's output and the next word. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    rowsWQ();
    rowsH();
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate45: Done.\n");
    for (;;) VSync(0);
}
