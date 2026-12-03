/*
 * dma/dma-handback - where a DMA block sits against its CHCR store, and what each kind of access pays when the block hands the bus
 * back (2026-12-03, the dma-bus session; main's go for the DMA bus tangle; STATUS "Fuzz 14900 case 26 is not the refresh draw").
 *
 * WHY. hwtests/dma-through showed that under a DMA4 block the CPU runs cached code and a RAM load, an I/O read or store, an uncached
 * fetch or a miss waits for the block's end. Where that end is was left open: spu-writetime's first turn (a read at once behind the
 * CHCR store) wants it 3 cycles later than the core's CPU-held block, fuzz 14900 case 26 (an SPU-register store 2 cycles behind the
 * CHCR store) wants it where the core has it. A start latency, the block's length and the hand-back's cost are three numbers that
 * every test so far read as one sum. This test moves ONE access along behind the CHCR store, so the three come apart:
 *   - a kind that the block does not stop (a cached nop) reads the block's END: the read behind it is flat while the access is under
 *     the block, then grows a cycle a nop once it is past it. Where it starts growing is the end, for each block size: the slope over
 *     sizes is the length a word, the rest is the latency.
 *   - a kind that waits reads the end plus its own cost and its hand-back while it is under the block; the step where it stops
 *     waiting says whether it waits for the block's end or for something else (its own channel N cost is printed beside it).
 *
 * WHAT IT DOES. ONE event a trial. Setup: the SPU in DMA-write mode, its request up (1,000 cycles after the mode store: the games'
 * state, none of 2,125 starts on twelve discs under 128 cycles after it), its sample clock at a fixed phase (SPUSTAT bit 11's turn,
 * then a fixed wait: phase 0 or phase 1, 384 cycles later). The timed code, in one asm block:
 *     lhu t0, Timer 2      jr sled+4*(100-n)      sw CHCR (the delay slot)      n nops      X      lhu A, lhu B, lhu C  (Timer 2)
 * so X is the (n+1)th instruction behind the CHCR store. Each (ch, bs, kind, n) runs first as channel N - the same code with the CHCR
 * store's start bit clear (its lines into the cache; its own A printed as "n0") - then timed.
 *   ch S: DMA4 to the SPU, one block of bs = 4, 8, 16 words (SyncMode 1), the SPU already asking
 *   ch G: DMA2 to the GPU, one block of bs = 16, 32, 64 words of GP0(00h)
 *   kind 0 nop   1 sh SPU voice 23 volume (1F801D70h)   2 sh Timer 1 target   3 sw RAM   4 lw RAM   5 lhu Timer 1 count
 *        6 lhu SPUSTAT (1F801DAEh)
 *   C ch bs kind phase                  a cell's header, then one line an n:
 *   n n0 lo hi                          n0: channel N's A (the smallest of the passes); lo / hi: the smallest and largest A of the timed
 *                                       passes (A: the first Timer 2 read behind X, less t0)
 * n = 0 ... 100, three passes running. THE LOG IS SMALL ON PURPOSE: the runner keeps a test's log in 256 KB of the console's RAM
 * (hwtests/runner LOG_SIZE), and one line a trial printed 634 KB on the emulator. Rows that touch RAM vary by the DRAM refresh (5
 * cycles every 256), which this test does not lock: lo is the pass the refresh missed, hi shows it. Every wait is bounded; a channel still live at its wait's end is
 * stopped and printed ("T ch chcr madr bcr"). No assertions. THE RULE: run here first: `node hwtests/run.js dma-handback`.
 * THE CACHE: the timed code and what runs between the two shots (edge, idle, now) are placed together in this file's order; checked
 * on the disassembly that no line of a shot shares a cache index with them (dma-through's first exe lost its rows to that).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T1_COUNT 0x1F801110u
#define T1_TARGET 0x1F801118u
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
static volatile uint32_t ramword;
static volatile uint32_t vsa, vgo, vpx, vvx;                         /* the CHCR store's address and value, X's address and value: read before t0 */
static uint16_t r0, rA, rB, rC;

#define SLED ".rept 100\n\tnop\n\t.endr\n\t"
#define SHOT(name, XASM) \
static void __attribute__((noinline)) name(uint32_t n) { \
    uint32_t t0, a, b, c, tmp; \
    const uint32_t t2 = T2_COUNT, sa = vsa, go = vgo, px = vpx, vx = vvx; \
    __asm__ volatile( \
        ".set push\n\t.set noreorder\n\t.set noat\n\t" \
        "la %[tmp], 1f\n\t" \
        "sll %[a], %[n], 2\n\t" \
        "subu %[tmp], %[tmp], %[a]\n\t" \
        "lhu %[t0], 0(%[t2])\n\t" \
        "jr %[tmp]\n\t" \
        "sw %[go], 0(%[sa])\n\t" \
        SLED \
        "1:\n\t" XASM "\n\t" \
        "lhu %[a], 0(%[t2])\n\t" \
        "lhu %[b], 0(%[t2])\n\t" \
        "lhu %[c], 0(%[t2])\n\t" \
        "nop\n\t" \
        ".set pop\n\t" \
        : [t0] "=&r"(t0), [a] "=&r"(a), [b] "=&r"(b), [c] "=&r"(c), [tmp] "=&r"(tmp) \
        : [n] "r"(n), [t2] "r"(t2), [sa] "r"(sa), [go] "r"(go), [px] "r"(px), [vx] "r"(vx) \
        : "$8", "memory"); \
    r0 = (uint16_t)t0; rA = (uint16_t)a; rB = (uint16_t)b; rC = (uint16_t)c; \
}

SHOT(shotNop, "nop")
SHOT(shotSh, "sh %[vx], 0(%[px])")
SHOT(shotSw, "sw %[vx], 0(%[px])")
SHOT(shotLw, "lw $8, 0(%[px])")
SHOT(shotLhu, "lhu $8, 0(%[px])")

static inline uint32_t stamp(uint16_t t) { clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint32_t __attribute__((noinline)) now() { return stamp(read16(T2_COUNT)); }
static void __attribute__((noinline)) idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static void __attribute__((noinline)) edge() {                       /* SPUSTAT bit 11's turn: the sample clock's phase */
    const uint32_t t0 = now();
    const uint16_t s0 = read16(SPU(0x1AE)) & 0x0800;
    for (;;) {
        const uint16_t s = read16(SPU(0x1AE)) & 0x0800;
        const uint32_t tb = now();
        if (s != s0) return;
        if (tb - t0 > 600000u) { printf("E timeout\n"); return; }
    }
}

static void __attribute__((noinline)) shoot(int kind, uint32_t n) {
    switch (kind) {
        case 0: shotNop(n); break;
        case 1: case 2: shotSh(n); break;
        case 3: shotSw(n); break;
        case 4: shotLw(n); break;
        default: shotLhu(n); break;
    }
}

static void __attribute__((noinline)) fire(int ch, int kind, int phase, uint32_t n) {   /* the shot as channel N (its lines into the cache), then the timed one */
    vsa = ch == 0 ? D4_CHCR : D2_CHCR; vgo = 0x00000201u;
    shoot(kind, n);
    const uint16_t n0 = (uint16_t)(rA - r0);
    vgo = 0x01000201u;
    edge();
    idle(phase ? 1384u : 1000u);
    shoot(kind, n);
    rB = (uint16_t)(rB - r0); rC = (uint16_t)(rC - r0); rA = (uint16_t)(rA - r0); r0 = n0;
}

static void mode(uint16_t m) {
    cnt = (uint16_t)((cnt & ~0x30) | m); write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) { now(); }
}

static uint16_t tN0, tA;
static void trial(int ch, uint32_t bs, int kind, int phase, uint32_t n) {
    mode(0);
    write16(SPU(0x1A6), 0x1000 / 8);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D2_MADR, (uint32_t)gbuf & 0xFFFFFF);
    if (ch == 0) write32(D4_BCR, (1u << 16) | bs); else write32(D2_BCR, (1u << 16) | bs);
    mode(0x20);                                                      /* DMA write: the SPU asks from here */
    vvx = 0;
    switch (kind) {
        case 1: vpx = SPU(0x170); break;                             /* voice 23's volume: voice 23 is never keyed on */
        case 2: vpx = T1_TARGET; break;
        case 3: case 4: vpx = (uint32_t)&ramword; break;
        case 5: vpx = T1_COUNT; break;
        case 6: vpx = SPU(0x1AE); break;
        default: vpx = 0x1F800000u; break;
    }
    fire(ch, kind, phase, n);
    clk = 0; lastT = read16(T2_COUNT);
    const uint32_t reg = ch == 0 ? D4_CHCR : D2_CHCR;
    for (int i = 0; i < 20000 && (read32(reg) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(reg) & 0x01000000) {
        printf("T %d %x %x %x\n", ch, (unsigned)read32(reg), (unsigned)read32(reg - 8), (unsigned)read32(reg - 4));
        write32(reg, 0);
    }
    (void)tEnd; tN0 = r0; tA = rA;
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);                                                      /* the SPU's FIFO empties before the next trial */
}

int main() {
    printf("\ndma/dma-handback\n");
    printf("An access n nops behind a DMA block's CHCR store: C ch bs kind phase, then n n0 lo hi (n0 = without the block; lo / hi of A over three passes). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint16_t t1t = read16(T1_TARGET);
    const uint32_t gdir = (read32(GP1) >> 29) & 3;
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080800u);
    write32(GP1, 0x04000002u);                                       /* the GPU takes DMA, CPU to GP0 */
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(200000);
    for (int i = 0; i < 16; i++) buf[i] = (uint32_t)(2 * i) | ((uint32_t)(2 * i + 1) << 16);
    for (int i = 0; i < 64; i++) gbuf[i] = 0;
    static const uint32_t BS[2][3] = { { 4, 8, 16 }, { 16, 32, 64 } };
    for (int ch = 0; ch < 2; ch++)
        for (int b = 0; b < 3; b++)
            for (int kind = 0; kind <= 6; kind++)
                for (int phase = 0; phase < (ch == 0 ? 2 : 1); phase++)
                {
                    printf("C %c %u %d %d\n", "SG"[ch], (unsigned)BS[ch][b], kind, phase);
                    for (uint32_t n = 0; n <= 100; n++) {
                        uint16_t n0 = 0xFFFF, lo = 0xFFFF, hi = 0;
                        for (int pass = 0; pass < 3; pass++) {
                            trial(ch, BS[ch][b], kind, phase, n);
                            if (tN0 < n0) n0 = tN0;
                            if (tA < lo) lo = tA;
                            if (tA > hi) hi = tA;
                        }
                        printf("%u %u %u %u\n", (unsigned)n, (unsigned)n0, (unsigned)lo, (unsigned)hi);
                    }
                }
    mode(0);
    write32(GP1, 0x04000000u | gdir);
    write16(T1_TARGET, t1t);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-handback: Done.\n");
    for (;;) VSync(0);
}
