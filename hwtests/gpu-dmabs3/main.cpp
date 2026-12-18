/*
 * gpu/gpu-dmabs3 - what a DMA2 download in big blocks leaves in the GPU, and whether that is what hangs the upload after it
 * (2026-12-18, clock-map, for gpu-dmabs's timeouts).
 *
 * WHY. hwtests/gpu-dmabs (every console that ran it): a 128x64 download in 4-, 8- or 16-word blocks and then an upload both finish;
 * after a download in 32-, 64- or 128-word blocks the upload never does (CHCR bit 24 still set at 40,000,000 cycles), and
 * gpu-dmabs2 showed uploads in every block size finish from a clean GPU. The big-block downloads were also fast (32 words: 6,606
 * cycles, 16: 12,733 on the 1001). The guess: a block over the GPU's read FIFO reads GPUREAD faster than the GPU fills it, so
 * the DMA ends with words still owed by the GPU's read transfer (GPUSTAT bit 27 still set), the words it stored are partly
 * stale, and GP0(A0h) waits behind the unfinished read for ever. Nothing measured that yet.
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock, every transfer in the vertical blanking. 128x64 at (512,300) is first
 * written by the CPU with a pattern (word i = (2i+1) << 16 | 2i). Then, per download block size B (16, 32, 64, 128) and per way
 * W after it:
 *   W=d  drain: GPUREAD read until GPUSTAT bit 27 clears (at most 8,192 reads), then the upload;
 *   W=n  nothing: the upload at once;
 *   W=r  GP1(01h) (reset the command buffer), then the upload.
 * The download: GP0(C0h), bit 27 waited, DMA2 SyncMode 1 (CHCR 01000200h), CHCR polled to bit 24 clear (at most 2,000,000).
 * The upload: 128x64 of the pattern in 16-word blocks (CHCR 01000201h), at most 400,000 cycles. After each case a recovery:
 * CHCR 0, GP1(01h), GPUREAD drained, GP1(04h) 0, and the pattern written again by the CPU.
 * A line: B W down-cycles stat-at-end left bad first-bad stat-after-drain up-cycles|HUNG words-passed stat-at-up-end
 *   stat = GPUSTAT >> 24 in hex (bit 26 ready for a command, 27 VRAM->CPU ready, 28 DMA block ready);
 *   left = words read from GPUREAD before bit 27 cleared (W=d only; -1 otherwise); bad = downloaded words not the pattern.
 *
 * READ IT LIKE THIS. If the guess holds: B 16 left 0 bad 0, every W finishes; B >= 32 left > 0 and bad > 0 at the end, bit 27 set,
 * W=n HUNG, W=d and maybe W=r finishing. Each console against the others and the emulator. No assertions.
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

int main() {
    printf("\ngpu/gpu-dmabs3\n");
    printf("A 128x64 DMA2 download by block size B, then per way W (d drain GPUREAD, n nothing, r GP1(01h)) a 16-word-block upload.\n");
    printf("B W down stat-end left bad first-bad stat-after up|HUNG passed stat-up (stat = GPUSTAT>>24 hex). No assertions.\n\n");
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
    static const char WAYS[3] = { 'd', 'n', 'r' };
    for (int rep = 0; rep < 2; rep++)
        for (int i = 0; i < 4; i++)
            for (int w = 0; w < 3; w++) {
                const Row r = one(BS[i], WAYS[w]);
                ExitCriticalSection();
                if (r.hung) printf("%d %c %u %02x %d %d %d %02x HUNG %u %02x\n", BS[i], WAYS[w], (unsigned)r.down, (unsigned)(r.statEnd >> 24), r.left, r.bad, r.firstBad, (unsigned)(r.statDrain >> 24), (unsigned)r.passed, (unsigned)(r.statUp >> 24));
                else printf("%d %c %u %02x %d %d %d %02x %u %u %02x\n", BS[i], WAYS[w], (unsigned)r.down, (unsigned)(r.statEnd >> 24), r.left, r.bad, r.firstBad, (unsigned)(r.statDrain >> 24), (unsigned)r.upT, (unsigned)r.passed, (unsigned)(r.statUp >> 24));
                EnterCriticalSection();
            }
    write32(GP1, 0x04000000u);
    waitReady();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-dmabs3: Done.\n");
    for (;;) VSync(0);
}
