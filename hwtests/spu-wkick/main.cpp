/*
 * spu/spu-wkick - how many cycles after SPUCNT's write-mode store does a WAITING DMA4 write take the bus? (2026-12-02, the SPU session;
 * main's go; STATUS "An SPU DMA write the mode store's landing starts cost the CPU nothing")
 *
 * WHY. The whole-console fuzzer's `dmaw` stores SPUCNT's mode and D4_CHCR back to back; warm, the channel is started before the mode
 * store lands and the landing starts the block. Its cases say the block is outside the consoles' timed window when the window ends 3-4
 * cycles after the landing and inside from 10 (fuzz batch 6400 case 47: 4 cycles, outside). experiments/land_spukick.js started it at
 * the landing's own cycle. This pins the latency instead of choosing it.
 *
 * WHAT IT DOES. ONE event a trial: mode 0 shown, SPUSTAT bit 11's turn, a fixed wait (two, half a sample apart: ph 0 / 1), a Timer 2
 * read (t0), the stores, then n nops (0-24, a sled entered by a jump whose target was loaded BEFORE t0: nothing but the nops is
 * between the stores and the reads), then three Timer 2 reads A B C. The block's bus time (16 words) lands on the first read
 * issued after it has the bus: A while n is small, and from some n on the block is inside the nops and A comes late by all of it
 * (or, the other way, A B C plain and the block behind them). The n where that changes is the latency in cycles, a nop a cycle.
 *   variant A: D4_CHCR (the channel waits for the request), SPUCNT mode 2, the sled - the mode store alone in the queue
 *   variant B: the fuzzer's order - SPUCNT C000h, the address, SPUCNT mode 2, MADR, BCR, D4_CHCR back to back, the sled
 * Each (variant, n, ph) three times running (the first pass fills the cache; read the second and third).
 *   W variant n ph pass  A B C end        A B C: the three reads less t0; end: stamps until D4_CHCR's busy bit read clear
 * Every wait is bounded; a channel still live at its wait's end is stopped and printed ("T chcr madr bcr"). No assertions.
 * THE RULE: run here first: `node hwtests/run.js spu-wkick`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define DPCR 0x1F8010F0u
#define D4_MADR 0x1F8010C0u
#define D4_BCR  0x1F8010C4u
#define D4_CHCR 0x1F8010C8u

static uint32_t clk; static uint16_t lastT;
static inline uint32_t stamp(uint16_t t) { clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint32_t now() { return stamp(read16(T2_COUNT)); }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static uint16_t cnt;
static uint32_t buf[16] __attribute__((aligned(16)));

static void mode0() {
    cnt = (uint16_t)(cnt & ~0x30); write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) { now(); }
}

static void edge() {                                                 /* SPUSTAT bit 11's turn: the sample clock's phase */
    const uint32_t t0 = now();
    const uint16_t s0 = read16(SPU(0x1AE)) & 0x0800;
    for (;;) {
        const uint16_t s = read16(SPU(0x1AE)) & 0x0800;
        const uint32_t tb = now();
        if (s != s0) return;
        if (tb - t0 > 600000u) { printf("E timeout\n"); return; }
    }
}

#define NOP __asm__ volatile("nop")
#define SLED \
    L24: NOP; L23: NOP; L22: NOP; L21: NOP; L20: NOP; L19: NOP; L18: NOP; L17: NOP; L16: NOP; L15: NOP; L14: NOP; L13: NOP; \
    L12: NOP; L11: NOP; L10: NOP; L9: NOP; L8: NOP; L7: NOP; L6: NOP; L5: NOP; L4: NOP; L3: NOP; L2: NOP; L1: NOP; L0:
#define TABLE static const void *const T[25] = { &&L0, &&L1, &&L2, &&L3, &&L4, &&L5, &&L6, &&L7, &&L8, &&L9, &&L10, &&L11, &&L12, \
    &&L13, &&L14, &&L15, &&L16, &&L17, &&L18, &&L19, &&L20, &&L21, &&L22, &&L23, &&L24 }

static uint16_t rA, rB, rC, r0;

static void __attribute__((noinline)) shotA(uint32_t n) {
    TABLE;
    const void *const tgt = T[n];
    volatile uint16_t *const t2 = (volatile uint16_t *)T2_COUNT;
    volatile uint32_t *const chcr = (volatile uint32_t *)D4_CHCR;
    volatile uint16_t *const spucnt = (volatile uint16_t *)SPU(0x1AA);
    const uint16_t m2 = (uint16_t)(cnt | 0x20);
    const uint32_t go = 0x01000201u;
    const uint16_t t0 = *t2;
    *chcr = go;
    *spucnt = m2;
    goto *tgt;
    SLED;
    { const uint16_t a = *t2, b = *t2, c = *t2; r0 = t0; rA = a; rB = b; rC = c; }
}

static void __attribute__((noinline)) shotB(uint32_t n) {
    TABLE;
    const void *const tgt = T[n];
    volatile uint16_t *const t2 = (volatile uint16_t *)T2_COUNT;
    volatile uint32_t *const dma = (volatile uint32_t *)D4_MADR;
    volatile uint16_t *const spu = (volatile uint16_t *)SPU(0x1A6);
    const uint16_t m0 = cnt, m2 = (uint16_t)(cnt | 0x20);
    const uint32_t go = 0x01000201u, madr = (uint32_t)buf & 0xFFFFFF, bcr = (1u << 16) | 16;
    const uint16_t t0 = *t2;
    spu[2] = m0;                                                     /* SPUCNT (1AAh): mode 0 */
    spu[0] = 0x1000 / 8;                                             /* the address (1A6h) */
    spu[2] = m2;                                                     /* SPUCNT: DMA write */
    dma[0] = madr;
    dma[1] = bcr;
    dma[2] = go;
    goto *tgt;
    SLED;
    { const uint16_t a = *t2, b = *t2, c = *t2; r0 = t0; rA = a; rB = b; rC = c; }
}

static void trial(char v, uint32_t n, int ph, int pass) {
    mode0();
    write16(SPU(0x1A6), 0x1000 / 8);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D4_BCR, (1u << 16) | 16);
    edge();
    idle(ph ? 1384u : 1000u);
    if (v == 'A') shotA(n); else shotB(n);
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) {
        printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR));
        write32(D4_CHCR, 0);
    }
    printf("W %c %u %d %d  %u %u %u %u\n", v, (unsigned)n, ph, pass, (unsigned)(uint16_t)(rA - r0), (unsigned)(uint16_t)(rB - r0), (unsigned)(uint16_t)(rC - r0), (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);                                                      /* the SPU's FIFO empties before the next trial */
}

int main() {
    printf("\nspu/spu-wkick\n");
    printf("A waiting DMA write's start behind SPUCNT's mode store: W variant n ph pass A B C end (three Timer 2 reads behind n nops, less t0). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(200000);
    for (int i = 0; i < 16; i++) buf[i] = (uint32_t)(2 * i) | ((uint32_t)(2 * i + 1) << 16);
    for (int v = 0; v < 2; v++)
        for (int ph = 0; ph < 2; ph++)
            for (uint32_t n = 0; n <= 24; n++)
                for (int pass = 0; pass < 3; pass++) trial(v ? 'B' : 'A', n, ph, pass);
    mode0();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-wkick: Done.\n");
    for (;;) VSync(0);
}
