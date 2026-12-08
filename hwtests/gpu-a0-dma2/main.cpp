/*
 * gpu/gpu-a0-dma2 - does the polygon right behind a GP0(A0h) upload still lose its first parameter when both wait in the FIFO behind a
 * busy GPU? DMA-fed and CPU-fed. (the GPU session, 2026-12-08; the SCPH-7001 scoreboard r3 on v0.377.415)
 *
 * WHY. hwtests/gpu-a0-lose..lose5 and gpu-a0-dma (six consoles alike): a polygon whose command word comes within 3 cycles of an upload's
 * last data word (4 when that word begins a row) loses its first parameter, CPU-fed or DMA-fed - every row of those had the GPU idle when
 * the upload began. Where the GPU is still busy, the upload and the polygon sit in the FIFO and leave it at the GPU's pace, not as they
 * came. Two models: R decides the loss by the words' ARRIVAL (a queued polygon arrived long before the upload was taken: kept); F decides
 * it where the GPU TAKES the words (taken back to back: lost). gpu-a0-dma cannot tell them apart; this can.
 *
 * WHAT IT DOES. gpu-a0-lose5's frame: the fuzz host's drawing state (area (0,256)-(127,319), offset (0,256)), the area filled with 2108h.
 * Per row, a GP0(02h) fill of 128 x f at (0,256) in that same colour (it changes no pixel; it keeps the GPU busy about f x 128 / 8 ... the
 * console's own time), then an upload of 4 x 1 at (100,300) and lose4's flat quad:
 *   D f   the 13 words as ONE DMA2 block (SyncMode 1, GP1(04h) 2)
 *   C f   the same 13 words stored by the CPU (sw to GP0, back to back from C)
 *   N f   as D with one GP0 nop between the upload and the quad (gpu-a0-dma's G 1: kept when idle)
 * f 0 (no fill: the GPU idle, as gpu-a0-dma's G 0), 1, 2, 4, 8, 16, 32, 64. Q q the quad alone (q 1 its first parameter left out). The
 * display off (d 0) then on (d 1), two passes. 20,000 cycles later: stuck = GPUSTAT bit 26 clear; GP1(01h); the area read back.
 *
 * READ IT LIKE THIS. d <row> n stuck: n the area's halfwords not 2108h, the upload's 4 included. 1594 the quad kept its first parameter;
 * 1321 (DMA: a nop after it in the block as its last vertex) or 534 (no word after it) it lost it. No assertions - compare against your
 * emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-a0-dma2.exe --emu`.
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

static const uint32_t QUAD[5] = { 0x283A0785u, 0x0008004Au, 0x00270011u, 0x0027007Bu, 0x001C0030u };   /* lose4's c 0 (900012-53's) */
static const uint32_t UP[5] = { 0xA0000000u, (300u << 16) | 100u, (1u << 16) | 4u, 0x5D5D7C98u, 0x3B1C6226u };   /* 4 x 1 */
static uint32_t buf[16] __attribute__((aligned(16)));

static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void dmaIdle() { for (int i = 0; i < 200000 && (read32(CHCR2) & 0x01000000u); i++) {} if (read32(CHCR2) & 0x01000000u) write32(CHCR2, 0); }

static void display(int on, uint32_t pal) {   /* as gpu-a0-lose5: the fuzz host's display on, or off */
    if (on) {
        write32(GP1, 0x05000000u);
        write32(GP1, 0x06000000u | (0xC60u << 12) | 0x260u);
        write32(GP1, pal ? (0x07000000u | (0x113u << 10) | 0x23u) : (0x07000000u | (0x100u << 10) | 0x10u));
        write32(GP1, 0x08000001u | (pal << 3));
        write32(GP1, 0x03000000u);
    } else {
        write32(GP1, 0x03000001u);
        write32(GP1, 0x08000000u | (pal << 3));
    }
}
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
/* the row's words in buf: the fill (f > 0), the upload, k nops, the quad; returns the count */
static int words(int f, int k) {
    int at = 0;
    if (f) { buf[at++] = 0x02404040u; buf[at++] = 256u << 16; buf[at++] = ((uint32_t)f << 16) | 128u; }
    for (int i = 0; i < 5; i++) buf[at++] = UP[i];
    for (int i = 0; i < k; i++) buf[at++] = 0;
    for (int i = 0; i < 5; i++) buf[at++] = QUAD[i];
    return at;
}
static void row(int t, int f) {
    if (t == 'Q') { write32(GP0, QUAD[0]); for (int i = f ? 2 : 1; i < 5; i++) write32(GP0, QUAD[i]); return; }
    const int n = words(f, t == 'N' ? 1 : 0);
    if (t == 'C') { for (int i = 0; i < n; i++) write32(GP0, buf[i]); return; }
    write32(GP1, 0x04000002u);
    write32(MADR2, (uint32_t)buf & 0xFFFFFCu);
    write32(BCR2, (1u << 16) | (uint32_t)n);
    write32(CHCR2, 0x01000201u);
    dmaIdle();
}

int main() {
    printf("\ngpu/gpu-a0-dma2\n");
    printf("d t f 0 n stuck: a 128 x f fill in the background colour (the GPU busy), then an upload 4 x 1 at (100,300) and lose4's quad:\n");
    printf("t D one DMA2 block, C stored by the CPU, N as D with a GP0 nop before the quad; Q f the quad alone (f 1 its first parameter\n");
    printf("left out). d 0 display off, 1 on. n the area's halfwords not the fill: 1594 the word kept, 1321 / 534 lost. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(DPCR, read32(DPCR) | 0x00000800u);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    static const int F[8] = { 0, 1, 2, 4, 8, 16, 32, 64 };
    static const char T[3] = { 'D', 'C', 'N' };
    uint32_t n; int stuck;
    for (int pass = 0; pass < 2; pass++)
        for (int d = 0; d < 2; d++) {
            display(d, pal);
            for (int t = 0; t < 3; t++) for (int i = 0; i < 8; i++) { prep(); row(T[t], F[i]); finish(&n, &stuck); printf("%d %c %d 0 %u %d\n", d, T[t], F[i], (unsigned)n, stuck); }
            for (int q = 0; q < 2; q++) { prep(); row('Q', q); finish(&n, &stuck); printf("%d Q %d 0 %u %d\n", d, q, (unsigned)n, stuck); }
        }
    display(0, pal);
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-a0-dma2: Done.\n");
    for (;;) VSync(0);
}
