/*
 * gpu/gpu-dma-knee2 - WHEN DOES A GPU DMA BLOCK START IF GP1(04h) = 2 WAS STORED JUST BEFORE IT? gpu-dma-knee's sweep, its timed code
 * the same in both states: GP1(04h) already 2 (PRE) or 0 until the timed store (JUST). (the GPU session, 2026-12-09)
 *
 * WHY. On the SCPH-7001, gpu-dma-knee (2026-11-14 catch-up: GP1(04h) = 2 set once, long before) holds a Timer 2 read 0..15 cycles after
 * CHCR2's store to the 16-word block's end (38 flat, then a cycle an N), and gpu-dma-size grows a cycle a word. But gpu-dma-size1
 * (393171150) and cold-io's io-cold-dmard1 (c1e6bba5b) - GP1(04h) = 2, MADR, BCR, CHCR2 stored in a row, the GPU's DMA direction just set -
 * read a Timer 2 read three nops after CHCR2 NOT held (15, the core 37), the block size costing nothing, while a GPUSTAT read one or two nops
 * after CHCR2 waits (37) and one right after it does not (16). If the GPU raises its DMA request only some cycles after GP1(04h) = 2, the
 * block starts late and reads before it pass: this sweep finds where.
 *
 * WHAT IT DOES. One 16-word block of GP0(00h). Timed: a raw Timer 2 read; GP1(04h) = 2; MADR2; BCR2 (one block of 16); CHCR2 = 01000201h;
 * N single cycles (a jump into a run of nops, N = 0..31); optionally a GPUSTAT read (+S); a raw Timer 2 read; then the poll for CHCR2's
 * busy bit to clear. PRE: GP1(04h) = 2 stored ~300 cycles before (the timed store rewrites the same value); JUST: GP1(04h) = 0 stored ~300
 * cycles before. 64 tries a value of N at spread phases, cached code, interrupts off. Per state and N: the fewest and the mean cycles from
 * the first timer read to the read after N, and to the poll that reads the block done.
 *
 * READ IT LIKE THIS. While the block holds the bus a Timer 2 read waits for its end (gpu-dma-knee's flat), and rises a cycle an N past it. In
 * JUST, a block that starts late leaves the first N rows rising from the start (no hold) until the block catches the read. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-dma-knee2.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR     0x1F8010F0u
#define MADR2    0x1F8010A0u
#define BCR2     0x1F8010A4u
#define CHCR2    0x1F8010A8u
#define GP1      0x1F801814u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitCycles(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static void sled(uint32_t n) {
    __asm__ volatile(
        ".set push\n.set noreorder\n"
        "la $t0, 1f\n"
        "sll $t1, %0, 2\n"
        "subu $t0, $t0, $t1\n"
        "jr $t0\n"
        "nop\n"
        ".rept 32\nnop\n.endr\n"
        "1:\n"
        ".set pop\n"
        :: "r"(n & 31u) : "t0", "t1");
}
static uint32_t nops[16] __attribute__((aligned(16)));
struct Row { uint16_t first, done; bool ok; };
static __attribute__((noinline, noclone)) Row one(uint32_t n, uint32_t stat) {
    write32(CHCR2, 0);
    const uint32_t madr = (uint32_t)nops & 0x1FFFFFu;
    const uint16_t a0 = read16(T2_COUNT);
    write32(GP1, 0x04000002u);
    write32(MADR2, madr);
    write32(BCR2, (1u << 16) | 16u);
    write32(CHCR2, 0x01000201u);
    sled(n);
    if (stat) (void)read32(GP1);
    const uint16_t a1 = read16(T2_COUNT);
    uint16_t a2;
    unsigned turns = 0;
    for (;;) {
        a2 = read16(T2_COUNT);
        if (!(read32(CHCR2) & 0x01000000u)) break;
        if (++turns > 200) break;
    }
    write32(CHCR2, 0);
    Row r; r.first = (uint16_t)(a1 - a0); r.done = (uint16_t)(a2 - a0); r.ok = turns <= 200;
    return r;
}
static uint16_t lo1[4][32], lo2[4][32], lost[4][32];
static uint32_t sum1[4][32], sum2[4][32], cnt[4][32];
static const char* const NM[4] = { "PRE", "JUST", "PRE+S", "JUST+S" };
int main() {
    initVideo(320, 240);
    printf("\ngpu/gpu-dma-knee2\n");
    printf("A 16-word GPU DMA block, GP1(04h)=2 stored just before it (JUST) or long before (PRE); N cycles after CHCR2 [a GPUSTAT read] a timer read. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    for (int i = 0; i < 16; i++) nops[i] = 0;
    write32(DPCR, read32(DPCR) | 0x800u);
    write32(GP1, 0x04000002u);
    one(0, 0); one(31, 1);   /* cache it */
    for (int i = 0; i < 64 * 32 * 4; i++) {
        const uint32_t n = (uint32_t)(i & 31), m = (uint32_t)((i >> 5) & 3), k = (uint32_t)(i >> 7);
        write32(GP1, (m & 1) ? 0x04000000u : 0x04000002u);   /* JUST: the GPU's DMA direction off until the timed store */
        waitCycles(300 + (k * 37 % 256));
        sled(k * 11u);
        const Row r = one(n, m >> 1);
        if (!r.ok) { lost[m][n]++; continue; }
        cnt[m][n]++; sum1[m][n] += r.first; sum2[m][n] += r.done;
        if (!lo1[m][n] || r.first < lo1[m][n]) lo1[m][n] = r.first;
        if (!lo2[m][n] || r.done < lo2[m][n]) lo2[m][n] = r.done;
    }
    write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int m = 0; m < 4; m++) {
        printf("%s\n N   tries   read after N: fewest  mean    done: fewest  mean   lost\n", NM[m]);
        for (int n = 0; n < 32; n++) {
            const unsigned m1 = cnt[m][n] ? (unsigned)(sum1[m][n] * 10 / cnt[m][n]) : 0, mm = cnt[m][n] ? (unsigned)(sum2[m][n] * 10 / cnt[m][n]) : 0;
            printf("%2d   %5u                %5u  %3u.%u          %5u  %3u.%u  %4u\n", n, (unsigned)cnt[m][n], (unsigned)lo1[m][n], m1 / 10, m1 % 10,
                   (unsigned)lo2[m][n], mm / 10, mm % 10, (unsigned)lost[m][n]);
        }
    }
    printf("\ngpu/gpu-dma-knee2: Done.\n");
    for (;;) {}   /* park after Done. */
}
