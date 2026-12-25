/*
 * gpu/gpu-feed1 - THE SAME PRIMITIVES BY BLOCK, BY LIST AND BY CPU; A SEMI SPRITE WITH ONE ROW LOST FROM THE CACHE; A SPRITE OF SIZE 0
 * (the GPU session, 2026-12-24; from the read-through, experiments/readthrough/J.md 1, 4 and K.md 1-5). Forecast: experiments/gpureach/feed1/FORECAST.md.
 *
 *   B c f   the words of case c sent f: 0 one SyncMode 1 block, 1 one linked-list node, 2 the CPU. Cycles from the first word (the CHCR store) until GPUSTAT bit 26, and a sum of the picture. Cases:
 *           0 small triangle, large one, nop  1 large, small, nop  2 quad, triangle, nop  3 one large triangle, nop  4 semi quad of mode 0, then a textured quad whose page says mode 2
 *           5 triangle, poly-line over it, line  6 triangle, then E5h (offset 100,60)  7 textured quad, small triangle, nop
 *   S s h l a sprite 64 wide, 4-bit, h rows, opaque (s 0, 64h) or semi (s 1, 66h), its texels and CLUT in the caches but for: l 0 nothing, 1 its first row, 2 its last row, 3 everything
 *   Z s p   a sprite of size 0 x 0 (s as above) behind p: 0 a flat 1 x 1 dot, 1 a cold 128 x 128 sprite, 2 the same sprite and a size-0 one before it. Its own cycles alone, the one before it over
 *
 * Four runs a row. The display is off: no scan-out in the way. Times are a polling loop's: a few cycles either way, against differences of thousands. EVERY WAIT IS BOUNDED. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define MADR2 0x1F8010A0u
#define BCR2  0x1F8010A4u
#define CHCR2 0x1F8010A8u
#define DPCR  0x1F8010F0u
#define ND 4
static uint32_t buf[64] __attribute__((aligned(64)));
static uint32_t W[32]; static int N;
static void put(uint32_t v) { W[N++] = v; }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0x7FF) << 16) | (uint32_t)(x & 0x7FF); }
static bool idle() { for (int i = 0; i < 400000; i++) if ((read32(GP1) & 0x14000000u) == 0x14000000u) return true; return false; }
static void cpu(uint32_t v) { for (int i = 0; i < 400000 && !(read32(GP1) & 0x04000000u); i++) {} write32(GP0, v); }

/* the words by one of three ways, then a cached loop on bit 26; Timer 2 counts the system clock, 16 bits: the wait is bounded at 60,000 */
static uint32_t __attribute__((noinline, aligned(64))) sendRun(int f, int n, uint32_t chcr) {
    uint32_t t; const uint32_t* p = W;
    write16(T2_MODE, 0);
    if (f == 2) { for (int i = 0; i < n; i++) write32(GP0, p[i]); } else write32(CHCR2, chcr);
    for (int i = 0; i < 24; i++) __asm__ volatile("nop");
    do { t = read16(T2_COUNT); } while ((read32(GP1) & 0x04000000u) == 0 && t < 60000);
    return t;
}
static uint32_t send(int f) {
    idle();
    if (f == 0) { for (int i = 0; i < N; i++) buf[i] = W[i]; write32(BCR2, (1u << 16) | (uint32_t)N); }
    if (f == 1) { buf[0] = ((uint32_t)N << 24) | 0xFFFFFFu; for (int i = 0; i < N; i++) buf[i + 1] = W[i]; }
    write32(GP1, f == 2 ? 0x04000000u : 0x04000002u); write32(MADR2, (uint32_t)buf & 0xFFFFFFu);
    const uint32_t t = sendRun(f, N, f == 0 ? 0x01000201u : 0x01000401u);
    for (int i = 0; i < 100000 && (read32(CHCR2) & 0x01000000u); i++) {}
    write32(CHCR2, 0); idle(); write32(GP1, 0x04000000u);
    return t;
}
static uint32_t sum(int x, int y, int w, int h) {   /* by the CPU, the GPU idle */
    idle(); write32(GP0, 0xC0000000u); write32(GP0, xy(x, y)); write32(GP0, ((uint32_t)h << 16) | (uint32_t)w); write32(GP1, 0x04000003u);
    for (int i = 0; i < 400000 && !(read32(GP1) & 0x08000000u); i++) {}
    uint32_t s = 0; for (int i = 0; i < w * h / 2; i++) { s = s * 33u + read32(GP0); }
    write32(GP1, 0x04000000u); idle(); return s;
}
static void fill(int x, int y, int w, int h, uint32_t c) { idle(); write32(GP0, 0x02000000u | c); write32(GP0, xy(x, y)); write32(GP0, ((uint32_t)h << 16) | (uint32_t)w); idle(); }
static void tri(uint32_t c, int x, int y, int l) { put(0x20000000u | c); put(xy(x, y)); put(xy(x + l, y)); put(xy(x, y + l)); }
static void quad(uint32_t op, uint32_t c, int x, int y, int w, int h) { put((op << 24) | c); put(xy(x, y)); put(xy(x + w, y)); put(xy(x, y + h)); put(xy(x + w, y + h)); }
static void tq(uint32_t page, int x, int y, int l) {   /* 15-bit texels at (512,0) */
    put(0x2C808080u); put(xy(x, y)); put(0); put(xy(x + l, y)); put((page << 16) | (uint32_t)l); put(xy(x, y + l)); put((uint32_t)l << 8); put(xy(x + l, y + l)); put(((uint32_t)l << 8) | (uint32_t)l);
}
static void mk(int c) {
    N = 0;
    switch (c) {
    case 0: tri(0xFF, 0, 0, 8); tri(0xFF00, 0, 16, 128); put(0); break;
    case 1: tri(0xFF00, 0, 16, 128); tri(0xFF, 0, 0, 8); put(0); break;
    case 2: quad(0x28, 0xFF, 0, 0, 64, 64); tri(0xFF00, 100, 0, 64); put(0); break;
    case 3: tri(0xFF00, 0, 16, 128); put(0); break;
    case 4: quad(0x2A, 0x808080, 0, 0, 64, 64); tq(0x0108u | (2u << 5), 100, 0, 32); break;
    case 5: tri(0xFF, 0, 0, 64); put(0x4800FF00u); put(xy(0, 10)); put(xy(60, 10)); put(xy(60, 40)); put(0x55555555u); put(0x40FFFFFFu); put(xy(0, 100)); put(xy(9, 100)); break;
    case 6: tri(0xFF, 0, 0, 64); put(0xE5000000u | (60u << 11) | 100u); put(0); break;
    default: tq(0x0108u, 0, 0, 64); tri(0xFF, 100, 0, 8); put(0); break;
    }
}
static void state() { cpu(0xE1000400u | 0x08u); cpu(0xE2000000u); cpu(0xE3000000u); cpu(0xE4000000u | (511u << 10) | 1023u); cpu(0xE5000000u); cpu(0xE6000000u); idle(); }
static void b(int c, int f) {
    printf("B c%d f%d ", c, f);
    for (int d = 0; d < ND; d++) { state(); fill(0, 0, 240, 176, 0x404040); cpu(0x01000000u); mk(c); const uint32_t t = send(f); state(); printf(" %u/%08x", (unsigned)t, (unsigned)sum(0, 0, 240, 144)); }
    printf("\n");
}
/* 4-bit texels at page (640,0): index 1 everywhere, 128 x 128; texel u + 64 shares u's cache line, so a row there puts one row out. CLUT (0,480): 1 = a semi white */
#define CLUT (480u << 6)
static void spr(uint32_t op, int x, int y, int u, int v, int w, int h) { idle(); write32(GP0, (op << 24) | 0x808080u); write32(GP0, xy(x, y)); write32(GP0, (CLUT << 16) | ((uint32_t)v << 8) | (uint32_t)u); write32(GP0, ((uint32_t)h << 16) | (uint32_t)w); idle(); }   /* bit 26 is low inside a packet: one wait before it */
static void sprw(uint32_t op, int x, int y, int v, int w, int h) { N = 0; put((op << 24) | 0x808080u); put(xy(x, y)); put((CLUT << 16) | ((uint32_t)v << 8)); put(((uint32_t)h << 16) | (uint32_t)w); }
static void s(int sm, int h, int l) {
    const uint32_t op = sm ? 0x66 : 0x64;
    printf("S s%d h%d l%d ", sm, h, l);
    for (int d = 0; d < ND; d++) {
        state(); fill(0, 0, 240, 176, 0x404040); cpu(0x01000000u); cpu(0xE1000400u | 10u); idle();
        spr(op, 0, 0, 0, 0, 64, h); if (l == 3) { cpu(0x01000000u); idle(); }
        if (l == 1 || l == 2) spr(op, 170, 0, 64, l == 1 ? 0 : h - 1, 64, 1);
        sprw(op, 0, 100, 0, 64, h); printf(" %u", (unsigned)send(1));
    }
    printf("\n");
}
static void z(int sm, int p) {
    const uint32_t op = sm ? 0x66 : 0x64;
    printf("Z s%d p%d ", sm, p);
    for (int d = 0; d < ND; d++) {
        state(); cpu(0x01000000u); cpu(0xE1000400u | 10u); idle();
        if (p == 0) { idle(); write32(GP0, 0x68404040u); write32(GP0, xy(0, 0)); idle(); } else spr(op, 0, 0, 0, 0, 128, 128);
        if (p == 2) { sprw(op, 0, 0, 0, 0, 0); send(1); }
        sprw(op, 0, 0, 0, 0, 0); printf(" %u", (unsigned)send(1));
    }
    printf("\n");
}
int main() {
    printf("\ngpu/gpu-feed1\n");
    printf("B the same words by block, list and CPU; S a sprite with one row lost from the cache; Z a sprite of size 0. No asserts.\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x00000800u);
    write32(GP1, 0x03000001u); write32(GP1, 0x04000000u); state();
    fill(512, 0, 512, 256, 0x808080);                                    /* 15-bit texels: grey, bit 15 clear */
    { idle(); write32(GP0, 0xA0000000u); write32(GP0, xy(640, 0)); write32(GP0, (128u << 16) | 32u); for (int i = 0; i < 32 * 128 / 2; i++) { write32(GP0, 0x11111111u); } idle(); }
    idle(); write32(GP0, 0xA0000000u); write32(GP0, xy(0, 480)); write32(GP0, (1u << 16) | 16u); for (int i = 0; i < 8; i++) write32(GP0, i == 0 ? 0xFFFF0000u : 0xFFFFFFFFu); idle();
    for (int c = 0; c < 8; c++) for (int f = 0; f < 3; f++) b(c, f);
    { static const int H[8] = { 8, 16, 24, 32, 40, 48, 56, 64 }; for (int sm = 1; sm >= 0; sm--) for (int l = 0; l < 4; l++) for (int i = 0; i < 8; i++) s(sm, H[i], l); }
    for (int sm = 0; sm < 2; sm++) for (int p = 0; p < 3; p++) z(sm, p);
    idle(); write32(DPCR, dpcr0); write16(T2_MODE, m2); write32(GP1, 0x03000000u);
    ExitCriticalSection();
    printf("\ngpu/gpu-feed1: Done.\n");
    for (;;) VSync(0);
}
