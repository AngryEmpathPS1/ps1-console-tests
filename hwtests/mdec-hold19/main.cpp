/*
 * mdec/mdec-hold19 (hold18 with W counted from the command word, not the feed's end: hold18's dense feed ends late) - IS A HELD BLOCK READY ON THE DECODER'S OWN TIME, AND DOES THAT TIME DEPEND ON THE BLOCK? (2026-12-20, the zero-reach
 * session; the owner is AngryEmpath; KNOWN-OPEN 38254bd9).
 *
 * WHY. hwtests/mdec-hold16 (7001 = 7501-u2 = 7502): an 8 bpp n4 decode held at 48 words shows its 4th block's first words ~2,045
 * cycles from the command at every short hold - ~384 after the 3rd block, where this core's block clock (one a 512, hold17 = the
 * consoles with nobody reading) puts it at 2,177. If the decoder takes ~384 for a DC-only block and the output paces blocks at 512,
 * a block whose run-length stage reads more words takes longer: a dense 4th block is ready later; the 512 pace does not move.
 *
 * WHAT IT DOES. hold16's trial (DMA0-fed, bits 29 + 30, the CPU reads 17 words, bit 27 polled; rel from the 16th read) for W =
 * 1,500 .. 2,150 by 25, with the 4th block sparse ("S": DC only, 1 halfword + FE00) or dense ("D": DC + 62 AC of run 0, value 1,
 * then FE00 - 32 words; the command 35 words, padded to 64). "<S|D> W<w>: rel", two trials. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold19 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DMA1_MADR 0x1F801090
#define DMA1_BCR  0x1F801094
#define DMA1_CHCR 0x1F801098
#define DPCR      0x1F8010F0
#define MDEC_STAT 0x1F801824
#define MDEC_DATA 0x1F801820
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)

static uint32_t in[64];
static int g_dense = 0;
static int g_k = 24;
static uint32_t out[64];

static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void feed(uint32_t v) { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 30)) && ++g < 20000) { } write32(MDEC_DATA, v); }
static void waitc(uint32_t c) { uint32_t acc = 0; uint16_t lt = T2; while (acc < c) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }

/* dmaFeed: DMA0 sends the command's words; ctrl: control bits; rd: 0 CPU, 1 DMA1 bs 8 x 2, 2 DMA1 bs 1 x 16 */
static uint32_t __attribute__((noinline)) trial(int dmaFeed, uint32_t ctrl, int rd, uint32_t W, uint32_t ctrl2) {
    resetMdec();
    int nw = 32;
    for (int i = 0; i < 64; i++) in[i] = 0xFE00FE00u;
    for (int i = 0; i < 3; i++) in[i] = (0xFE00u << 16) | (1u << 10) | ((uint32_t)(i * 37 + 11) & 0xFF);
    if (!g_dense) in[3] = (0xFE00u << 16) | (1u << 10) | 122u;
    else { uint16_t *h = (uint16_t *)&in[3]; h[0] = (1u << 10) | 122u; for (int j = 1; j <= 62; j++) h[j] = 1u; h[63] = 0xFE00u; nw = 64; }
    mdec_ctrl(ctrl);
    const uint16_t tc = T2;
    write32(MDEC_DATA, (1u << 29) | (1u << 27) | (uint32_t)nw);
    if (dmaFeed) {
        write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
        write32(DMA0_BCR, ((uint32_t)(nw / 32) << 16) | 32u);
        write32(DMA0_CHCR, 0x01000201);
        { uint32_t g = 0; while ((VR32(DMA0_CHCR) & 0x01000000u) && ++g < 200000) { } }
    } else {
        for (int i = 0; i < nw; i++) feed(in[i]);
    }
    { uint32_t acc = (uint16_t)(T2 - tc); uint16_t lt = T2; while (acc < W) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }
    if (ctrl2) mdec_ctrl(ctrl2);
    uint16_t tk;
    if (rd == 0) {
        for (int i = 0; i < 15; i++) VR32(MDEC_DATA);
        VR32(MDEC_DATA); tk = T2;
        for (int i = 16; i < g_k; i++) VR32(MDEC_DATA);
    } else {
        write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
        write32(DMA1_BCR, ((3u << 16) | 8u));
        write32(DMA1_CHCR, 0x01000200);
        uint32_t g = 0; while ((VR32(DMA1_CHCR) & 0x01000000u) && ++g < 200000) { }
        tk = T2;
    }
    uint32_t rel = 0; uint16_t lt = tk;
    for (;;) {
        const uint16_t t = T2; rel += (uint16_t)(t - lt); lt = t;
        if (VR32(MDEC_STAT) & (1u << 27)) break;
        if (rel > 60000) { rel = 60000; break; }
    }
    { uint32_t g = 0; while (++g < 4000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) VR32(MDEC_DATA); } }
    resetMdec();
    return rel;
}
static void row(uint32_t W, int dense) {
    g_k = 17; g_dense = dense; printf("%s W%u:", dense ? "D" : "S", (unsigned)W);
    for (int r = 0; r < 2; r++) printf(" %u", (unsigned)trial(1, 0x60000000u, 0, W, 0));
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold19\n");
    printf("A held block's readiness, sparse against dense: bit 27 after 17 words. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    for (uint32_t W = 1700; W <= 2600; W += 25) { row(W, 0); row(W, 1); }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold19: Done.\n");
    for (;;) VSync(0);
}
