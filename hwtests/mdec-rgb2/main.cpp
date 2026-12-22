/*
 * mdec/mdec-rgb2 - hwtests/mdec-rgb1 MADE ROBUST (queue session, 2026-12-21). mdec-rgb1's first console run matched the core to the byte on the SCPH-7001 and
 * 7502, and on the 9001 gave the first row alike and garbage after it, 7 timeouts: its drain loop gave up at the first timeout and the next decode read
 * the words the last one left behind. Here the MDEC is RESET and its tables RELOADED before every row, and the words got are counted, so a console
 * that delivers fewer than 192 words says so ("got=<n>") and the next row starts clean.
 *
 * THE MDEC'S YCbCr -> RGB CONVERSION WITH TABLES THIS PROGRAM LOADS (main's order after mutation batch 5: the thin kill mdec-cr-red-coeff, the red
 * coefficient 359/256 taken as 358/256, was seen by the `gpu` gate alone; no MDEC test printed a pixel it could judge: mdec-ptab found the consoles keep
 * tables across resets and every earlier decode read them).
 *
 * WHAT IT DOES. Interrupts off, every wait bounded. Per row: reset; quant table (command 2, both tables, every entry 08h); scale table (command 3:
 * round(32768 * c(u) * cos((2x+1) u pi / 16)), c(0) = 1/sqrt2: 5A82 in row 0, 7D8A 6A6D 471D 18F9 ... in row 1); then one 24 bpp macroblock: Cr block
 * DC = cr, Cb block DC = cb (|cr| <= 90, |cb| <= 71: with Y = 128 the unclamped range, so no byte saturates), the four Y blocks DC 0 (quant scale 1; the
 * DC is multiplied by quant[0] = 8 and the IDCT divides by 8, so a block's every sample is its DC). Reads the 192 output words by the CPU.
 *   "RGB cr=<n> cb=<n> got=<words read of 192>  <w0> .. <w5>"   (24 bpp: R, G, B bytes in memory order; a flat block, so w0..w2 are four pixels)
 * No assertions - compare against your emulator. THE RULE: `node tools/hwrunner.js mdec-rgb2 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR     0x1F8010F0u
#define CHCR0    0x1F801088u
#define CHCR1    0x1F801098u
#define MDEC0    0x1F801820u
#define MDEC1    0x1F801824u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitCycles(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }
static uint32_t out[6];
static int timeouts = 0;

static void resetMdec() {
    write32(CHCR0, 0); write32(CHCR1, 0);
    write32(MDEC1, 0x80000000u);
    waitCycles(40);
    write32(MDEC1, 0x60000000u);
    waitCycles(40);
}

static int cosr(int u, int x) {   /* round(32768 * c(u) * cos((2x+1) u pi / 16)), integer-only: a table of cos(k pi / 16) * 32768 */
    static const int C[17] = { 32768, 32138, 30274, 27246, 23170, 18205, 12540, 6393, 0, -6393, -12540, -18205, -23170, -27246, -30274, -32138, -32768 };
    int k = ((2 * x + 1) * u) % 32;                       /* cos(k pi / 16) has period 32 */
    if (k > 16) k = 32 - k;                               /* cos(-t) = cos t */
    return u == 0 ? 23170 : C[k];
}

static void loadTables() {
    write32(MDEC0, 0x40000001u);                          /* quant tables, luma and chroma */
    for (int i = 0; i < 32; i++) write32(MDEC0, 0x08080808u);
    write32(MDEC0, 0x60000000u);                          /* scale table */
    for (int i = 0; i < 32; i++) {
        const int a = cosr((2 * i) / 8, (2 * i) % 8), b = cosr((2 * i + 1) / 8, (2 * i + 1) % 8);
        write32(MDEC0, (uint32_t)(uint16_t)a | ((uint32_t)(uint16_t)b << 16));
    }
}

int main() {
    printf("\nmdec/mdec-rgb2\n");
    printf("24bpp decode of flat macroblocks with loaded tables, reset and tables before every row: R = Y + 1.402 Cr, B = Y + 1.772 Cb\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint32_t dp0 = read32(DPCR);
    write16(T2_MODE, 0);
    write32(DPCR, dp0 | 0x88u);
    lastT = read16(T2_COUNT);
    static const int cr[14] = { 90, 83, 77, 61, 45, -61, -83, -90, 0, 0, 0, 0, 50, -90 };
    static const int cb[14] = { 0, 0, 0, 0, 0, 0, 0, 0, 71, 60, -45, -71, -70, 33 };
    for (int j = 0; j < 14; j++) {
        resetMdec(); loadTables();
        uint16_t in[14];
        in[0] = (uint16_t)((1u << 10) | ((uint16_t)cr[j] & 0x3FF)); in[1] = 0xFE00;
        in[2] = (uint16_t)((1u << 10) | ((uint16_t)cb[j] & 0x3FF)); in[3] = 0xFE00;
        for (int b = 0; b < 4; b++) { in[4 + 2 * b] = (uint16_t)(1u << 10); in[5 + 2 * b] = 0xFE00; }
        write32(MDEC0, (1u << 29) | (2u << 27) | 6u);
        for (int i = 0; i < 6; i++) write32(MDEC0, (uint32_t)in[2 * i] | ((uint32_t)in[2 * i + 1] << 16));
        int got = 0;
        for (int i = 0; i < 6; i++) out[i] = 0xDEADDEADu;
        for (int i = 0; i < 192; i++) {
            const uint32_t t0 = now();
            while ((read32(MDEC1) & 0x80000000u) && now() - t0 < 200000) {}
            if (read32(MDEC1) & 0x80000000u) { timeouts++; break; }
            const uint32_t w = read32(MDEC0);
            if (i < 6) out[i] = w;
            got++;
        }
        printf("RGB cr=%d cb=%d got=%d  %08x %08x %08x %08x %08x %08x\n", cr[j], cb[j], got, (unsigned)out[0], (unsigned)out[1], (unsigned)out[2], (unsigned)out[3], (unsigned)out[4], (unsigned)out[5]);
    }
    resetMdec();
    write32(DPCR, dp0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ntimeouts %d\n\nmdec/mdec-rgb2: Done.\n", timeouts);
    for (;;) VSync(0);
    return 0;
}
