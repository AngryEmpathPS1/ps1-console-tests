/*
 * mdec/mdec-phantom - WHICH mono commands decode blocks they were never sent (phantoms), and how many: by the blocks' length in
 * halfwords, the coefficient index their runs reach, the block count, and what the input FIFO held before.
 *
 * WHY (2026-12-10, the MDEC session). hwtests/mdec-mono-dma on the SCPH-7001 (three runs), 7501-u2 and 7502: an unpadded command
 * of sparse blocks (DC + end code, 2 halfwords) hands the CPU 3 blocks more than it was sent at 4 and 8 bpp, N 1 and 3; mid
 * blocks (DC, 14 AC at runs 0-3, end code: 16 halfwords) and any command padded with FE00h to 32 words none. The phantoms are
 * what lets DMA1 (its mono request wants 32 words in the output FIFO, or the decode done) take a raw command's tail: the
 * fuzzer's pm1 pair 6 ends 3 blocks late at 4 bpp, 2 at 8 bpp. The stale input words behind the sparse rows held AC data with no
 * end code, so the phantoms are not decoded from them. STATUS "mdec-mono-dma" (and "Not modelled: the MDEC's phantom output").
 *
 * WHAT IT DOES. 8 bpp; tables once; every row resets the MDEC (and waits out its 7 deaf cycles), feeds the stream through DMA0 in
 * one block, DMA1 off, and reads the data port whenever status bit 31 is clear (raw registers, ~26 cycles a word) until ~25,000
 * cycles pass with nothing. Printed: the words read, the time of each 8-word group's first word, the first word of every block
 * after the ones sent (its content), and the status at the end.
 *   L  the LAST block's shape, N = 1 and 2 (the blocks before it sparse): k AC halfwords (k = 0..14) at run 0, and at run 3
 *      (the index reached = k or 4k).
 *   P  the FIFO primed first: a 32-word FE00h command, or a 32-word command of 0001h halfwords (each a coefficient), then
 *      sparse N 1 and mid N 1.
 *   W  the stream's word count against the blocks': sparse N 1 with 0..3 extra FE00FE00h words behind it (the command's count
 *      covering them).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DPCR      0x1F8010F0
#define MDEC_STAT 0x1F801824
#define MAXW      160

static uint32_t in[64];
static uint16_t raw[MAXW];
static uint32_t val[MAXW];

static void setup() {
    mdec_ctrl(1u << 31);
    read32(MDEC_STAT); read32(MDEC_STAT); read32(MDEC_STAT);                       /* past the reset's 7 deaf cycles */
    mdec_ctrl(1u << 30);
    write32(DPCR, read32(DPCR) | 0x88);
}

/* run one 8 bpp command of w words from in[], reading everything; returns the words read */
static int go(int w, const char* name, int sentBlocks) {
    setup();
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | w);
    volatile uint32_t* const stp = (volatile uint32_t*)MDEC_STAT;
    volatile uint32_t* const dp = (volatile uint32_t*)0x1F801820;
    volatile uint32_t* const t2 = (volatile uint32_t*)0x1F801120;
    int ne = 0, idle = 0;
    const uint16_t t0 = (uint16_t)*t2;
    write32(0x1F801820, (1u << 29) | (1u << 27) | (w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    for (;;) {
        if (!(*stp & 0x80000000u)) { const uint32_t v = *dp; const uint16_t c = (uint16_t)*t2; if (ne < MAXW) { raw[ne] = c; val[ne] = v; } ne++; idle = 0; }
        else if (++idle > 3000) break;
    }
    const uint32_t st = read32(MDEC_STAT);
    write32(DMA0_CHCR, read32(DMA0_CHCR) & ~0x01000000u);
    if (!name) return ne;
    printf("  %-22s in%2d words %3d (sent %d blocks: %d) st %08x g", name, w, ne, sentBlocks, sentBlocks * 16, (int)st);
    uint32_t acc = 0; uint16_t prev = t0;
    for (int i = 0; i < ne && i < MAXW; i++) { acc += (uint16_t)(raw[i] - prev); prev = raw[i]; if ((i & 7) == 0) printf(" %d", (int)acc); }
    printf(" |");
    for (int b = sentBlocks * 16; b < ne && b < MAXW; b += 16) printf(" %08x", (int)val[b]);
    printf("\n");
    return ne;
}

/* the stream: n-1 sparse blocks, then a last block of k AC halfwords at run r; an odd count gets one FE00h */
static int stream(int n, int k, int r) {
    uint16_t* hw = (uint16_t*)in;
    int h = 0;
    for (int b = 0; b < n - 1; b++) { hw[h++] = (1 << 10) | (0x20 + b * 5); hw[h++] = 0xFE00; }
    hw[h++] = (1 << 10) | 0x31;
    for (int j = 0; j < k; j++) hw[h++] = (r << 10) | ((j % 5) + 1);
    hw[h++] = 0xFE00;
    if (h & 1) hw[h++] = 0xFE00;
    return h / 2;
}

int main() {
    printf("\nmdec/mdec-phantom\n");
    printf("Mono (8 bpp) commands read by the CPU: words handed out against blocks sent. No assertions - compare against your emulator.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    char name[48];

    printf("L: the last block's AC halfwords k at run r (blocks before it sparse)\n");
    static const int KS[] = { 0, 1, 2, 3, 4, 5, 6, 8, 10, 12, 14 };
    for (int n = 1; n <= 2; n++)
        for (int r = 0; r <= 3; r += 3)
            for (int ki = 0; ki < 11; ki++) {
                const int k = KS[ki];
                if (r == 3 && 4 * k > 62) continue;
                const int w = stream(n, k, r);
                sprintf(name, "N%d k%2d run%d", n, k, r);
                go(w, name, n);
            }

    printf("\nP: the input FIFO primed by a 32-word command first\n");
    for (int p = 0; p < 2; p++)
        for (int m = 0; m < 2; m++) {
            for (int i = 0; i < 32; i++) in[i] = p ? 0x00010001 : 0xFE00FE00;
            go(32, 0, 0);
            const int w = m ? stream(1, 14, 0) : stream(1, 0, 0);
            sprintf(name, "%s, then %s", p ? "0001h x64" : "FE00h x64", m ? "mid N1" : "sparse N1");
            go(w, name, 1);
        }

    printf("\nW: sparse N1 and the command's count past its block (FE00FE00h words)\n");
    for (int x = 0; x <= 3; x++) {
        int w = stream(1, 0, 0);
        for (int i = 0; i < x; i++) in[w++] = 0xFE00FE00;
        sprintf(name, "sparse N1 + %d FE00 words", x);
        go(w, name, 1);
    }

    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-phantom: Done.\n");
    for (;;) VSync(0);
}
