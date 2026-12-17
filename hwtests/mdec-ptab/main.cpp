/*
 * mdec/mdec-ptab - the MDEC's quant and scale tables AS A PROGRAM FINDS THEM: no table is loaded here, so every decode reads
 * whatever the MDEC already holds (2026-12-17, clock-map; main's ask).
 *
 * WHY. dma1-drq and its kin decode six DC-only 15-bit blocks without loading a table. Every console's first output word is 7db27db2
 * (5501-u2, PSone, 1001, 7001 alike); this core's 42104210 is the grey of zero tables (land_resetq's power-on MDEC). The BIOS boot
 * never writes the MDEC (the core's boot, three BIOSes, 900 frames) and the runner only resets it. So the consoles' tables are their
 * power-on contents, or a table some earlier program loaded. Run first after a power cycle, then warm, then after a program that
 * loads tables (mdec-pad), this says which - and reads the tables out.
 *
 * WHAT IT DOES. Interrupts off, DPCR DMA0 / DMA1 on, MDEC1 80000000h (reset), 40 cycles, MDEC1 60000000h. Every decode is written by
 * the CPU to MDEC0 and read back by the CPU from MDEC0 (status bit 31 polled, bounded), so DMA1's scatter plays no part.
 *   C  dma1-drq's macroblock exactly: 15 bpp, six blocks FE000400h | b x 16 (q 1, DC 0, 16 .. 80, end code). 128 words: the first 16
 *      and a checksum.
 *   D  mono 8 bpp unsigned, DC-only blocks, q 1, DC 1, 2, 8, 64, 256, -64: the block's 16 words (qY[0] and scale row 0).
 *   A  mono 8 bpp unsigned, q 4, DC 0, then ONE AC of level 16 at zigzag position k = 1..63 (run k - 1), end code: 16 words each.
 *      A coefficient alone gives one basis image scaled by its quant entry: k's quant from its size, the scale table from its shape.
 *   Z  the same with a level 0 AC (control: no AC at all).
 *
 * READ IT LIKE THIS. Zero tables read 80808080h everywhere (unsigned 128) in D, A and Z, and 42104210h in C. Anything else is a
 * table the MDEC kept. Compare the cold run with the warm one and with the run after mdec-pad (its tables: quant 10h everywhere).
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-ptab`.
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
static uint32_t out[128];
static int timeouts = 0;

static void resetMdec() {
    write32(CHCR0, 0); write32(CHCR1, 0);
    write32(MDEC1, 0x80000000u);
    waitCycles(40);
    write32(MDEC1, 0x60000000u);
    waitCycles(40);
}

/* send n halfwords (padded with FE00h to whole words) as one decode of the given depth; read `want` words back by the CPU */
static void decode(uint32_t depth, int n, int want) {
    while (n & 1) in[n++] = 0xFE00;
    const int words = n / 2;
    write32(MDEC0, (1u << 29) | (depth << 27) | (uint32_t)words);
    for (int i = 0; i < words; i++) write32(MDEC0, (uint32_t)in[2 * i] | ((uint32_t)in[2 * i + 1] << 16));
    for (int i = 0; i < want; i++) {
        const uint32_t t0 = now();
        while ((read32(MDEC1) & 0x80000000u) && now() - t0 < 200000) {}
        if (read32(MDEC1) & 0x80000000u) { timeouts++; out[i] = 0xDEADDEADu; continue; }
        out[i] = read32(MDEC0);
    }
}

static void line16(const char* tag, int v) {
    printf("%s %d", tag, v);
    for (int i = 0; i < 16; i++) printf(" %08x", (unsigned)out[i]);
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-ptab\n");
    printf("The MDEC's tables as found: no table loaded. Zero tables read 80808080 (D, A, Z) and 42104210 (C).\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint32_t dp0 = read32(DPCR);
    write16(T2_MODE, 0);
    write32(DPCR, dp0 | 0x88u);
    lastT = read16(T2_COUNT);

    resetMdec();
    /* C: dma1-drq's macroblock */
    { int n = 0; for (int b = 0; b < 6; b++) { in[n++] = (uint16_t)(0x0400 | (b * 16)); in[n++] = 0xFE00; }
      /* dma1-drq writes the six words FE000400h | b*16: low halfword 0400h | b*16 first, then FE00h */
      decode(3, n, 128);
      uint32_t sum = 0; for (int i = 0; i < 128; i++) sum = sum * 31u + out[i];
      line16("C 15bpp first16", 0); printf("C sum %08x\n", (unsigned)sum); }
    /* D: mono DC-only */
    { static const int16_t dcs[6] = { 1, 2, 8, 64, 256, -64 };
      for (int j = 0; j < 6; j++) { resetMdec(); int n = 0; in[n++] = (uint16_t)((1u << 10) | ((uint16_t)dcs[j] & 0x3FF)); in[n++] = 0xFE00; decode(1, n, 16); line16("D dc", dcs[j]); } }
    /* Z: no AC */
    { resetMdec(); int n = 0; in[n++] = (uint16_t)(4u << 10); in[n++] = 0xFE00; decode(1, n, 16); line16("Z", 0); }
    /* A: one AC at zigzag k */
    for (int k = 1; k < 64; k++) {
        resetMdec(); int n = 0;
        in[n++] = (uint16_t)(4u << 10);                         /* q 4, DC 0 */
        in[n++] = (uint16_t)(((k - 1) << 10) | 16u);            /* run k - 1, level 16 */
        in[n++] = 0xFE00;
        decode(1, n, 16); line16("A k", k);
    }
    write32(DPCR, dp0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ntimeouts %d\n\nmdec/mdec-ptab: Done.\n", timeouts);
    for (;;) VSync(0);
    return 0;
}
