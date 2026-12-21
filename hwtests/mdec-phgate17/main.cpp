/*
 * mdec/mdec-phgate17 - A RUN PAST COEFFICIENT 63 IN A COMMAND'S OWN WORDS (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate12 / 14 / 15 (7001 = 7501-u2 = 7502) showed, through phantom blocks, that an AC whose run carries the index
 * past 63 ends the block untaken and is the next block's DC (land_mdecrunkeep). This asks the same of a real decode, phantoms aside.
 *
 * WHAT IT DOES. 8 bpp commands of N words (N = 32, 6, 3), the words the halfwords DC 200, AC run 40, AC run 40 repeated (q-scale 1);
 * T: N = 32 with every 3rd halfword FE00h instead (no overshoot: control). Drained: "<tag> n <words>" and one line a 32 words
 * (the 1st, 8th, 9th, 16th, 17th, 32nd). Two commands of 32 apart by a reset each. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate17 --raw`.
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
static void dump(const char *tag, uint32_t n) {
    printf("%s n %u\n", tag, (unsigned)n);
    if (n > 1300) n = 1300;
    for (uint32_t i = 0; i * 32 < n; i++) {
        printf("%s %u:", tag, (unsigned)i);
        static const int o[6] = { 0, 7, 8, 15, 16, 31 };
        for (int k = 0; k < 6; k++) { const uint32_t j = i * 32 + o[k]; if (j < n) printf(" %08x", (unsigned)out[j]); }
        printf("\n");
    }
}
static void p8ram() {
    const uint16_t DC2 = (1u << 10) | 200u, A40 = (40u << 10) | 5u;
    const uint16_t seq[3] = { DC2, A40, A40 };
    mdec_ctrl(0);
    feed((1u << 29) | (1u << 27) | 32u);
    for (int i = 0; i < 32; i++) feed((uint32_t)seq[(2 * i) % 3] | ((uint32_t)seq[(2 * i + 1) % 3] << 16));
    drain(0);
    resetMdec();
}

int main() {
    printf("\nmdec/mdec-phgate17\n");
    printf("A run past 63 in a command's own words. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    static const char *tags[4] = { "C32", "C6", "C3", "T32" };
    static const int nw[4] = { 32, 6, 3, 32 };
    for (int k = 0; k < 4; k++) {
        const uint16_t DC2 = (1u << 10) | 200u, A40 = (40u << 10) | 5u, Z = (k == 3) ? 0xFE00u : A40;
        const uint16_t seq[3] = { DC2, A40, Z };
        resetMdec(); mdec_ctrl(0);
        write32(MDEC_DATA, (1u << 29) | (1u << 27) | (uint32_t)nw[k]);
        for (int i = 0; i < nw[k]; i++) write32(MDEC_DATA, (uint32_t)seq[(2 * i) % 3] | ((uint32_t)seq[(2 * i + 1) % 3] << 16));
        const uint32_t n = drain(1300); dump(tags[k], n);
    }
    resetMdec();
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate17: Done.\n");
    for (;;) VSync(0);
}
