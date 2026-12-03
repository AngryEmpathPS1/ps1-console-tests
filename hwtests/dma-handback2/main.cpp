/*
 * dma/dma-handback2 - is the DMA block late, or the CHCR store that starts it? The same question as dma-handback with the code BEFORE the store
 * moved (2026-12-03, the dma-bus session; STATUS "hwtests/dma-handback on four consoles").
 *
 * WHY. dma-handback on four consoles: a Timer 2 read 0-2 nops behind the CHCR store goes ahead of a DMA4 block and from 3 nops on it is held,
 * and the block's end reads 2 later than land_sputhru (start 3) has it; DMA2 shows the same 2 against this core's DMA_SM1_GPU_LATENCY. But
 * hwtests/spu-writetime's first turn (on six consoles) reads the block's end where start 3 has it. Two tests, one number apart: either the
 * block's start is later than the core's and something else in spu-writetime makes up for it, or the CHCR store in dma-handback lands later
 * than the core lands it - there it is in a jr's delay slot right behind an on-die read (the t0 read); in spu-writetime it is in write32()
 * (sw; jr ra; nop), several instructions behind any read. Both channels late by the same 2 points at the store.
 *
 * WHAT IT DOES. ONE event a trial, dma-handback's set-up (the SPU asking 1,000 cycles after its mode store, at SPUSTAT bit 11's turn). Six
 * placements of the CHCR store, each its own shot; then n nops (0-14), a nop, three Timer 2 reads:
 *   v0  lhu t0; jr; sw CHCR                         (dma-handback's)
 *   v1  lhu t0; nop; jr; sw CHCR                    v2  lhu t0; nop x2; jr; sw CHCR          v3  lhu t0; nop x4; jr; sw CHCR
 *   v4  lhu t0; nop x4; sw CHCR; jr; nop            (not in a delay slot: n counts from the jr's slot)
 *   v5  lhu t0; nop x4; jal w; nop  ...  w: sw CHCR; jr ra; nop   (write32's shape, as spu-writetime calls it)
 * ch S: DMA4, one block of 4 or 16 words; ch G: DMA2, one block of 16 or 64 words of GP0(00h). Each beside channel N (the start bit clear).
 *   C ch bs v phase     then   n n0 lo hi     (as dma-handback: n0 channel N's A; lo / hi of A over three passes)
 * READING IT (experiments/dmabus/handread.js --kinds=v0,v1,v2,v3,v4,v5): "first", the first n a read is held, against the variant: if the block
 * is late, first moves with the code between the store and the read only (v0-v3 alike); if the store lands late behind an on-die read, v1-v5
 * read first earlier than v0. Every wait is bounded. No assertions. THE RULE: run here first: `node hwtests/run.js dma-handback2`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define DPCR 0x1F8010F0u
#define D2_MADR 0x1F8010A0u
#define D2_BCR  0x1F8010A4u
#define D2_CHCR 0x1F8010A8u
#define D4_MADR 0x1F8010C0u
#define D4_BCR  0x1F8010C4u
#define D4_CHCR 0x1F8010C8u
#define GP1 0x1F801814u

static uint32_t clk; static uint16_t lastT;
static uint16_t cnt;
static uint32_t buf[16] __attribute__((aligned(16)));
static uint32_t gbuf[64] __attribute__((aligned(16)));
static volatile uint32_t vsa, vgo;
static uint16_t r0, rA, rB, rC;

#define SLED ".rept 14\n\tnop\n\t.endr\n\t"
#define HEAD "la %[tmp], 1f\n\tsll %[a], %[n], 2\n\tsubu %[tmp], %[tmp], %[a]\n\tlhu %[t0], 0(%[t2])\n\t"
#define TAILR "1:\n\tnop\n\tlhu %[a], 0(%[t2])\n\tlhu %[b], 0(%[t2])\n\tlhu %[c], 0(%[t2])\n\tnop\n\t"
#define SHOT(name, BODY) \
static void __attribute__((noinline)) name(uint32_t n) { \
    uint32_t t0, a, b, c, tmp; \
    const uint32_t t2 = T2_COUNT, sa = vsa, go = vgo; \
    __asm__ volatile( \
        ".set push\n\t.set noreorder\n\t.set noat\n\t" HEAD BODY ".set pop\n\t" \
        : [t0] "=&r"(t0), [a] "=&r"(a), [b] "=&r"(b), [c] "=&r"(c), [tmp] "=&r"(tmp) \
        : [n] "r"(n), [t2] "r"(t2), [sa] "r"(sa), [go] "r"(go) \
        : "$31", "memory"); \
    r0 = (uint16_t)t0; rA = (uint16_t)a; rB = (uint16_t)b; rC = (uint16_t)c; \
}

SHOT(shot0, "jr %[tmp]\n\tsw %[go], 0(%[sa])\n\t" SLED TAILR)
SHOT(shot1, "nop\n\tjr %[tmp]\n\tsw %[go], 0(%[sa])\n\t" SLED TAILR)
SHOT(shot2, "nop\n\tnop\n\tjr %[tmp]\n\tsw %[go], 0(%[sa])\n\t" SLED TAILR)
SHOT(shot3, "nop\n\tnop\n\tnop\n\tnop\n\tjr %[tmp]\n\tsw %[go], 0(%[sa])\n\t" SLED TAILR)
SHOT(shot4, "nop\n\tnop\n\tnop\n\tnop\n\tsw %[go], 0(%[sa])\n\tjr %[tmp]\n\tnop\n\t" SLED TAILR)
SHOT(shot5, "nop\n\tnop\n\tnop\n\tnop\n\tjal 2f\n\tnop\n\tjr %[tmp]\n\tnop\n\t" SLED TAILR "b 3f\n\tnop\n\t2:\n\tsw %[go], 0(%[sa])\n\tjr $31\n\tnop\n\t3:\n\t")

static inline uint32_t stamp(uint16_t t) { clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint32_t __attribute__((noinline)) now() { return stamp(read16(T2_COUNT)); }
static void __attribute__((noinline)) idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static void __attribute__((noinline)) edge() {
    const uint32_t t0 = now();
    const uint16_t s0 = read16(SPU(0x1AE)) & 0x0800;
    for (;;) {
        const uint16_t s = read16(SPU(0x1AE)) & 0x0800;
        const uint32_t tb = now();
        if (s != s0) return;
        if (tb - t0 > 600000u) { printf("E timeout\n"); return; }
    }
}

static void __attribute__((noinline)) shoot(int v, uint32_t n) {
    switch (v) {
        case 0: shot0(n); break;
        case 1: shot1(n); break;
        case 2: shot2(n); break;
        case 3: shot3(n); break;
        case 4: shot4(n); break;
        default: shot5(n); break;
    }
}

static void __attribute__((noinline)) fire(int ch, int v, uint32_t n) {
    vsa = ch == 0 ? D4_CHCR : D2_CHCR; vgo = 0x00000201u;
    shoot(v, n);
    const uint16_t n0 = (uint16_t)(rA - r0);
    vgo = 0x01000201u;
    edge();
    idle(1000u);
    shoot(v, n);
    rA = (uint16_t)(rA - r0); r0 = n0;
}

static void mode(uint16_t m) {
    cnt = (uint16_t)((cnt & ~0x30) | m); write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) { now(); }
}

static uint16_t tN0, tA;
static void trial(int ch, uint32_t bs, int v, uint32_t n) {
    mode(0);
    write16(SPU(0x1A6), 0x1000 / 8);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D2_MADR, (uint32_t)gbuf & 0xFFFFFF);
    if (ch == 0) write32(D4_BCR, (1u << 16) | bs); else write32(D2_BCR, (1u << 16) | bs);
    mode(0x20);
    fire(ch, v, n);
    clk = 0; lastT = read16(T2_COUNT);
    const uint32_t reg = ch == 0 ? D4_CHCR : D2_CHCR;
    for (int i = 0; i < 20000 && (read32(reg) & 0x01000000); i++) { now(); }
    if (read32(reg) & 0x01000000) {
        printf("T %d %x %x %x\n", ch, (unsigned)read32(reg), (unsigned)read32(reg - 8), (unsigned)read32(reg - 4));
        write32(reg, 0);
    }
    tN0 = r0; tA = rA;
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

int main() {
    printf("\ndma/dma-handback2\n");
    printf("The CHCR store placed six ways, a read n nops behind: C ch bs v phase, then n n0 lo hi (n0 = without the block; lo / hi of A over three passes). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint32_t gdir = (read32(GP1) >> 29) & 3;
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080800u);
    write32(GP1, 0x04000002u);
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(200000);
    for (int i = 0; i < 16; i++) buf[i] = (uint32_t)(2 * i) | ((uint32_t)(2 * i + 1) << 16);
    for (int i = 0; i < 64; i++) gbuf[i] = 0;
    static const uint32_t BS[2][2] = { { 4, 16 }, { 16, 64 } };
    for (int ch = 0; ch < 2; ch++)
        for (int b = 0; b < 2; b++)
            for (int v = 0; v <= 5; v++) {
                printf("C %c %u %d 0\n", "SG"[ch], (unsigned)BS[ch][b], v);
                for (uint32_t n = 0; n <= 14; n++) {
                    uint16_t n0 = 0xFFFF, lo = 0xFFFF, hi = 0;
                    for (int pass = 0; pass < 3; pass++) {
                        trial(ch, BS[ch][b], v, n);
                        if (tN0 < n0) n0 = tN0;
                        if (tA < lo) lo = tA;
                        if (tA > hi) hi = tA;
                    }
                    printf("%u %u %u %u\n", (unsigned)n, (unsigned)n0, (unsigned)lo, (unsigned)hi);
                }
            }
    mode(0);
    write32(GP1, 0x04000000u | gdir);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-handback2: Done.\n");
    for (;;) VSync(0);
}
