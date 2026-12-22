/*
 * mdec/mdec-phgate51 - FUZZ BATCH 21602 CASE 10'S INPUT RAM, REPLAYED (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate49 (three consoles): after a mono command's last word the console takes block 2's word ~280 cycles after
 * block 1's, before block 1's first output word; this core waits for the output (512 a block). If the same stage runs ahead in the
 * middle of a command, DMA0's request pace moves with it. When are the words of a longer command taken?
 *
 * mdec-phgate50 (three consoles): with the output unread the eight words stored after the input stalled (bounded waits) never
 * decode (512 words out, this core 1,024). Here the status right after each of words 30 .. 39, before and after the drain.
 *
 * WHAT IT DOES. The input RAM filled with FE00FE00h; 28000028h; forty one-word blocks (FE000400h | dc), each stored once status bit 30
 * (data-in full) reads clear (bounded 6,000 cycles), its time kept; then every status change for 6,000 cycles. R: each output word
 * read as soon as bit 31 says there is one; U: none read until the end. "<R|U> w: t0 .. t7 | <t:status ...> | out <words>". Two
 * passes, the second printed. No assertions.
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
static void fillW(uint32_t w) { mdec_ctrl(0); feed((1u << 29) | (1u << 27) | 32u); for (int i = 0; i < 32; i++) feed(w); drain(0); resetMdec(); }
static uint32_t wT[40], wS[40], evT[96], evS[96];
static void __attribute__((noinline)) trial(int rd, int pr) {
    fillW(0xFE00FE00u); mdec_ctrl(0);
    uint32_t c = 0, prev = 0, ne = 0, nr = 0; uint16_t lt = T2;
    VR32(MDEC_DATA) = 0x28000028u;
    for (uint32_t i = 0; i < 41; i++) {
        for (;;) {
            const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t;
            const uint32_t st = VR32(MDEC_STAT);
            if (st != prev && ne < 96) { evT[ne] = c; evS[ne] = st; ne++; prev = st; }
            if (rd && !(st & 0x80000000u)) { (void)VR32(MDEC_DATA); nr++; }
            if (i == 40) { if (c > 30000) break; continue; }
            if (!(st & 0x40000000u) || c > 6000u * (i + 1)) break;
        }
        if (i < 40) { wT[i] = c; VR32(MDEC_DATA) = 0xFE000400u | ((i * 37u + 11u) & 0xFFu); wS[i] = VR32(MDEC_STAT); }
    }
    const uint32_t mid = VR32(MDEC_STAT); const uint32_t out = nr + drain(0); const uint32_t fin = VR32(MDEC_STAT);
    if (pr) {
        printf("%c w:", rd ? 'R' : 'U');
        for (int i = 0; i < 40; i++) printf(" %u", (unsigned)wT[i]);
        printf(" | after:"); for (int i = 30; i < 40; i++) printf(" %08x", (unsigned)wS[i]);
        printf(" | mid %08x fin %08x", (unsigned)mid, (unsigned)fin);
        printf(" |");
        for (uint32_t i = 0; i < ne; i++) printf(" %u:%08x", (unsigned)evT[i], (unsigned)evS[i]);
        printf(" | out %u\n", (unsigned)out);
    }
    resetMdec();
}
static void __attribute__((noinline)) rows() {
    for (int r = 0; r < 2; r++) for (int w = 0; w < 2; w++) trial(r, w);
}

int main() {
    printf("\nmdec/mdec-phgate51\n");
    printf("When the input stage takes each block's word. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    rows();
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate51: Done.\n");
    for (;;) VSync(0);
}
