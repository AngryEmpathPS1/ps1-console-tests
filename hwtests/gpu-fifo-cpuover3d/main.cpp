/*
 * gpu/gpu-fifo-cpuover3d - gpu-fifo-cpuover3's m 0 rows K 13-17 with the area DUMPED (the GPU session, 2026-12-08).
 *
 * WHY. gpu-fifo-cpuover3 on the SCPH-7001: behind a drawing rectangle the line is whole to K 13 (n 103), then n 116 at K 14, 118 at K 15,
 * and from K 16 882 with the line waiting (and a hash that changes with every K). No candidate read order of the ring - one or two of the
 * line's slots written over by whole V words, or the terminator gone and V words read on - gives those (experiments/gpureach/pline18/
 * mkseq.js's 98, drawn in the same frame on the emulator: none has the console's hash, none n 116 or 118). So: the pixels themselves.
 *
 * WHAT IT DOES. gpu-fifo-cpuover3's frame and its m 0 (a raw-textured rectangle 65h 128 x 64 in the fill's colour, then an opaque white
 * poly-line 48h (2,2) (2,60) (4,2) 55555555h and K CPU vertex words V(i) = (8 + 4i, 60 or 2)), K 13, 14, 15, 16, 17, once each:
 *   R K t n h stuck            as gpu-fifo-cpuover3
 *   D K y w0 .. w63            the area's row y (0-63), 64 words (two halfwords each, the left one low) in hex
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-fifo-cpuover3d.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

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
    write32(GP0, 0x02404040u); write32(GP0, 480u << 16); write32(GP0, (1u << 16) | 16u);
    gpuIdle();
}
static uint32_t area[64 * 64];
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
        area[j] = v;
        if ((v & 0xFFFF) != 0x2108u) c++;
        if ((v >> 16) != 0x2108u) c++;
        f = (f ^ v) * 16777619u;
    }
    *n = c; *h = f;
}
static uint32_t V[24];
static const uint32_t TRECT[4] = { 0x65404040u, 0x00000000u, 0x78000000u, (64u << 16) | 128u };
static const uint32_t LINE[5] = { 0x48FFFFFFu, (2u << 16) | 2u, (60u << 16) | 2u, (2u << 16) | 4u, 0x55555555u };
static uint32_t __attribute__((noinline)) row(int k) {
    for (int i = 0; i < 4; i++) write32(GP0, TRECT[i]);
    const uint16_t t0 = read16(T2_COUNT);
    for (int i = 0; i < 5; i++) write32(GP0, LINE[i]);
    for (int i = 0; i < k; i++) write32(GP0, V[i]);
    return (uint16_t)(read16(T2_COUNT) - t0);
}

int main() {
    printf("\ngpu/gpu-fifo-cpuover3d\n");
    printf("R K t n h stuck, then D K y and the area's row y (64 words, hex): gpu-fifo-cpuover3's m 0 at K 13-17. No assertions.\n\n");
    for (int i = 0; i < 24; i++) V[i] = ((uint32_t)((i & 1) ? 2 : 60) << 16) | (uint32_t)(8 + 4 * i);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(GP1, 0x03000001u);
    uint32_t n, h; int stuck;
    for (int k = 13; k <= 17; k++) {
        prep();
        const uint32_t t = row(k);
        finish(&n, &h, &stuck);
        printf("R %d %u %u %08x %d\n", k, (unsigned)t, (unsigned)n, (unsigned)h, stuck);
        for (int y = 0; y < 64; y++) {
            printf("D %d %d", k, y);
            for (int x = 0; x < 64; x++) printf(" %08x", (unsigned)area[y * 64 + x]);
            printf("\n");
        }
    }
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-fifo-cpuover3d: Done.\n");
    for (;;) VSync(0);
}
