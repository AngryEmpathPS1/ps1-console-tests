/*
 * mdec/mdec-hold17 - THE MONO DECODER'S BLOCK CLOCK WITH NOBODY READING (2026-12-20, the zero-reach session; the owner is AngryEmpath;
 * KNOWN-OPEN 38254bd9).
 *
 * WHY. hwtests/mdec-hold16 (7001 = 7501-u2 = 7502): a held 8 bpp n4 decode's 4th block is ready ~228 cycles before this core's block
 * slot puts it (the core: one a 512 from the last block out). Is the decoder's clock faster while nobody reads, or does it start
 * earlier?
 *
 * WHAT IT DOES. A padded 8 bpp n4 command (DMA0-fed, bits 29 + 30 - hold14's feed; and CPU-fed, bit 29), nobody reading: status polled
 * from the end of the feed (DMA0's CHCR clear / the last word written): "t1" bit 31 clear (a first word out), "t32" bit 27 set (32
 * words out: two blocks); then 16 words read by the CPU and bit 27 polled again: "t48" from the 16th read (block 3 in). Four trials.
 * No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold17 --raw`.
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


static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void feed(uint32_t v) { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 30)) && ++g < 20000) { } write32(MDEC_DATA, v); }
static void waitc(uint32_t c) { uint32_t acc = 0; uint16_t lt = T2; while (acc < c) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }

static uint32_t r1, r32, r48;
static void __attribute__((noinline)) trial(int dmaFeed, uint32_t ctrl) {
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
    uint32_t c = 0; uint16_t lt = T2; r1 = r32 = 0;
    while (c < 20000) {
        const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t;
        const uint32_t st = VR32(MDEC_STAT);
        if (!r1 && !(st & 0x80000000u)) r1 = c;
        if (st & (1u << 27)) { r32 = c; break; }
    }
    waitc(6000);
    for (int i = 0; i < 15; i++) VR32(MDEC_DATA);
    VR32(MDEC_DATA);
    uint16_t tk = T2; c = 0; lt = tk; r48 = 0;
    while (c < 20000) { const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t; if (VR32(MDEC_STAT) & (1u << 27)) { r48 = c; break; } }
    { uint32_t g = 0; while (++g < 4000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) VR32(MDEC_DATA); } }
    resetMdec();
}
static void row(const char *tag, int dmaFeed, uint32_t ctrl) {
    printf("%s:", tag);
    for (int r = 0; r < 4; r++) { trial(dmaFeed, ctrl); printf(" %u/%u/%u", (unsigned)r1, (unsigned)r32, (unsigned)r48); }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold17\n");
    printf("The mono block clock with nobody reading: t1 / t32 / t48. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    row("Kd dma0feed", 1, 0x60000000u);
    row("Kc cpufeed", 0, 1u << 29);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold17: Done.\n");
    for (;;) VSync(0);
}
