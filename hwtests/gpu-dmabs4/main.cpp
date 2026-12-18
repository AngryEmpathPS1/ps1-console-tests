/*
 * gpu/gpu-dmabs4 - gpu-dmabs3's big-block download, with what it stored: which pixels the wrong words hold, and where the GPU's
 * read is left (2026-12-18, clock-map).
 *
 * WHY. gpu-dmabs3 on the SCPH-1001 and SCPH-7001: a 128x64 DMA2 download in 32-, 64- or 128-word blocks ends with GPUSTAT bit 27
 * still set, 2,560-3,712 words still readable from GPUREAD, and ~4,000 of the 4,096 stored words not the pattern from word 67-95
 * on; an upload after it hangs unless GPUREAD is drained or GP1(01h) sent. To model it the wrong words' values are wanted.
 *
 * WHAT IT DOES. gpu-dmabs3's setup (the pattern: word i = (2i+1) << 16 | 2i, so a word names its own pixels) and download, in
 * blocks of B = 32, 64 and 128 words, twice each. Then lines of the stored words as hex, 8 a line, from 8 before the first wrong
 * one for 96 words; the stored words' last 16; and the first 16 words still readable from GPUREAD, and how many there were.
 * READ IT LIKE THIS. A stored word 2i+1:2i is pixel pair i (the GPU's read had reached it); anything else is what the DMA read
 * from an empty FIFO. No assertions - raw hex by design.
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
static uint32_t buf[4096], up[4096];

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

struct Row;
static struct Row dump(int bs, uint32_t* tail, int* nt);
struct Row { uint32_t down, statEnd; int left; int bad, firstBad; uint32_t statDrain, upT, passed, statUp; bool hung; };

static Row one(int bs, char way) {
    Row r = {};
    for (int i = 0; i < 4096; i++) buf[i] = 0xDEADBEEFu;
    write32(GP1, 0x04000003u);
    waitReady();
    toBlank();
    const uint32_t t0 = now();
    write32(GP0, 0xC0000000u); write32(GP0, xy(512, 300)); write32(GP0, xy(128, 64));
    while (!(read32(GP1) & 0x08000000u) && now() - t0 < 2000000u) {}
    write32(D2_MADR, (uint32_t)buf & 0x1FFFFF);
    write32(D2_BCR, ((uint32_t)(4096 / bs) << 16) | (uint32_t)bs);
    write32(D2_CHCR, 0x01000200u);
    while ((read32(D2_CHCR) & 0x01000000u) && now() - t0 < 2000000u) {}
    r.down = now() - t0;
    r.statEnd = read32(GP1);
    write32(D2_CHCR, 0);
    r.left = -1;
    if (way == 'd') r.left = drain();
    if (way == 'r') write32(GP1, 0x01000000u);
    r.statDrain = read32(GP1);
    r.firstBad = -1;
    for (int i = 0; i < 4096; i++) if (buf[i] != pat(i)) { if (r.firstBad < 0) r.firstBad = i; r.bad++; }
    /* the upload */
    write32(GP1, 0x04000002u);
    const uint32_t t1 = now();
    write32(GP0, 0xA0000000u); write32(GP0, xy(512, 300)); write32(GP0, xy(128, 64));
    write32(D2_MADR, (uint32_t)up & 0x1FFFFF);
    write32(D2_BCR, (256u << 16) | 16u);
    write32(D2_CHCR, 0x01000201u);
    while ((read32(D2_CHCR) & 0x01000000u) && now() - t1 < 400000u) {}
    r.upT = now() - t1;
    r.hung = (read32(D2_CHCR) & 0x01000000u) != 0;
    r.passed = ((read32(D2_MADR) & 0x1FFFFF) - ((uint32_t)up & 0x1FFFFF)) / 4;
    r.statUp = read32(GP1);
    recover();
    return r;
}

static Row dump(int bs, uint32_t* tail, int* nt) {
    Row r = {};
    for (int i = 0; i < 4096; i++) buf[i] = 0xDEADBEEFu;
    write32(GP1, 0x04000003u);
    waitReady();
    toBlank();
    const uint32_t t0 = now();
    write32(GP0, 0xC0000000u); write32(GP0, xy(512, 300)); write32(GP0, xy(128, 64));
    while (!(read32(GP1) & 0x08000000u) && now() - t0 < 2000000u) {}
    write32(D2_MADR, (uint32_t)buf & 0x1FFFFF);
    write32(D2_BCR, ((uint32_t)(4096 / bs) << 16) | (uint32_t)bs);
    write32(D2_CHCR, 0x01000200u);
    while ((read32(D2_CHCR) & 0x01000000u) && now() - t0 < 2000000u) {}
    write32(D2_CHCR, 0);
    int n = 0;
    while ((read32(GP1) & 0x08000000u) && n < 8192) { const uint32_t v = read32(GP0); if (n < 16) tail[n] = v; n++; now(); }
    *nt = n;
    r.firstBad = -1;
    for (int i = 0; i < 4096; i++) if (buf[i] != pat(i)) { if (r.firstBad < 0) r.firstBad = i; r.bad++; }
    return r;
}
int main() {
    printf("\ngpu/gpu-dmabs4\n");
    printf("A 128x64 DMA2 download in B-word blocks: the stored words (S, from 8 before the first wrong one; E the last 16) and\n");
    printf("GPUREAD's leftover (R, the first 16). Word i of the pattern = (2i+1):2i. Raw hex by design. No assertions.\n\n");
    for (int i = 0; i < 4096; i++) up[i] = pat(i);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00000800u);
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u);
    write32(GP0, 0xE6000000u);
    writePattern();
    static const int BS[4] = { 16, 32, 64, 128 };
    static uint32_t tail[16]; int nt;
    for (int rep = 0; rep < 2; rep++)
        for (int i = 1; i < 4; i++) {
                const Row r = dump(BS[i], tail, &nt);
                ExitCriticalSection();
                printf("B %d first-bad %d bad %d left %d\n", BS[i], r.firstBad, r.bad, nt);
                const int f0 = r.firstBad < 8 ? 0 : r.firstBad - 8;
                for (int k = f0; k < f0 + 96 && k < 4096; k += 8) { printf("S %4d", k); for (int j = 0; j < 8; j++) printf(" %08x", (unsigned)buf[k + j]); printf("\n"); }
                printf("E 4080"); for (int j = 4080; j < 4096; j++) printf(" %08x", (unsigned)buf[j]); printf("\n");
                printf("R"); for (int j = 0; j < 16; j++) printf(" %08x", (unsigned)tail[j]); printf("\n");
                EnterCriticalSection();
                recover();
        }
    write32(GP1, 0x04000000u);
    waitReady();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-dmabs4: Done.\n");
    for (;;) VSync(0);
}
