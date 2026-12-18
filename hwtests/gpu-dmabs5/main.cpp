/*
 * gpu/gpu-dmabs5 - the GPU's read FIFO filling and stalling, for gpu-dmabs3/4's overrun (2026-12-18, clock-map).
 *
 * WHY. gpu-dmabs3 / -dmabs4 on the SCPH-1001 and SCPH-7001: a DMA2 download in blocks over 16 words reads a 64-word ring faster than
 * the GPU fills it - stale words in laps of exactly 64, the GPU's read left unfinished (2,560-3,776 words of 4,096). A first offline
 * fit (scratch/clockmap/fifo/sim.js) could not tell the GPU's fill rate from its stall rule with whole-transfer numbers. One block
 * at a time can: what was ready when the block started, and how far the GPU got after it.
 *
 * WHAT IT DOES. 128x64 at (512,300) holds a pattern the CPU wrote (word i = (2i+1) << 16 | 2i). Per case: GP0(C0h) for it, D cycles
 * (Timer 2) after the header's last word ONE DMA2 SyncMode 1 block of B words (CHCR 01000200h) into a buffer, CHCR polled to the end;
 * then GPUSTAT, the CPU reads GPUREAD until bit 27 clears (at most 8,192), and the stored block is checked. Sweep D: B = 128 at D 0,
 * 8 ... 400. Sweep B: D = 3,000 (a full ring) at B 16 ... 256. Each case twice. Recovery after each: GP1(01h), drain, the pattern.
 * A line: D B first-bad bad left stat0 statEnd laps
 *   first-bad: the first stored word not the pattern's (-1 none); bad: how many; left: GPUREAD words read after the DMA (the GPU's
 *   read ends at word 4096 - left); stat0 / statEnd: GPUSTAT >> 24 (hex) just before the DMA and after it; laps: the stored words
 *   that are the pattern's word 64 back.
 * READ IT LIKE THIS. first-bad against D: the ring's fill (a word every P cycles, up to 64). first-bad and left against B: what the GPU
 * does once the reader passes it. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define DPCR 0x1F8010F0u
#define D2_MADR 0x1F8010A0u
#define D2_BCR  0x1F8010A4u
#define D2_CHCR 0x1F8010A8u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() { const uint32_t t0 = now(); while ((read32(GP1) & 0x14000000u) != 0x14000000u && now() - t0 < 2000000u) {} }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }
static uint32_t pat(int i) { return ((uint32_t)(2 * i + 1) << 16) | (uint32_t)(2 * i); }
static uint32_t buf[4096];

static void toBlank() {
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < 20000u) {} }
}
static int drain() {   /* GPUREAD until bit 27 clears; the words read */
    int n = 0;
    while ((read32(GP1) & 0x08000000u) && n < 8192) { (void)read32(GP0); n++; now(); }
    return n;
}
static void writePattern() {   /* the CPU writes 128x64 at (512,300) */
    waitReady();
    write32(GP0, 0xA0000000u); write32(GP0, xy(512, 300)); write32(GP0, xy(128, 64));
    for (int i = 0; i < 4096; i++) write32(GP0, pat(i));
    waitReady();
}
static void recover() {
    write32(D2_CHCR, 0);
    write32(GP1, 0x01000000u);
    drain();
    write32(GP1, 0x04000000u);
    writePattern();
}

static int oneCase(int D, int bs, int* bad, int* left, uint32_t* st0, uint32_t* st1, int* laps) {
    for (int i = 0; i < 4096; i++) buf[i] = 0xDEADBEEFu;
    write32(GP1, 0x04000003u);
    waitReady();
    toBlank();
    write32(D2_MADR, (uint32_t)buf & 0x1FFFFF);
    write32(D2_BCR, (1u << 16) | (uint32_t)bs);
    write32(GP0, 0xC0000000u); write32(GP0, xy(512, 300)); write32(GP0, xy(128, 64));
    const uint32_t t0 = now();
    while (now() - t0 < (uint32_t)D) {}
    *st0 = read32(GP1);
    write32(D2_CHCR, 0x01000200u);
    { const uint32_t t1 = now(); while ((read32(D2_CHCR) & 0x01000000u) && now() - t1 < 200000u) {} }
    *st1 = read32(GP1);
    write32(D2_CHCR, 0);
    *left = drain();
    int fb = -1, nb = 0, lp = 0;
    for (int i = 0; i < bs; i++) if (buf[i] != pat(i)) { if (fb < 0) fb = i; nb++; if (i >= 64 && buf[i] == pat(i - 64)) lp++; }
    *bad = nb; *laps = lp;
    return fb;
}

int main() {
    printf("\ngpu/gpu-dmabs5\n");
    printf("One DMA2 download block of B words D cycles after GP0(C0h) 128x64: D B first-bad bad left stat0 statEnd laps. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u);
    write32(GP0, 0xE6000000u);
    writePattern();
    static const int DS[] = { 0, 8, 16, 24, 32, 40, 48, 64, 80, 96, 128, 160, 192, 256, 320, 400 };
    static const int BS[] = { 16, 24, 32, 48, 64, 80, 96, 128, 160, 192, 256 };
    for (int rep = 0; rep < 2; rep++) {
        for (unsigned i = 0; i < sizeof(DS) / sizeof(DS[0]) + sizeof(BS) / sizeof(BS[0]); i++) {
            const bool sweepD = i < sizeof(DS) / sizeof(DS[0]);
            const int D = sweepD ? DS[i] : 3000, B = sweepD ? 128 : BS[i - sizeof(DS) / sizeof(DS[0])];
            int bad, left, laps; uint32_t s0, s1;
            const int fb = oneCase(D, B, &bad, &left, &s0, &s1, &laps);
            ExitCriticalSection();
            printf("%d %d %d %d %d %02x %02x %d\n", D, B, fb, bad, left, (unsigned)(s0 >> 24), (unsigned)(s1 >> 24), laps);
            EnterCriticalSection();
            recover();
        }
    }
    write32(GP1, 0x04000000u);
    waitReady();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-dmabs5: Done.\n");
    for (;;) VSync(0);
}
