/*
 * mdec/mdec-slice24 - does restarting DMA1 hide a decode's end latency? (2026-12-11, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. hwtests/mdec-shape24 on the SCPH-7001, 7501-u2 and 7502: a 24 bpp decode with ONE DMA1 start ends ~50 past this core's
 * (v0.377.450), DC-only blocks or FF9's own, 1, 2 or 14 macroblocks. hwtests/mdec-slices / mdec-replay (FF9's command, DMA1 restarted
 * for each of 20 columns on the game's timetable, six consoles identical) show no such delay on the last column. What of the slicing
 * hides it - DMA1 off between columns (the decoder banking output), the restart itself, or the poll that waits for each column?
 *
 * WHAT IT DOES. FF9's first 14 macroblocks (ff9mb.h, experiments/mdec1/mkshape24.js) or DC-only blocks, padded to 32 words, 24 bpp,
 * DMA0 in at bs 32. DMA1 out at bs 32 in two columns of 7 macroblocks (42 blocks of 32 each): column A started with the command;
 * the CPU polls DMA1's CHCR bit 24 (as FF7's player does) and starts column B G cycles after A ends (Timer 2 busy-wait). Rows:
 * G = 0, 1,000, 5,000, 12,000 (Timer 2 is 16 bits), and ONE (one DMA1 start, 84 blocks, its end polled the same way). Each prints, from the command:
 * A's end, B's start, B's end (the CHCR poll, ~10 cycles), and busy's clear (a status poll after B's end).
 *   <kind> <row>: A <t> B <t> end <t> busy <t>
 *
 * READ IT LIKE THIS. Against your emulator: B's length (end - B) and busy - end, per G. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-slice24 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>
#include <stdio.h>

#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DMA1_MADR 0x1F801090
#define DMA1_BCR  0x1F801094
#define DMA1_CHCR 0x1F801098
#define DPCR      0x1F8010F0
#define MDEC_STAT 0x1F801824
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)

#include "../mdec-shape24/ff9mb.h"
static uint32_t in[768];
static uint32_t out[2700];
static int g_w;

static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }

static void prep(int ff) {
    int w;
    if (ff) {
        const int h = ff9end[13];
        w = (h + 1) / 2;
        for (int k = 0; k < w; k++) in[k] = ff9mb[k];
        if (h & 1) in[w - 1] = (in[w - 1] & 0xFFFFu) | 0xFE000000u;
    } else {
        for (int b = 0; b < 84; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
        w = 84;
    }
    while (w % 32) in[w++] = 0xFE00FE00u;
    g_w = w;
}

// one decode: g < 0 = one DMA1 start for the whole picture
static void one(int g, uint16_t *rA, uint16_t *rB, uint16_t *rE, uint16_t *rBusy) {
    for (int i = 0; i < 2688; i++) out[i] = 0xA5A5A5A5u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((uint32_t)(g_w / 32) << 16) | 32u);
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((g < 0 ? 84u : 42u) << 16) | 32u);
    const uint16_t t0 = T2;
    write32(0x1F801820, (1u << 29) | (2u << 27) | (uint32_t)g_w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    uint32_t n = 0;
    while ((VR32(DMA1_CHCR) & 0x01000000u) && ++n < 400000) { }
    const uint16_t tA = T2;
    uint16_t tB = tA, tE = tA;
    if (g >= 0) {
        while ((uint16_t)(T2 - tA) < (uint16_t)g) { }
        write32(DMA1_MADR, ((uint32_t)out & 0xFFFFFF) + 42u * 32u * 4u);
        write32(DMA1_BCR, (42u << 16) | 32u);
        tB = T2;
        write32(DMA1_CHCR, 0x01000200);
        n = 0;
        while ((VR32(DMA1_CHCR) & 0x01000000u) && ++n < 400000) { }
        tE = T2;
    }
    n = 0;
    while (((VR32(MDEC_STAT) >> 29) & 1) && ++n < 400000) { }
    const uint16_t tS = T2;
    while ((VR32(DMA0_CHCR) & 0x01000000u) && ++n < 800000) { }
    if (VR32(DMA0_CHCR) & 0x01000000u) write32(DMA0_CHCR, 0);
    if (VR32(DMA1_CHCR) & 0x01000000u) write32(DMA1_CHCR, 0);
    mdec_ctrl(0); resetMdec();
    *rA = (uint16_t)(tA - t0); *rB = (uint16_t)(tB - t0); *rE = (uint16_t)(tE - t0); *rBusy = (uint16_t)(tS - t0);
}

static void row(const char *kind, int g) {
    uint16_t a, b, e, s;
    one(g, &a, &b, &e, &s);   // warm
    one(g, &a, &b, &e, &s);
    if (g < 0) printf("%s ONE: A %u B %u end %u busy %u\n", kind, (unsigned)a, (unsigned)b, (unsigned)e, (unsigned)s);
    else printf("%s G%d: A %u B %u end %u busy %u\n", kind, g, (unsigned)a, (unsigned)b, (unsigned)e, (unsigned)s);
}

int main() {
    printf("\nmdec/mdec-slice24\n");
    printf("A 14-macroblock 24 bpp decode, DMA1 in two columns restarted G cycles after the first ends (or ONE start);\n");
    printf("from the command: A's end, B's start, B's end, busy's clear. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    for (int ff = 1; ff >= 0; ff--) {
        prep(ff);
        const char *k = ff ? "FF" : "DC";
        row(k, -1); row(k, 0); row(k, 1000); row(k, 5000); row(k, 12000);
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-slice24: Done.\n");
    for (;;) VSync(0);
}
