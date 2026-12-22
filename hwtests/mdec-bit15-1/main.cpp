/*
 * mdec/mdec-bit15-1 - MDEC command bit 25 ("set bit 15" of every 15bpp pixel), table-independent (queue session, 2026-12-21; mutation batch 5's
 * mdec-15bpp-bit15-mask, a mutant that sets bit 14 instead and that no gate noticed).
 *
 * mdec-ptab found the consoles keep their tables across resets (a decode gives 7db27db2 where this core, with zero tables, gives 42104210), so the
 * VALUE of an output word is not comparable. The RELATION is: the same six-block 15bpp macroblock (mdec-ptab's C, dma1-drq's) decoded twice in one
 * run, command bit 25 clear then set, read back by the CPU; if bit 25 only sets bit 15 of every pixel, ON == OFF | 80008000h word for word.
 *   BIT15 15bpp  words 128  on==off|8000 N  on==off M  first off= on=       (the 15bpp macroblock, bit 25 clear / set)
 *   BIT15 24bpp  words 192  on==off M                                       (bit 25 is documented for 15bpp only; does it do anything at 24?)
 *   BIT15 8bpp   words 16   on==off M                                       (mono, DC only)
 * READ IT LIKE THIS: 15bpp N = 128 is the documented rule. Any other number is a finding for the model (a table-dependent pixel that already has
 * bit 15? then M counts those). Every wait is bounded; interrupts off. THE RULE: run it here first: `node hwtests/run.js mdec-bit15-1`.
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

static uint16_t in[512] __attribute__((aligned(4)));
static uint32_t out[2][192];
static int timeouts = 0;

static void resetMdec() {
    write32(CHCR0, 0); write32(CHCR1, 0);
    write32(MDEC1, 0x80000000u);
    waitCycles(40);
    write32(MDEC1, 0x60000000u);
    waitCycles(40);
}

static void decode(uint32_t flags, int n, int want, uint32_t* dst) {
    while (n & 1) in[n++] = 0xFE00;
    const int words = n / 2;
    write32(MDEC0, (1u << 29) | flags | (uint32_t)words);
    for (int i = 0; i < words; i++) write32(MDEC0, (uint32_t)in[2 * i] | ((uint32_t)in[2 * i + 1] << 16));
    for (int i = 0; i < want; i++) {
        const uint32_t t0 = now();
        while ((read32(MDEC1) & 0x80000000u) && now() - t0 < 200000) {}
        if (read32(MDEC1) & 0x80000000u) { timeouts++; dst[i] = 0xDEADDEADu; continue; }
        dst[i] = read32(MDEC0);
    }
}

static int mb(int depthBits) {   /* dma1-drq's macroblock: six blocks, q 1, DC 0, 16 .. 80, end code */
    int n = 0; for (int b = 0; b < 6; b++) { in[n++] = (uint16_t)(0x0400 | (b * 16)); in[n++] = 0xFE00; }
    (void)depthBits; return n;
}

static void compare(const char* name, int want) {
    int rel = 0, same = 0;
    for (int i = 0; i < want; i++) {
        if (out[1][i] == (out[0][i] | 0x80008000u)) rel++;
        if (out[1][i] == out[0][i]) same++;
    }
    printf("BIT15 %s  words %d  on==off|8000 %d  on==off %d  first off=%08x on=%08x\n", name, want, rel, same, (unsigned)out[0][0], (unsigned)out[1][0]);
}

int main() {
    printf("\nmdec/mdec-bit15-1\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint32_t dp0 = read32(DPCR);
    write16(T2_MODE, 0);
    write32(DPCR, dp0 | 0x88u);
    lastT = read16(T2_COUNT);

    for (int k = 0; k < 2; k++) { resetMdec(); decode((3u << 27) | (k ? (1u << 25) : 0), mb(3), 128, out[k]); }
    compare("15bpp", 128);
    for (int k = 0; k < 2; k++) { resetMdec(); decode((2u << 27) | (k ? (1u << 25) : 0), mb(2), 192, out[k]); }
    compare("24bpp", 192);
    for (int k = 0; k < 2; k++) { resetMdec(); int n = 0; in[n++] = (uint16_t)((1u << 10) | 8u); in[n++] = 0xFE00; decode((1u << 27) | (k ? (1u << 25) : 0), n, 16, out[k]); }
    compare("8bpp ", 16);

    write32(DPCR, dp0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ntimeouts %d\n\nmdec/mdec-bit15-1: Done.\n", timeouts);
    for (;;) VSync(0);
    return 0;
}
