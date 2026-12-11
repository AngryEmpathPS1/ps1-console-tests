/*
 * mdec/mdec-busy24 - when MDEC busy (status bit 29) clears under a poll during a 24 bpp decode's DMA1, the way Resident Evil 2 waits
 * (2026-12-11, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. experiments/mdec1/stpoll.js: Resident Evil 2 reads the MDEC status 9.2 M times in 4,000 frames - libpress's in-sync wait, `lw
 * MDEC1; and 20000000h; bnez` with a timeout, while a block-size-32 DMA1 drains 24 bpp output. Every decode the FMV discs make is 24 bpp,
 * over 32 words, DMA1 at bs 32 (tailreach3.out). src's KNOWN-OPEN: "an MDEC1 poll during a block-size-32 DMA1 never sees busy clear"
 * (mdec-edge3, commands not padded to 32 words: phantom blocks keeping the decoder busy?). Games pad to 32 words of FE00h.
 *
 * WHAT IT DOES. A 24 bpp decode of n macroblocks (6 DC-only blocks each) in, DMA0 in at bs 32, DMA1 out at bs 32; the CPU at once
 * polls ONE register in a loop until a bound: S = the MDEC status until bit 29 clears (RE2's loop), C = DMA1's CHCR until bit 24
 * clears. Printed per row and skew (0/5/10/15 nops): T/n = cycles from the command to the read that saw it clear (0 = never, within
 * the bound) / loop passes, and the status at exit (bits 31-16). Rows: n 1, 2, 4, padded to 32 words with FE00FE00 (p32) or to 8 (p8,
 * the control), p32 first and again last (the input FIFO's leftovers from p8 rows).
 *
 * READ IT LIKE THIS. S against C: busy clears before, with or after DMA1's end. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-busy24 --raw`.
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
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)
#define LIMIT 40000u

static uint32_t in[96];
static uint32_t out[800];

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static inline void skew(int k) {
    switch (k) {
        case 0: break;
        case 1: __asm__ volatile(".set noreorder\n.rept 5\nnop\n.endr\n.set reorder" ::: "memory"); break;
        case 2: __asm__ volatile(".set noreorder\n.rept 10\nnop\n.endr\n.set reorder" ::: "memory"); break;
        default: __asm__ volatile(".set noreorder\n.rept 15\nnop\n.endr\n.set reorder" ::: "memory"); break;
    }
}

static int g_w;
static uint32_t g_outw;
static void prep(int mb, int padTo) {
    const int blocks = mb * 6;
    for (int b = 0; b < blocks; b++) in[b] = (0xFE00u << 16) | (1u << 10) | ((b * 37 + 11) & 0xFF);
    int w = blocks; while (w % padTo) in[w++] = 0xFE00FE00u;
    g_w = w; g_outw = 192u * mb;
}
static uint32_t r_T, r_n, r_st;
template <int CH> static void __attribute__((noinline)) one(int k) {
    for (uint32_t i = 0; i < g_outw; i++) out[i] = 0xA5A5A5A5u;
    volatile uint32_t *reg = (volatile uint32_t *)(0xA0000000u | (CH ? DMA1_CHCR : MDEC_STAT));
    const uint32_t mask = CH ? 0x01000000u : 0x20000000u;
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((uint32_t)(g_w / 32 ? g_w / 32 : 1) << 16) | (uint32_t)(g_w >= 32 ? 32 : g_w));
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((g_outw / 32) << 16) | 32u);
    uint16_t lt = T2;
    write32(0x1F801820, (1u << 29) | (2u << 27) | (uint32_t)g_w);
    write32(DMA0_CHCR, 0x01000201);
    write32(DMA1_CHCR, 0x01000200);
    skew(k);
    uint32_t c = 0, n = 0, v;
    for (;;) {
        v = *reg; n++;
        const uint16_t t = T2; c += (uint16_t)(t - lt); lt = t;
        if (!(v & mask)) break;
        if (c > LIMIT) { c = 0; break; }
    }
    r_T = c; r_n = n; r_st = VR32(MDEC_STAT) >> 16;
    uint32_t g = 0; while (((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) && ++g < 20000) { }
    if ((VR32(DMA1_CHCR) | VR32(DMA0_CHCR)) & 0x01000000u) {
        write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~0x01000000u);
        write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~0x01000000u);
    }
    mdec_ctrl(0);
}
static void row(int mb, int padTo) {
    prep(mb, padTo);
    printf("n%d p%d w%d", mb, padTo, g_w);
    for (int ch = 0; ch < 2; ch++) {
        printf(ch ? " C" : " S");
        for (int k = 0; k < 4; k++) {
            flushCache();
            if (ch) { one<1>(k); resetMdec(); one<1>(k); } else { one<0>(k); resetMdec(); one<0>(k); }
            resetMdec();
            printf(" %u/%u/%04x", (unsigned)r_T, (unsigned)r_n, (unsigned)r_st);
        }
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-busy24\n");
    printf("A 24 bpp decode, DMA0 in and DMA1 out at bs 32; S polls MDEC status until busy (bit 29) clears, C DMA1's CHCR until\n");
    printf("bit 24 clears: T/passes/status at exit (bits 31-16) per skew, T from the command (0 = never). No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    resetMdec();
    row(1, 32);
    row(2, 32);
    row(4, 32);
    row(1, 8);
    row(2, 8);
    row(4, 8);
    row(1, 32);
    row(4, 32);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-busy24: Done.\n");
    for (;;) VSync(0);
}
