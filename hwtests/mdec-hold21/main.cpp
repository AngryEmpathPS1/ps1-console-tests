/*
 * mdec/mdec-hold21 - DOES STATUS BIT 27 STAY ON BELOW 32 WORDS ONCE ON? (2026-12-20, the zero-reach session; the owner is AngryEmpath;
 * KNOWN-OPEN 38254bd9).
 *
 * WHY. hwtests/mdec-hold8 .. hold19 (7001 = 7501-u2 = 7502): a held 8 bpp block's release reads as 6 words at once, 14 by ~185, 16
 * by ~440 - or as this core's release (8 at 185, 16 at 440) with bit 27 staying on down to 26 words visible. The two differ away
 * from a release: here, in a plain stream.
 *
 * WHAT IT DOES. A CPU-fed padded 8 bpp n4 command (bit 29), nobody reading until bit 27 first sets (32 words out); then at once the
 * CPU reads j words (j = 0 .. 10) and reads the status ONCE: "S j<j>:" bit 27 (1/0), four trials. Then the same after 6,000
 * cycles (48 out, the 4th block held) with 16 + j words read: "L j<j>:". No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold21 --raw`.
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

static int __attribute__((noinline)) trial(int j, int late) {
    resetMdec();
    for (int i = 0; i < 32; i++) in[i] = i < 4 ? ((0xFE00u << 16) | (1u << 10) | ((uint32_t)(i * 37 + 11) & 0xFF)) : 0xFE00FE00u;
    mdec_ctrl(1u << 29);
    write32(MDEC_DATA, (1u << 29) | (1u << 27) | 32u);
    for (int i = 0; i < 32; i++) feed(in[i]);
    { uint32_t g = 0; while (!(VR32(MDEC_STAT) & (1u << 27)) && ++g < 200000) { } }
    int n = j;
    if (late) { waitc(6000); n += 16; }
    for (int i = 0; i < n; i++) VR32(MDEC_DATA);
    const int b = (VR32(MDEC_STAT) >> 27) & 1;
    { uint32_t g = 0; while (++g < 4000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) VR32(MDEC_DATA); } }
    resetMdec();
    return b;
}
static void row(const char *tag, int j, int late) {
    printf("%s j%d:", tag, j);
    for (int r = 0; r < 4; r++) printf(" %d", trial(j, late));
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold21\n");
    printf("Bit 27 after j words read below 32. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    for (int j = 0; j <= 10; j++) row("S", j, 0);
    for (int j = 0; j <= 10; j++) row("L", j, 1);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold21: Done.\n");
    for (;;) VSync(0);
}
