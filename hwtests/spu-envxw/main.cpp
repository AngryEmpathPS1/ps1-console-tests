/*
 * spu/spu-envxw - TWO QUESTIONS ON ENVX (1F801C0Ch + N * 10h): A WRITTEN LEVEL'S FIRST READ-BACK, AND A SLOW LINEAR FALL PAST ZERO (2026-12-24, the spu-fuzz session)
 *
 * WHY. The read-through of the SPU (experiments/readthrough/Q.md, Q3 and Q4) found two rules in this core that no console row covers.
 *   Q3: a read of ENVX shows the level of the sample before for the first 220 + 24 N cycles of a sample (SPU_ENVX_SHOW, measured on the envelope's own steps). The core holds a level the CPU
 *       just WROTE back the same way; spu-curvol wrote only on voice 1, 300 cycles in, past that window.
 *   Q4: a linear sustain fall that passes zero stays a little below it (FFFxh) until the envelope's next step here; beetle clamps at the step, psx-spx takes MAX(level, 0).
 *
 * WHAT. A held voice (sustain rate 7Fh) at 7FFFh, spu-curvol's.
 *   W n t : r / c    voice n (1, 12, 20), 2000h written t cycles into a sample (40 .. 700): the read straight behind it, and how many cycles after the write a read first showed 2000h (a read
 *                    every ~40 cycles; -1: not in 1,600)
 *   F s l : ...      voice 1, a linear sustain decrease of 8 a step at shift s (14: a step every 8 samples, 17: every 64) from level l (0024h, 000Ch: neither lands on zero), ENVX once a sample
 *                    (s 14, 64 reads) or every 8th (s 17, 48 reads)
 * No assertions. PREDICTED (this core, written before a console runs it): hwtests/spu-envxw/FORECAST.md. THE RULE: run here first: `node hwtests/run.js spu-envxw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define DPCR 0x1F8010F0u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }
static uint16_t r16(uint32_t o) { return read16(SPU(o)); }
static void w16(uint32_t o, uint16_t v) { write16(SPU(o), v); }

static uint16_t cnt;
static void spuMode(int m) {
    cnt = (uint16_t)((cnt & ~0x30) | (m << 4));
    w16(0x1AA, cnt);
    for (int i = 0; i < 100000 && (r16(0x1AE) & 0x3F) != (cnt & 0x3F); i++) {}
}
/* DMA4 between RAM and sound RAM, `words` words in 16-word blocks; an upload settled 100,000 cycles (spu-dma). */
static void spuDma(uint32_t spuAddr, uint32_t* ram, int words, bool toSpu) {
    spuMode(0);
    w16(0x1A6, (uint16_t)(spuAddr / 8));
    spuMode(toSpu ? 2 : 3);
    write32(0x1F8010C0, (uint32_t)ram & 0x1FFFFF);
    write32(0x1F8010C4, ((uint32_t)(words / 16) << 16) | 16);
    write32(0x1F8010C8, toSpu ? 0x01000201u : 0x01000200u);
    for (int i = 0; i < 4000000 && (read32(0x1F8010C8) & 0x01000000); i++) {}
    if (toSpu) idle(100000);
    spuMode(0);
}
/* SPUSTAT bit 11 becoming `want`: returns the time it was seen. */
static uint32_t edge(int want) {
    const uint16_t w = want ? 0x0800 : 0;
    while ((r16(0x1AE) & 0x0800) == w) now();
    while ((r16(0x1AE) & 0x0800) != w) now();
    return now();
}
/* A sample is 768 cycles (33.8688 MHz / 44.1 kHz, one crystal). SPUSTAT bit 11 changes only every 256 samples (each half
 * of the capture buffers), so it is an anchor - its falling edge a sample boundary, the capture rings at index 0 - and
 * the samples after it are counted in cycles: `at(t0, n, off)` waits for `off` cycles into sample n after the edge. */
#define SAMPLE 768u
static void at(uint32_t t0, uint32_t n, uint32_t off) { while (now() - t0 < n * SAMPLE + off) {} }

static uint32_t blocks[16] __attribute__((aligned(16)));
static uint16_t ring[512] __attribute__((aligned(16)));

static void allOff() {
    w16(0x188, 0); w16(0x18A, 0);
    w16(0x18C, 0xFFFF); w16(0x18E, 0x00FF);
    idle(100000);
}
static void spuOn(bool irq) {
    cnt = (uint16_t)(0xC000 | (irq ? 0x0040 : 0));
    w16(0x1AA, cnt);
    w16(0x180, 0); w16(0x182, 0);                               /* main volume 0: nothing heard */
    w16(0x184, 0); w16(0x186, 0);
    w16(0x194, 0); w16(0x196, 0); w16(0x198, 0); w16(0x19A, 0); w16(0x190, 0); w16(0x192, 0);
}
/* Voice v set up on the DC block at 44.1 kHz, its volume fixed `vol`, ADSR as given. */
static void voice(int v, uint16_t vol, uint16_t adsrLo, uint16_t adsrHi) {
    const uint32_t b = (uint32_t)v * 16;
    w16(b + 0x0, vol); w16(b + 0x2, vol);
    w16(b + 0x4, 0x1000);
    w16(b + 0x6, 0x1000 / 8);
    w16(b + 0x8, adsrLo); w16(b + 0xA, adsrHi);
}
static void kon(int v) { w16(0x188, (uint16_t)(1 << v)); }

static void hold(int v, uint16_t adsrHi) { allOff(); spuOn(false); voice(v, 0x3FFF, 0x000F, adsrHi); if (v < 16) w16(0x188, (uint16_t)(1u << v)); else w16(0x18A, (uint16_t)(1u << (v - 16))); idle(600 * SAMPLE); }

int main() {
    printf("\nspu/spu-envxw\n");
    printf("W voice offset : the read behind the write / cycles until 2000h shows; F shift level : ENVX a sample (17: every 8th). Hex levels. No assertions.\n");
    EnterCriticalSection();
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);
    write32(0x1F801014, 0x220931E1);
    w16(0x1AC, 0x0004);                                         /* SPUSTAT bit 11 needs 1F801DACh bit 2 or 3 */
    uint8_t* bb = (uint8_t*)blocks;
    for (int i = 0; i < 64; i++) bb[i] = 0;
    bb[1] = 0x07;                                               /* loop start + repeat on itself */
    for (int i = 2; i < 16; i++) bb[i] = 0x44;                  /* 4000h every sample */
    allOff(); spuOn(false);
    spuDma(0x1000, blocks, 16, true);
    static const int V[3] = { 1, 12, 20 }, T[8] = { 40, 100, 200, 300, 400, 500, 600, 700 };
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < 3; i++) for (int j = 0; j < 8; j++) {
            const uint32_t reg = 0x00C + V[i] * 0x10;
            hold(V[i], 0x1FC0);
            const uint32_t t0 = edge(0);
            at(t0, 48, T[j]);
            w16(reg, 0x2000);
            const uint16_t r = r16(reg); const uint32_t tw = now(); int32_t shown = r == 0x2000 ? 0 : -1;
            while (shown < 0 && now() - tw < 1600) { if (r16(reg) == 0x2000) shown = (int32_t)(now() - tw); }
            if (pass) printf("W %d %d : %04x / %d\n", V[i], T[j], r, (int)shown);
        }
    static const uint16_t A[2] = { 0x4E00, 0x5100 }, L[2] = { 0x0024, 0x000C }; static uint16_t rd[64];
    for (int s = 0; s < 2; s++) for (int l = 0; l < 2; l++) {
        hold(1, A[s]);
        const uint32_t t0 = edge(0); const int n = s ? 48 : 64, step = s ? 8 : 1;
        at(t0, 20, 400);
        w16(0x01C, L[l]);
        for (int i = 0; i < n; i++) { at(t0, 21 + i * step, 400); rd[i] = r16(0x01C); }
        printf("F %d %04x :", s ? 17 : 14, L[l]);
        for (int i = 0; i < n; i++) printf(" %x", rd[i]);
        printf("\n");
    }
    allOff();
    printf("\nspu/spu-envxw: Done.\n");
    return 0;
}
