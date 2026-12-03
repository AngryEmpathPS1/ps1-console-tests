/*
 * dma/dma-handback3 - what a cache fill and an uncached fetch pay when a DMA block hands the bus back (2026-12-03, the dma-bus session; STATUS
 * "hwtests/dma-handback on four consoles").
 *
 * WHY. dma-handback / -2 on four consoles: a DMA4 block first holds a data read 3 nops behind the CHCR store, 2 later than land_sputhru (start 3)
 * has it, and start 5 reads every data row to the cycle. hwtests/spu-writetime's first turn (six consoles) still fits start 3 - traced, its loop's
 * code is not cached at the store and two line fills wait for the block. If start 5 is right, a fill the block holds must be handed back about
 * 2 cycles sooner on the consoles than this core does. Measured here, not fitted on spu-writetime.
 *
 * WHAT IT DOES. dma-handback2's v0 (lhu t0; jr; sw CHCR in the slot; n nops) with X one of:
 *   k0  nop                                  (the data row, as dma-handback)
 *   k1  jal f; nop     f's line put out of the cache just before (its alias 4 KB on run): one 4-word fill, then f: jr ra; nop
 *   k2  jal f|A0000000h; nop                 f run uncached: two fetches on the bus
 * then three Timer 2 reads. ch S: DMA4, one block of 4 or 16 words, the SPU asking; ch G: DMA2, one block of 16 or 64 words of GP0(00h). n = 0-14.
 * Each beside channel N (the start bit clear, f put out of the cache the same way).
 *   C ch bs k 0     then   n n0 lo hi     (dma-handback's lines: n0 channel N's A; lo / hi of A over three passes)
 * READING IT (experiments/dmabus/hb2read.js): A under the block for k1 and k2 against k0's, on each console and core: what a fill and an uncached
 * fetch cost after the block, against what they cost without it (n0). Every wait is bounded. No assertions. Run here first: `node hwtests/run.js dma-handback3`.
 * THE CACHE: f and its alias sit half a cache away from the shots and from what runs between the shots (checked on the disassembly).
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
static volatile uint32_t vsa, vgo, vf;
static uint16_t r0, rA;
static uint32_t pool[2048 + 64] __attribute__((aligned(16)));
static uint32_t *fl;                                                 /* f's line; its alias at fl + 1024 words */

#define SLED ".rept 14\n\tnop\n\t.endr\n\t"
#define HEAD "la %[tmp], 1f\n\tsll %[a], %[n], 2\n\tsubu %[tmp], %[tmp], %[a]\n\tlhu %[t0], 0(%[t2])\n\tjr %[tmp]\n\tsw %[go], 0(%[sa])\n\t" SLED "1:\n\t"
#define READS "lhu %[a], 0(%[t2])\n\tlhu %[b], 0(%[t2])\n\tlhu %[c], 0(%[t2])\n\tnop\n\t"
#define SHOT(name, X) \
static void __attribute__((noinline)) name(uint32_t n) { \
    uint32_t t0, a, b, c, tmp; \
    const uint32_t t2 = T2_COUNT, sa = vsa, go = vgo, fp = vf; \
    __asm__ volatile( \
        ".set push\n\t.set noreorder\n\t.set noat\n\t" HEAD X READS ".set pop\n\t" \
        : [t0] "=&r"(t0), [a] "=&r"(a), [b] "=&r"(b), [c] "=&r"(c), [tmp] "=&r"(tmp) \
        : [n] "r"(n), [t2] "r"(t2), [sa] "r"(sa), [go] "r"(go), [fp] "r"(fp) \
        : "$31", "memory"); \
    r0 = (uint16_t)t0; rA = (uint16_t)a; (void)b; (void)c; \
}

SHOT(shotNop, "nop\n\t")
SHOT(shotCall, "jalr %[fp]\n\tnop\n\t")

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

static void __attribute__((noinline)) evict() { ((void (*)(void))(fl + 1024))(); }   /* run f's alias: f's line out of the cache */

static void __attribute__((noinline)) shoot(int k, uint32_t n) {
    if (k == 0) shotNop(n); else shotCall(n);
}

static void __attribute__((noinline)) fire(int ch, int k, uint32_t n) {
    vsa = ch == 0 ? D4_CHCR : D2_CHCR; vgo = 0x00000201u;
    vf = k == 2 ? (((uint32_t)fl & 0x1FFFFFFFu) | 0xA0000000u) : (uint32_t)fl;
    if (k == 1) evict();
    shoot(k, n);
    const uint16_t n0 = (uint16_t)(rA - r0);
    vgo = 0x01000201u;
    edge();
    idle(1000u);
    if (k == 1) evict();
    shoot(k, n);
    rA = (uint16_t)(rA - r0); r0 = n0;
}

static void mode(uint16_t m) {
    cnt = (uint16_t)((cnt & ~0x30) | m); write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) { now(); }
}

static void mkf() {                                                  /* f: jr ra; nop (a line of its own), half a cache away from the shots */
    const uint32_t want = ((uint32_t)&shotNop + 0x800u) & 0xFF0u;
    uint32_t a = (uint32_t)pool;
    while ((a & 0xFF0u) != want) a += 16;
    fl = (uint32_t *)a;
    fl[0] = 0x03E00008u; fl[1] = fl[2] = fl[3] = 0;
    fl[1024] = 0x03E00008u; fl[1025] = fl[1026] = fl[1027] = 0;
}

static uint16_t tN0, tA;
static void trial(int ch, uint32_t bs, int k, uint32_t n) {
    mode(0);
    write16(SPU(0x1A6), 0x1000 / 8);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D2_MADR, (uint32_t)gbuf & 0xFFFFFF);
    if (ch == 0) write32(D4_BCR, (1u << 16) | bs); else write32(D2_BCR, (1u << 16) | bs);
    mode(0x20);
    fire(ch, k, n);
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
    printf("\ndma/dma-handback3\n");
    printf("A nop, a cache fill or an uncached call n nops behind a DMA block's CHCR store: C ch bs k phase, then n n0 lo hi (n0 = without the block). No assertions.\n\n");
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
    mkf();
    static const uint32_t BS[2][2] = { { 4, 16 }, { 16, 64 } };
    for (int ch = 0; ch < 2; ch++)
        for (int b = 0; b < 2; b++)
            for (int k = 0; k <= 2; k++) {
                printf("C %c %u %d 0\n", "SG"[ch], (unsigned)BS[ch][b], k);
                for (uint32_t n = 0; n <= 14; n++) {
                    uint16_t n0 = 0xFFFF, lo = 0xFFFF, hi = 0;
                    for (int pass = 0; pass < 3; pass++) {
                        trial(ch, BS[ch][b], k, n);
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
    printf("\ndma/dma-handback3: Done.\n");
    for (;;) VSync(0);
}
