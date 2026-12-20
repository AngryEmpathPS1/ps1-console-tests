/*
 * mdec/mdec-hold9 - WHAT MAKES A HELD 8 BPP BLOCK WAIT WHEN DMA1 READS AND NOT WHEN THE CPU DOES (2026-12-20, the zero-reach session;
 * the owner is AngryEmpath; KNOWN-OPEN 38254bd9, main's ask: find what sets DMA1's ~150).
 *
 * WHY. hwtests/mdec-hold8 (7001 = 7501-u2 = 7502): a CPU-fed decode, the CPU reading the data port one word past 32 out, sees status
 * bit 27 again 25 cycles on - the held block's first half at once. hwtests/mdec-dma1late2 (DMA0-fed, DMA1 bs 8): after 24 words the
 * 4th DMA1 block waits ~150 (8507:24 8657:32 on the 7001), as if the released half came ~150 - 185 after room opened. The two tests
 * differ in the reader (CPU / DMA1), the feed (CPU / DMA0) and the control word (bit 29 only / bits 29 + 30). One change a row.
 *
 * WHAT IT DOES. A padded 32-word 8 bpp command of 4 DC-only blocks (64 words out, 48 of them before the 4th block waits), ~8,000
 * cycles for the decoder to stop, then 16 words read (the reader below), then ONE more word by the CPU, then status bit 27 polled:
 * "H<row>: rel" = cycles from the end of the 16th word's read (the CPU's read, or DMA1's CHCR seen clear) to the poll that saw
 * bit 27 set, four trials.
 *   H1 CPU-fed, control bit 29, the CPU reads 16            (hold8's case)
 *   H2 CPU-fed, control bits 29 + 30, the CPU reads 16
 *   H3 DMA0-fed (bits 29 + 30), the CPU reads 16
 *   H4 DMA0-fed, DMA1 bs 8 x 2 reads 16                     (dma1late2's reader)
 *   H5 CPU-fed (bits 29 + 30), DMA1 bs 8 x 2 reads 16
 *   H6 DMA0-fed, DMA1 bs 1 x 16 reads 16
 * A poll turn is ~12 cycles; 60000 = never.
 *
 * READ IT LIKE THIS. H1 ~25 (hold8). The row where rel jumps to ~150 - 185 names what sets the wait. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold9 --raw`.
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
static uint32_t __attribute__((noinline)) trial(int dmaFeed, uint32_t ctrl, int rd) {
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
    waitc(8000);
    uint16_t tk;
    if (rd == 0) {
        for (int i = 0; i < 15; i++) VR32(MDEC_DATA);
        VR32(MDEC_DATA); tk = T2;
    } else {
        write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
        write32(DMA1_BCR, rd == 1 ? ((2u << 16) | 8u) : ((16u << 16) | 1u));
        write32(DMA1_CHCR, 0x01000200);
        uint32_t g = 0; while ((VR32(DMA1_CHCR) & 0x01000000u) && ++g < 200000) { }
        tk = T2;
    }
    VR32(MDEC_DATA);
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
static void row(const char *tag, int dmaFeed, uint32_t ctrl, int rd) {
    printf("%s:", tag);
    for (int r = 0; r < 4; r++) printf(" %u", (unsigned)trial(dmaFeed, ctrl, rd));
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold9\n");
    printf("A held 8 bpp block's release by reader, feed and control bits: bit 27 polled after 16 + 1 words. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    row("H1 cpufeed b29 cpu", 0, 1u << 29, 0);
    row("H2 cpufeed b29+30 cpu", 0, 0x60000000u, 0);
    row("H3 dma0feed cpu", 1, 0x60000000u, 0);
    row("H4 dma0feed dma1 bs8", 1, 0x60000000u, 1);
    row("H5 cpufeed dma1 bs8", 0, 0x60000000u, 1);
    row("H6 dma0feed dma1 bs1", 1, 0x60000000u, 2);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold9: Done.\n");
    for (;;) VSync(0);
}
