/*
 * gpu/gpu-fifo-cpuover2 - the same with the poly-line fed by DMA (r3 900011-18's own order): do CPU stores to GP0 past a full FIFO stall the CPU, or write over the FIFO's ring - and does a poly-line whose
 * terminator they write over draw on? (the GPU session, 2026-12-08; the SCPH-7001 scoreboard r3 on v0.377.415)
 *
 * WHY. r3 900011-18 shrank to one DMA2 block (a textured rectangle 64h, then a flat semi poly-line 4Ah whose terminator 55555555h is
 * the block's last word) and two gouraud quads stored by the CPU right behind (16 words). The console's dump (r3-gpu415
 * shrink-1796723148130) has no quads at all, only poly-line segments wandering over the area: the quads' words read as vertices. This
 * core draws both quads. land_gp0ovr v4 measured the same for a DMA block past 16 words ("a polyline whose terminator's slot is
 * overwritten before the GPU reaches it draws on through the ring", STATUS v0.377.374, KNOWN-OPEN); nothing has measured CPU stores
 * into a full FIFO.
 *
 * gpu-fifo-cpuover (all by the CPU) read as this core on six consoles: the poly-line is LOST from K 13, never drawn on. 900011-18 fed
 * its poly-line and terminator by DMA; m 1 / 2 below do that.
 *
 * WHAT IT DOES. gpu-a0-lose5's frame (the drawing area (0,256)-(127,319), offset (0,256), the area filled with 2108h). Per row, stored by
 * the CPU: a slow opaque flat quad over the whole area in the fill's own colour (it changes no pixel; it holds the GPU about 8,000
 * cycles), then an opaque white flat poly-line 48h: (2,2), (2,60), the terminator 55555555h - then K vertex words V(i) = (6 + 4i,
 * 2 or 60, alternately), K 0-24. Timer 2 (the system clock / 1... read raw) is read before the poly-line's first word and after the
 * last V word: t = the stores' time.
 *   R K  t n stuck   n the area's halfwords not 2108h: the poly-line's first segment alone is 59; every V word the line goes on to
 *                    adds a segment (about 59 more, a zigzag); stuck = GPUSTAT bit 26 clear 20,000 cycles on (a line waiting for
 *                    more vertices).
 * If the CPU stalls at a full FIFO, t grows with K past the FIFO's room and n stays 59; if its stores write over the ring, t stays
 * small and n grows once a V word lands on the terminator's slot. Two passes, the display off.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-fifo-cpuover2.exe --emu`.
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
    gpuIdle();
}
static void finish(uint32_t *n, int *stuck) {
    waitT2(20000);
    *stuck = (read32(GP1) & 0x04000000u) ? 0 : 1;
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    waitT2(2000);
    gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t c = 0;
    for (int j = 0; j < 64 * 64; j++) { const uint32_t v = read32(GP0); if ((v & 0xFFFF) != 0x2108u) c++; if ((v >> 16) != 0x2108u) c++; }
    *n = c;
}
static uint32_t V[24];
static uint32_t __attribute__((noinline)) row(int m, int k) {
    if (m) {   /* m 1: the quad and the poly-line one DMA2 block; m 2: the quad by the CPU, the poly-line one block */
        int at = 0;
        if (m == 1) { buf[at++] = 0x28404040u; buf[at++] = 0; buf[at++] = 0x7Fu; buf[at++] = 0x003F0000u; buf[at++] = 0x003F007Fu; }
        else { write32(GP0, 0x28404040u); write32(GP0, 0x00000000u); write32(GP0, 0x0000007Fu); write32(GP0, 0x003F0000u); write32(GP0, 0x003F007Fu); }
        buf[at++] = 0x48FFFFFFu; buf[at++] = (2u << 16) | 2u; buf[at++] = (60u << 16) | 2u; buf[at++] = 0x55555555u;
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
    /* the slow quad, the fill's colour (40 40 40 -> 2108h), corners (0,0) (127,0) (0,63) (127,63) */
    write32(GP0, 0x28404040u); write32(GP0, 0x00000000u); write32(GP0, 0x0000007Fu); write32(GP0, 0x003F0000u); write32(GP0, 0x003F007Fu);
    const uint16_t t0 = read16(T2_COUNT);
    write32(GP0, 0x48FFFFFFu); write32(GP0, (2u << 16) | 2u); write32(GP0, (60u << 16) | 2u); write32(GP0, 0x55555555u);
    for (int i = 0; i < k; i++) write32(GP0, V[i]);
    return (uint16_t)(read16(T2_COUNT) - t0);
}

int main() {
    printf("\ngpu/gpu-fifo-cpuover2\n");
    printf("R m K t n stuck: m 0 all by the CPU, 1 the quad and the poly-line one DMA block, 2 the quad by the CPU, the poly-line by DMA;\n");
    printf(" a slow quad in the fill's colour, a white poly-line (2,2) (2,60) 55555555h, then K vertex words by the CPU;\n");
    printf("t the stores' Timer 2 ticks (system clock), n the area's halfwords not the fill (59 the first segment alone), stuck = bit 26\n");
    printf("clear 20,000 cycles on. No assertions.\n\n");
    for (int i = 0; i < 24; i++) V[i] = ((uint32_t)((i & 1) ? 2 : 60) << 16) | (uint32_t)(6 + 4 * i);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(GP1, 0x03000001u);
    write32(DPCR, read32(DPCR) | 0x00000800u);
    uint32_t n; int stuck;
    for (int pass = 0; pass < 2; pass++)
        for (int m = 0; m < 3; m++) for (int k = 0; k <= 24; k++) {
            prep();
            const uint32_t t = row(m, k);
            finish(&n, &stuck);
            printf("R %d %d %u %u %d\n", m, k, (unsigned)t, (unsigned)n, stuck);
        }
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-fifo-cpuover2: Done.\n");
    for (;;) VSync(0);
}
