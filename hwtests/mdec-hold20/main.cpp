/*
 * mdec/mdec-hold20 - EVERY WORD'S TIME: WHEN EACH OF AN 8 BPP n4 DECODE'S 64 WORDS CAN FIRST BE READ, STREAMED AND HELD (2026-12-20,
 * the zero-reach session; the owner is AngryEmpath; KNOWN-OPEN 38254bd9).
 *
 * WHY. hwtests/mdec-hold8 .. hold19 (7001 = 7501-u2 = 7502) give thresholds; this gives the timeline itself, which a model can be
 * read straight against.
 *
 * WHAT IT DOES. A CPU-fed padded 8 bpp n4 command (control bit 29), then: "ST" - the CPU polls status bit 31 and reads each word
 * the moment it is there, recording the time (from the command word) of every read; "HD" - the same after waiting 4,000 cycles
 * first (the 4th block held at 48 out). 64 times a row, two trials each. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold20 --raw`.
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

static uint16_t tw[64];
static void __attribute__((noinline)) trial(uint32_t W) {
    resetMdec();
    for (int i = 0; i < 32; i++) in[i] = i < 4 ? ((0xFE00u << 16) | (1u << 10) | ((uint32_t)(i * 37 + 11) & 0xFF)) : 0xFE00FE00u;
    mdec_ctrl(1u << 29);
    const uint16_t tc = T2;
    write32(MDEC_DATA, (1u << 29) | (1u << 27) | 32u);
    for (int i = 0; i < 32; i++) feed(in[i]);
    if (W) { uint32_t acc = (uint16_t)(T2 - tc); uint16_t lt = T2; while (acc < W) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }
    uint32_t c = (uint16_t)(T2 - tc); uint16_t lt = T2;
    for (int n = 0; n < 64; ) {
        const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t;
        if (!(VR32(MDEC_STAT) & 0x80000000u)) { VR32(MDEC_DATA); tw[n++] = (uint16_t)c; }
        if (c > 30000) { while (n < 64) tw[n++] = 0xFFFF; }
    }
    resetMdec();
}
static void row(const char *tag, uint32_t W) {
    for (int r = 0; r < 2; r++) {
        trial(W); printf("%s%d:", tag, r);
        for (int i = 0; i < 64; i++) printf(" %u", (unsigned)tw[i]);
        printf("\n");
    }
}

int main() {
    printf("\nmdec/mdec-hold20\n");
    printf("Every word's time, streamed and held. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    row("ST", 0);
    row("HD", 4000);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold20: Done.\n");
    for (;;) VSync(0);
}
