/*
 * mdec/mdec-hold14 - WHAT GIVES A RELEASED 8 BPP BLOCK ITS LATE STEPS: THE HOLD'S LENGTH, OR WHO OPENS THE ROOM? (2026-12-20, the
 * zero-reach session; the owner is AngryEmpath; KNOWN-OPEN 38254bd9).
 *
 * WHY. hwtests/mdec-hold11 .. hold13 (7001 = 7501-u2 = 7502): after an ~8,000-cycle hold the released block shows 6 words at once,
 * 14 at ~170, 16 at ~430 after the release, flat over the phase. mdec-dma1x's streaming rows (DMA1 reading during the decode) show no
 * such steps. Two differences: how long the block was held, and the reader that opened room.
 *
 * WHAT IT DOES. A DMA0-fed padded 8 bpp n4 command (48 words out, the 4th block held), then W cycles from the DMA0 transfer's end,
 * then 24 words read - by the CPU ("C") or by DMA1 bs 8 x 3 ("D") - then status bit 27 polled (32 out: the released block's 8th
 * word): "H<C|D> W: rel" from the 16th word read (the CPU's), or from DMA1's CHCR seen clear (D; the 16th word went ~2 blocks
 * earlier). W = 1,600 (the 4th block not yet decoded), 2,200, 2,600, 3,200, 4,000, 8,000. Four trials. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold14 --raw`.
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

static uint32_t in[32];
static uint32_t out[64];

static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void feed(uint32_t v) { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 30)) && ++g < 20000) { } write32(MDEC_DATA, v); }
static void waitc(uint32_t c) { uint32_t acc = 0; uint16_t lt = T2; while (acc < c) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }

/* dmaFeed: DMA0 sends the command's words; ctrl: control bits; rd: 0 CPU, 1 DMA1 bs 8 x 2, 2 DMA1 bs 1 x 16 */
static uint32_t __attribute__((noinline)) trial(int dmaFeed, uint32_t ctrl, int rd, uint32_t W) {
    resetMdec();
    for (int i = 0; i < 32; i++) in[i] = i < 4 ? ((0xFE00u << 16) | (1u << 10) | ((uint32_t)(i * 37 + 11) & 0xFF)) : 0xFE00FE00u;
    mdec_ctrl(ctrl);
    write32(MDEC_DATA, (1u << 29) | (1u << 27) | 32u);
    if (dmaFeed) {
        write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
        write32(DMA0_BCR, (1 << 16) | 32u);
        write32(DMA0_CHCR, 0x01000201);
        { uint32_t g = 0; while ((VR32(DMA0_CHCR) & 0x01000000u) && ++g < 200000) { } }
    } else {
        for (int i = 0; i < 32; i++) feed(in[i]);
    }
    waitc(W);
    uint16_t tk;
    if (rd == 0) {
        for (int i = 0; i < 15; i++) VR32(MDEC_DATA);
        VR32(MDEC_DATA); tk = T2;
        for (int i = 0; i < 8; i++) VR32(MDEC_DATA);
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
static void row(const char *tag, int dmaFeed, uint32_t ctrl, int rd, uint32_t W) {
    printf("%s %u:", tag, (unsigned)W);
    for (int r = 0; r < 4; r++) printf(" %u", (unsigned)trial(dmaFeed, ctrl, rd, W));
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold14\n");
    printf("A released 8 bpp block's late steps by hold length and reader: bit 27 after 24 words. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    { static const uint32_t Ws[] = { 1600, 2200, 2600, 3200, 4000, 8000 };
      for (int i = 0; i < 6; i++) row("HC", 1, 0x60000000u, 0, Ws[i]);
      for (int i = 0; i < 6; i++) row("HD", 1, 0x60000000u, 1, Ws[i]); }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold14: Done.\n");
    for (;;) VSync(0);
}
