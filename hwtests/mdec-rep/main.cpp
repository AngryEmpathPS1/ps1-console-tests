/*
 * mdec/mdec-rep - the same mono decode repeated with no reset between, each repeat's DMA1 output read back: which blocks land.
 *
 * WHY (2026-12-10, the MDEC session; console-fuzzer-3's pair-matrix rounds pm4 / pm5 on the SCPH-7001). A 4 bpp decode of 3 blocks,
 * its command padded to 32 words, run 4 times in a row (control 60000000h, the command, DMA0 one block of 32, DMA1 3 x 8 words to the
 * same place, the channels polled done) leaves blocks 1, 2, 1 of the decode in RAM on the console and 0, 1, 2 on src/psx.js
 * (console-logs/2026-12-10-SCPH-7001-v900035 / -v900039, the verbose readback). 4 repeats with 64 words out match; one command
 * matches. Candidates: the output FIFO's read position slips a block per repeat when DMA1 reads fewer than 32 words (the request's
 * threshold) / the decoder starts a repeat's output before the last repeat's is read / the slip is a fixed property of the 4th.
 * Each repeat to its own place says which.
 *
 * WHAT IT DOES. Tables once; one reset before each row (its 7 deaf cycles waited out). Per row: depth, blocks n, repeats R = 6, and
 * the order (P = pm's: command, DMA0, DMA1; Q = DMA1 armed first). Per repeat: control 60000000h, the command, the channels, a bounded
 * wait for both; the output to out + 64 r. Printed per repeat: END (cycles from the command), the MDEC status, and each 8-word
 * chunk's block number (matched against a clean single decode of the same stream, '?' none, '-' untouched).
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
#define LIMIT     60000u
#define UNTOUCHED 0xA5A5A5A5u

static uint32_t in[64];
static uint32_t out[6 * 64];
static uint32_t ref[64];

static int build(int n) {
    uint16_t* hw = (uint16_t*)in;
    int h = 0;
    for (int b = 0; b < n; b++) { hw[h++] = (1 << 10) | ((b * 37 + 11) & 0xFF); hw[h++] = (0 << 10) | ((b * 13 + 5) & 0x3FF); hw[h++] = 0xFE00; }
    if (h & 1) hw[h++] = 0xFE00;
    int w = h / 2;
    while (w < 32) in[w++] = 0xFE00FE00;
    return w;
}

static uint32_t clk;
static uint16_t last;
static inline uint32_t now() { const uint16_t t = readTimer(2); clk += (uint16_t)(t - last); last = t; return clk; }
static inline void zero() { clk = 0; last = readTimer(2); }

static void resetMdec() {
    mdec_ctrl(1u << 31);
    read32(MDEC_STAT); read32(MDEC_STAT); read32(MDEC_STAT);
    write32(DPCR, read32(DPCR) | 0x88);
}
static void stopAll() {
    write32(DMA0_CHCR, read32(DMA0_CHCR) & ~0x01000000u);
    write32(DMA1_CHCR, read32(DMA1_CHCR) & ~0x01000000u);
}
/* one repeat; returns END or 0 when stuck */
static uint32_t rep(int depth, int w, int ow, uint32_t* dst, bool dma1First) {
    mdec_ctrl(0x60000000u);
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, (1 << 16) | w);
    write32(DMA1_MADR, (uint32_t)dst & 0xFFFFFF);
    write32(DMA1_BCR, ((ow / 8) << 16) | 8);
    if (dma1First) write32(DMA1_CHCR, 0x01000200);
    zero();
    write32(MDEC_CMD, (1u << 29) | (depth << 27) | (w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    if (!dma1First) write32(DMA1_CHCR, 0x01000200);
    for (;;) {
        const uint32_t c = now();
        if (!(read32(DMA0_CHCR) & 0x01000000) && !(read32(DMA1_CHCR) & 0x01000000)) return c ? c : 1;
        if (c > LIMIT) { stopAll(); return 0; }
    }
}
static char ident(const uint32_t* chunk, int nchunks) {
    if (chunk[0] == UNTOUCHED && chunk[7] == UNTOUCHED) return '-';
    for (int k = 0; k < nchunks; k++) {
        bool same = true;
        for (int i = 0; i < 8 && same; i++) same = chunk[i] == ref[k * 8 + i];
        if (same) return (char)('0' + k);
    }
    /* the one-step rounding: off by one in a nibble / byte is still that block */
    for (int k = 0; k < nchunks; k++) {
        int off = 0;
        for (int i = 0; i < 8; i++) if (chunk[i] != ref[k * 8 + i]) off++;
        if (off <= 1) return (char)('a' + k);
    }
    return '?';
}

static void row(int depth, int n, bool dma1First) {
    const int w = build(n), ow = n * (depth ? 16 : 8), nch = ow / 8;
    /* the reference: a clean single decode into ref */
    resetMdec();
    for (int i = 0; i < 64; i++) out[i] = UNTOUCHED;
    if (!rep(depth, w, ow, out, false)) { printf("  ref STUCK st %08x\n", (int)read32(MDEC_STAT)); resetMdec(); return; }
    for (int i = 0; i < ow; i++) ref[i] = out[i];
    resetMdec();
    for (int i = 0; i < 6 * 64; i++) out[i] = UNTOUCHED;
    printf("  %d bpp n%d out%2d %s:", depth ? 8 : 4, n, ow, dma1First ? "Q" : "P");
    for (int r = 0; r < 6; r++) {
        const uint32_t e = rep(depth, w, ow, out + 64 * r, dma1First);
        const uint32_t st = read32(MDEC_STAT);
        printf(" | r%d ", r + 1);
        if (!e) { printf("STUCK st %08x", (int)st); resetMdec(); break; }
        for (int k = 0; k < nch; k++) printf("%c", ident(out + 64 * r + 8 * k, nch));
        printf(" %d %04x", (int)e, (int)(st >> 16));
    }
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-rep\n");
    printf("A mono decode repeated with no reset; per repeat the blocks DMA1 wrote (digits = the decode's block, letters = that block\n");
    printf("within one word, ? unknown, - untouched), END cycles and the MDEC status' top half. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int order = 0; order < 2; order++) {
        for (int n = 1; n <= 6; n++) row(0, n, order);
        for (int n = 1; n <= 3; n++) row(1, n, order);
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-rep: Done.\n");
    for (;;) VSync(0);
}
