/*
 * gpu-dma-rdrow1 - where a narrow rectangle's row changes cost a GPU DMA, both ways (2026-12-20, GPU timing 2)
 *
 * WHY. hwtests/dma-rows on five new-GPU consoles: VRAM to RAM by blocks of 8 or 16 words pays ~3-4 cycles for every row change that falls
 * INSIDE a block (8-px rows at 8-word blocks +1,041 over 512 rows, at 16 +1,071; 16-px rows at 16 +430, at 8 +26), and next to nothing
 * for one on a block boundary. Our emulator reads every width at one pace. dma-rows starts every row on a block boundary, so it cannot
 * say whether the cost is the GPU's fill per row, its fetch per block, or the DMA waiting on the next row's first word. Rows of every
 * length from 1 to 24 words, at x offsets that move the VRAM column (odd x splits the words across halfwords), do. RAM to VRAM the same
 * shapes: the upload intake's row-start stall at rows of 3, 5, 6, 7 words, which no test has.
 *
 * WHAT IT DOES. Interrupts off, no disc, display off (GP1(03h) = 1), Timer 2 at the system clock. 256 rows of rw words (W = 2 rw pixels)
 * at (x, 0), by DMA2 SyncMode 1 in blocks of 4, 8 and 16 words, both ways. Each shape four times, timed as dma-rows times it (CHCR's
 * write to a poll with 40 cached nops between reads); the four start their poll 0, 12, 24 and 36 nops after the write, so the poll's
 * period is spread over them. Before a read, the GPU's ready bit and 6,000 cycles; after, what the transfer left, by hand.
 *
 * READ IT LIKE THIS. L kind bs rw x t0 t1 t2 t3 l0 l1 l2 l3 (kind 0 RAM -> VRAM, 1 VRAM -> RAM; t in system clocks, the poll's own
 * delay v (0, 12, 24, 36 nops) included). No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js gpu-dma-rdrow1 --frames=4000 --quiet=3500`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0      0x1F801810u
#define GP1      0x1F801814u
#define I_STAT   0x1F801070u
#define DPCR     0x1F8010F0u
#define DICR     0x1F8010F4u
#define MADR2    0x1F8010A0u
#define BCR2     0x1F8010A4u
#define CHCR2    0x1F8010A8u
#define POLLS    60000
#define ROWS     256u

static uint32_t buf[24 * ROWS + 64] __attribute__((aligned(16)));
static uint32_t lastL;
static int timeouts;

static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }

#define TIMED(name, pre) \
__attribute__((noinline)) static uint32_t name(uint32_t chcr) { \
    uint32_t p = 0; \
    const uint16_t t0 = read16(T2_COUNT); \
    write32(CHCR2, chcr); \
    __asm__ volatile(".rept " #pre "\nnop\n.endr\n"); \
    while ((read32(CHCR2) & 0x01000000u) && p < POLLS) { p++; __asm__ volatile(".rept 40\nnop\n.endr\n"); } \
    const uint16_t t1 = read16(T2_COUNT); \
    return (uint16_t)(t1 - t0); \
}
TIMED(timed0, 0)
TIMED(timed1, 12)
TIMED(timed2, 24)
TIMED(timed3, 36)
static uint32_t (*const timers[4])(uint32_t) = { timed0, timed1, timed2, timed3 };

static uint32_t leftOver(int kind) {
    uint32_t n = 0;
    waitT2(3000);
    if (kind == 0) { while (!(read32(GP1) & (1u << 26)) && n < 8192) { write32(GP0, 0); n++; for (volatile int i = 0; i < 8; i++) {} } }
    else { while ((read32(GP1) & (1u << 27)) && n < 8192) { (void)read32(GP0); n++; } }
    return n;
}

static void gpuReady() {
    for (int i = 0; i < 30000; i++) if ((read32(GP1) & 0x14000000u) == 0x14000000u) return;
    timeouts++; printf("TIMEOUT gpu %x\n", read32(GP1)); write32(GP1, 0x01000000u); write32(GP1, 0x02000000u);
}

static uint32_t one(int kind, uint32_t bs, uint32_t rw, uint32_t x, int v) {
    const uint32_t w = 2 * rw, words = rw * ROWS;
    gpuReady();
    write32(GP1, 0x04000000u | (kind == 0 ? 2u : 3u));
    write32(GP0, kind == 0 ? 0xA0000000u : 0xC0000000u);
    write32(GP0, (0u << 16) | x);
    write32(GP0, (ROWS << 16) | w);
    if (kind == 1) for (int i = 0; i < 40000; i++) if (read32(GP1) & (1u << 27)) break;
    write32(DICR, 0x7F000000u);
    write32(I_STAT, ~8u);
    write32(MADR2, (uint32_t)&buf[0] & 0xFFFFFCu);
    write32(BCR2, ((words / bs) << 16) | bs);
    waitT2(6000);
    const uint32_t t = timers[v](0x01000200u | (kind == 0 ? 1u : 0u));
    lastL = leftOver(kind);
    return t;
}

int main() {
    static const uint32_t rws[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 16, 24 }, sizes[3] = { 4, 8, 16 }, xs[4] = { 0, 1, 8, 16 };
    printf("\ngpu-dma-rdrow1\n");
    printf("L kind bs rw x t0 t1 t2 t3 l0 l1 l2 l3. No assertions.\n\n");
    for (uint32_t i = 0; i < 24 * ROWS + 64; i++) buf[i] = 0x9E3779B9u * (i + 1);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint32_t dp0 = read32(DPCR), di0 = read32(DICR);
    write16(T2_MODE, 0);
    write32(GP1, 0);
    write32(GP1, 0x03000001u);
    write32(DPCR, dp0 | (1u << 11));
    for (int k = 0; k < 2; k++)
        for (int b = 0; b < 3; b++)
            for (int r = 0; r < 12; r++)
                for (int c = 0; c < 4; c++) {
                    const uint32_t bs = sizes[b], rw = rws[r], x = xs[c];
                    uint32_t t[4], l[4];
                    for (int v = 0; v < 4; v++) { t[v] = one(k, bs, rw, x, v); l[v] = lastL; }
                    printf("L %d %u %u %u %u %u %u %u %u %u %u %u\n", k, bs, rw, x, t[0], t[1], t[2], t[3], l[0], l[1], l[2], l[3]);
                }
    write32(GP1, 0x04000000u);
    write32(DPCR, dp0);
    write32(DICR, di0 & 0x00FFFFFFu);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\n%d timeouts\ngpu-dma-rdrow1: Done.\n", timeouts);
    for (;;) VSync(0);
}
