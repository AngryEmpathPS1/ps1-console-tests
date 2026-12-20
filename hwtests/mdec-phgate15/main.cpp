/*
 * mdec/mdec-phgate15 - EVERY PHANTOM BLOCK'S WORDS: WHERE THE WALK ENDS (2026-12-20, the zero-reach session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-phgate14 (7001 = 7501-u2 = 7502): fuzz batch 21602 case 10's RAM image under its 1-word 15 bpp command gives 160 words
 * where land_mdecphdata's walk gives 128 - a block more; hwtests/mdec-phgate12's P8 ends in a block of extremes (0049FFA7h) this core
 * does not make. Both RAMs end in a block the walk leaves unfinished at word 31. Does the walk go on past word 31 (into word 0 ...)?
 *
 * WHAT IT DOES. X15: case 10's image, command 3E000001h + EDE7FE00h; X8: the same image under an 8 bpp 1-word command (data EDE7FE00h);
 * P8: phgate12's DC / AC 40 / AC 40 RAM under an 8 bpp 1-word command (DC 200). Drained, then "<tag> n <words>" and one line a 32 words:
 * "<tag> <i>: <the 32 words' 1st, 8th, 9th, 16th, 17th, 32nd>". No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-phgate15 --raw`.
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
    printf("\nmdec/mdec-phgate15\n");
    printf("Every phantom block's words. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    EnterCriticalSection();
    resetMdec();
    uint32_t n;
    loadimg(); mdec_ctrl(0); write32(MDEC_DATA, 0x3E000001u); write32(MDEC_DATA, 0xEDE7FE00u); n = drain(1300); dump("X15", n); resetMdec();
    loadimg(); mdec_ctrl(0); write32(MDEC_DATA, (1u << 29) | (1u << 27) | 1u); write32(MDEC_DATA, 0xEDE7FE00u); n = drain(1300); dump("X8", n); resetMdec();
    p8ram(); mdec_ctrl(0); write32(MDEC_DATA, (1u << 29) | (1u << 27) | 1u); write32(MDEC_DATA, blk(200)); n = drain(1300); dump("P8", n); resetMdec();
    ExitCriticalSection();
    mdec_reset();
    printf("\nmdec/mdec-phgate15: Done.\n");
    for (;;) VSync(0);
}
