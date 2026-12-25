/*
 * spu/spu-noisegrid - on which samples the noise register moves (spu-fuzz, 2026-12-26)
 *
 * WHY. hwtests/spu-noise printed the register's sign bits: 19 logs fit one rule (experiments/spunoise/onecounter.js) - the register is clocked by the bits of the free counter the envelopes step on, a tick every
 * 2^(14 - shift) samples, 4 + step of every 8 ticks taken - but the bits themselves hang on where the register stood at power-on, so two runs cannot be compared line for line. The samples it moves on can.
 *
 * WHAT IT DOES. Interrupts off, no disc, sound out muted. Voice 1 in noise mode at a held full envelope: its capture ring is the register, sample by sample, and every move changes the value. For each shift 8 to 14
 * and each step: 1,024 samples read a half at a time from the ring's second half on.
 *
 * READ IT LIKE THIS. T shift step : the first twelve samples (0 = ring index 256) whose value differs from the one before, then = the moves in all 1,024. The pattern repeats every 8 ticks, 512 samples at most, so
 * the numbers depend on nothing but the counter's low nine bits: the boot's envelope phase (hwtests/spu-bootprobe reads it). Shift 15 moves on every sample. E shift : the envelope's steps the same way (a linear attack
 * every 64 to 512 samples, a constant for a sample): the noise and the envelopes on one counter, in one run, whatever its phase. Shift 8 step 1 is printed again before and after them. There are no assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js spu-noisegrid --frames=6000 --quiet=3000`.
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

static uint16_t cnt;
static void spuMode(int m) {
    cnt = (uint16_t)((cnt & ~0x30) | (m << 4));
    write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) {}
}
/* DMA4 between RAM and sound RAM, `words` words in 16-word blocks; an upload settled 100,000 cycles (spu-dma). */
static void spuDma(uint32_t spuAddr, uint32_t* ram, int words, bool toSpu) {
    spuMode(0);
    write16(SPU(0x1A6), (uint16_t)(spuAddr / 8));
    spuMode(toSpu ? 2 : 3);
    write32(0x1F8010C0, (uint32_t)ram & 0x1FFFFF);
    write32(0x1F8010C4, ((uint32_t)(words / 16) << 16) | 16);
    write32(0x1F8010C8, toSpu ? 0x01000201u : 0x01000200u);
    for (int i = 0; i < 4000000 && (read32(0x1F8010C8) & 0x01000000); i++) {}
    if (toSpu) idle(100000);
    spuMode(0);
}
/* SPUSTAT bit 11 becoming `want`, bounded: a half is 196,608 cycles. */
static void edge(int want) {
    const uint16_t w = want ? 0x0800 : 0;
    const uint32_t t0 = now();
    while ((read16(SPU(0x1AE)) & 0x0800) == w && now() - t0 < 400000u) {}
    while ((read16(SPU(0x1AE)) & 0x0800) != w && now() - t0 < 800000u) {}
}

static uint32_t dcBlock[16] __attribute__((aligned(16)));
static uint32_t oneShot[16] __attribute__((aligned(16)));
#define HALF 256
#define MAXH 8
static uint16_t cap[HALF * MAXH] __attribute__((aligned(16)));
static uint16_t cap2[HALF * 2] __attribute__((aligned(16)));

static void voice(int n, uint16_t pitch, uint32_t start, uint16_t adsr1, uint16_t adsr2) {
    const uint32_t b = (uint32_t)n * 0x10;
    write16(SPU(b + 0x0), 0); write16(SPU(b + 0x2), 0);          /* volume 0: nothing heard, and the ring is before it */
    write16(SPU(b + 0x4), pitch);
    write16(SPU(b + 0x6), (uint16_t)(start / 8));
    write16(SPU(b + 0x8), adsr1); write16(SPU(b + 0xA), adsr2);
}
static void allOff() {
    write16(SPU(0x188), 0); write16(SPU(0x18A), 0);
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    write16(SPU(0x194), 0); write16(SPU(0x196), 0);              /* NON */
    write16(SPU(0x190), 0); write16(SPU(0x192), 0);              /* PMON */
    write16(SPU(0x198), 0); write16(SPU(0x19A), 0);              /* EON */
    idle(100000);
}
static void setCnt(int shift, int step) {
    cnt = (uint16_t)(0xC000 | (shift << 10) | (step << 8));
    write16(SPU(0x1AA), cnt);
    write16(SPU(0x1AC), 0x0004);                                 /* SPUSTAT bit 11 needs a transfer type (spu-latch) */
}
/* `halves` halves of voice `v`'s ring (1 or 3) running on from the next edge. */
static void capture(int v, uint16_t* to, int halves) {
    const uint32_t ring = v == 3 ? 0x0C00u : 0x0800u;
    for (int h = 0; h < halves; h++) {
        const int second = h & 1;                                /* the half just filled: 0 the second half, 1 the first */
        edge(second);
        spuDma(second ? ring : ring + 0x200, (uint32_t*)(to + h * HALF), HALF / 2, false);
    }
}
static void hexBits(const uint16_t* s, int n) {
    uint32_t w = 0; int k = 0, line = 0;
    for (int i = 0; i < n; i++) {
        w = (w << 1) | ((s[i] & 0x8000) ? 1u : 0u);
        if (++k == 32) { printf("%08x%s", w, ++line % 8 == 0 ? "\n" : " "); k = 0; w = 0; }
    }
    if (line % 8) printf("\n");
}
static int flips(const uint16_t* s, int n) { int f = 0; for (int i = 1; i < n; i++) if (s[i] != s[i - 1]) f++; return f; }
static void range(const uint16_t* s, int n, int* lo, int* hi) {
    *lo = 0x7FFF; *hi = -0x8000;
    for (int i = 0; i < n; i++) { const int v = (int16_t)s[i]; if (v < *lo) *lo = v; if (v > *hi) *hi = v; }
}
#define HOLD_A 0x000F                                            /* the fastest attack, sustain level F */
#define HOLD_S 0x1FC0                                            /* sustain held */
#define SETTLE (64u * 768u)

static void row(int sh, int st) {
    allOff(); setCnt(sh, st);
    voice(1, 0x1000, 0x1000, HOLD_A, HOLD_S);
    write16(SPU(0x194), 0x0002);
    write16(SPU(0x188), 0x0002);
    idle(600u * 768u);                                           /* the whole ring holds this row's noise */
    capture(1, cap, 4);
    printf("T %d %d :", sh, st);
    int n = 0;
    for (int i = 1; i < HALF * 4; i++) if (cap[i] != cap[i - 1]) { if (n < 12) printf(" %d", i); n++; }
    printf(" = %d\n", n);
}

/* The envelope's own steps off the same ring, in the same run: voice 1 on a constant, a linear attack at shift 17 to 20 steps every 64 to 512 samples. */
static void env(uint32_t shift) {
    allOff(); setCnt(8, 1);
    voice(1, 0x1000, 0x1000, (uint16_t)((shift << 10) | 0x000F), HOLD_S);
    write16(SPU(0x188), 0x0002);
    idle(600u * 768u);
    capture(1, cap, 4);
    printf("E %d :", (int)shift);
    int n = 0;
    for (int i = 1; i < HALF * 4; i++) if (cap[i] != cap[i - 1]) { if (n < 12) printf(" %d", i); n++; }
    printf(" = %d\n", n);
}

int main() {
    printf("\nspu/spu-noisegrid\n");
    printf("The samples on which the noise register moves: T shift step : the first twelve, = the moves in 1024. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);                   /* DMA4 on */
    const uint32_t spuDelay = read32(0x1F801014);
    write32(0x1F801014, 0x220931E1);                             /* stable sound RAM reads (spu-dma) */
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);              /* main volume 0 */
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);

    uint8_t* b = (uint8_t*)dcBlock;
    for (int i = 0; i < 64; i++) b[i] = 0;
    b[1] = 0x07;                                                 /* loop start + repeat on itself */
    for (int i = 2; i < 16; i++) b[i] = 0x44;                    /* 4000h every sample */
    uint8_t* e = (uint8_t*)oneShot;
    for (int i = 0; i < 64; i++) e[i] = 0;
    e[1] = 0x01;                                                 /* the end flag, no repeat */
    for (int i = 2; i < 16; i++) e[i] = 0x44;
    allOff(); setCnt(15, 3);
    spuDma(0x1000, dcBlock, 16, true);
    spuDma(0x1100, oneShot, 16, true);

    for (int sh = 8; sh < 16; sh++) for (int st = 0; st < 4; st++) row(sh, st);
    row(8, 1);
    for (uint32_t r = 17; r < 21; r++) env(r);
    row(8, 1);
    allOff();
    write16(T2_MODE, m2);
    write32(0x1F801014, spuDelay);
    ExitCriticalSection();
    printf("\nspu/spu-noisegrid: Done.\n");
    for (;;) VSync(0);
}
