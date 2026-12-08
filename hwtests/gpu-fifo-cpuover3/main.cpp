/*
 * gpu/gpu-fifo-cpuover3 - while a RECTANGLE draws, how many words of the poly-line behind it has the GPU taken off its FIFO, so that CPU
 * words past the FIFO's room write over the rest? (the GPU session, 2026-12-08; the SCPH-7001 scoreboard r3 on v0.377.415, case 900011-18)
 *
 * WHY. gpu-fifo-cpuover / -cpuover2 (six consoles each, every row as forecast): behind a slow POLYGON a poly-line and K CPU vertex words
 * lose the line from 17 words - this core's model. r3 900011-18 (a textured rectangle 64h and a semi poly-line in one DMA block, then 16
 * CPU words) draws the line ON through the CPU's words; experiments/gpureach/pline18 (17 variants of it on the 7001, modelscore try) has
 * the console keeping 12 CPU words behind the line where this core overruns at 12, and a knob core (scratch/_mkpl18.js) that lets the line
 * take its command and N vertex words while a rectangle draws, the rest waiting in the ring, brings its VRAM from 7267 words off to 630
 * (N 2) / 658 (N 1). The fuzz host runs each case twice into the same VRAM, so its dumps cannot pin N. This does, one run a row.
 *
 * WHAT IT DOES. gpu-a0-lose5's frame (the drawing area (0,256)-(127,319), offset (0,256), the area filled with 2108h). Per row: a time
 * holder over the whole area in the fill's own colour (it changes no pixel), then an opaque white poly-line 48h (2,2) (2,60) (4,2) and its
 * terminator 55555555h, then K vertex words V(i) = (8 + 4i, 60 or 2, alternately), K 0-24, all stored by the CPU unless said:
 *   m 0  the holder a raw-textured rectangle 65h 128 x 64 (its CLUT, at (0,480), all 2108h)
 *   m 1  the holder a flat rectangle 60h 128 x 64
 *   m 2  m 0's rectangle and the line one DMA2 block (SyncMode 1, 9 words), then the K words by the CPU (900011-18's order)
 *   m 3  the holder a slow flat quad 28h (gpu-fifo-cpuover's): the control
 *   R m K t n h stuck   t the line's and K words' stores in Timer 2 ticks (system clock); n the area's halfwords not 2108h; h an FNV-1a
 *                       hash of the area's 4096 words (it tells which segments were drawn); stuck = GPUSTAT bit 26 clear 20,000 cycles on.
 * Two passes, the display off. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-fifo-cpuover3.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define DPCR  0x1F8010F0u
#define MADR2 0x1F8010A0u
#define BCR2  0x1F8010A4u
#define CHCR2 0x1F8010A8u
static uint32_t buf[16] __attribute__((aligned(16)));

static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }

static void prep() {
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(GP0, 0x02404040u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    write32(GP0, 0x02404040u); write32(GP0, 480u << 16); write32(GP0, (1u << 16) | 16u);   /* the rectangle's CLUT: 16 x 2108h */
    gpuIdle();
}
static void finish(uint32_t *n, uint32_t *h, int *stuck) {
    waitT2(20000);
    *stuck = (read32(GP1) & 0x04000000u) ? 0 : 1;
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    waitT2(2000);
    gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t c = 0, f = 2166136261u;
    for (int j = 0; j < 64 * 64; j++) {
        const uint32_t v = read32(GP0);
        if ((v & 0xFFFF) != 0x2108u) c++;
        if ((v >> 16) != 0x2108u) c++;
        f = (f ^ v) * 16777619u;
    }
    *n = c; *h = f;
}
static uint32_t V[24];
static const uint32_t TRECT[4] = { 0x65404040u, 0x00000000u, 0x78000000u, (64u << 16) | 128u };   /* raw, CLUT (0,480), 128 x 64 */
static const uint32_t FRECT[3] = { 0x60404040u, 0x00000000u, (64u << 16) | 128u };
static const uint32_t LINE[5] = { 0x48FFFFFFu, (2u << 16) | 2u, (60u << 16) | 2u, (2u << 16) | 4u, 0x55555555u };
static uint32_t __attribute__((noinline)) row(int m, int k) {
    if (m == 2) {
        int at = 0;
        for (int i = 0; i < 4; i++) buf[at++] = TRECT[i];
        for (int i = 0; i < 5; i++) buf[at++] = LINE[i];
        write32(GP1, 0x04000002u); write32(MADR2, (uint32_t)buf & 0xFFFFFCu); write32(BCR2, (1u << 16) | (uint32_t)at);
        const uint16_t t0 = read16(T2_COUNT);
        write32(CHCR2, 0x01000201u);
        for (int i = 0; i < k; i++) write32(GP0, V[i]);
        const uint16_t t1 = read16(T2_COUNT);
        for (int i = 0; i < 200000 && (read32(CHCR2) & 0x01000000u); i++) {}
        if (read32(CHCR2) & 0x01000000u) write32(CHCR2, 0);
        write32(GP1, 0x04000000u);
        return (uint16_t)(t1 - t0);
    }
    if (m == 0) { for (int i = 0; i < 4; i++) write32(GP0, TRECT[i]); }
    else if (m == 1) { for (int i = 0; i < 3; i++) write32(GP0, FRECT[i]); }
    else { write32(GP0, 0x28404040u); write32(GP0, 0x00000000u); write32(GP0, 0x0000007Fu); write32(GP0, 0x003F0000u); write32(GP0, 0x003F007Fu); }
    const uint16_t t0 = read16(T2_COUNT);
    for (int i = 0; i < 5; i++) write32(GP0, LINE[i]);
    for (int i = 0; i < k; i++) write32(GP0, V[i]);
    return (uint16_t)(read16(T2_COUNT) - t0);
}

int main() {
    printf("\ngpu/gpu-fifo-cpuover3\n");
    printf("R m K t n h stuck: a holder in the fill's colour (m 0 raw-textured rectangle 65h, 1 flat rectangle 60h, 2 m 0 and the line one\n");
    printf("DMA2 block, 3 the slow quad 28h), an opaque white poly-line (2,2) (2,60) (4,2) 55555555h, then K vertex words by the CPU;\n");
    printf("t Timer 2 ticks of the stores, n the area's halfwords not the fill, h the area's FNV-1a, stuck = bit 26 clear 20,000 cycles on.\n");
    printf("No assertions.\n\n");
    for (int i = 0; i < 24; i++) V[i] = ((uint32_t)((i & 1) ? 2 : 60) << 16) | (uint32_t)(8 + 4 * i);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(GP1, 0x03000001u);
    write32(DPCR, read32(DPCR) | 0x00000800u);
    uint32_t n, h; int stuck;
    for (int pass = 0; pass < 2; pass++)
        for (int m = 0; m < 4; m++) for (int k = 0; k <= 24; k++) {
            prep();
            const uint32_t t = row(m, k);
            finish(&n, &h, &stuck);
            printf("R %d %d %u %u %08x %d\n", m, k, (unsigned)t, (unsigned)n, (unsigned)h, stuck);
        }
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-fifo-cpuover3: Done.\n");
    for (;;) VSync(0);
}
