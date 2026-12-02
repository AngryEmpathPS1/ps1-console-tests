/*
 * spu/spu-wstart - when does a DMA WRITE of sound RAM take its first block if D4_CHCR is stored soon after SPUCNT's write mode?
 * (2026-12-02, the SPU session; STATUS "An SPU DMA write the mode store's landing starts cost the CPU nothing", its KNOWN-OPEN)
 *
 * WHY. hwtests/spu-writetime starts the channel long after SPUSTAT shows the mode, and there the block holds the CPU at the CHCR
 * store (six consoles, 121 cycles the first turn at 16 words). Games do not wait that long: 95% of 2,125 write starts on twelve
 * discs come 256-767 cycles behind the mode store, about half before SPUSTAT shows it; the whole-console fuzzer's cases 14-20
 * cycles behind it, where the consoles' time has no block in it. Nothing exact measures the band between.
 *
 * WHAT IT DOES. spu-writetime's loop with the wait taken out: mode 0 shown, MADR and BCR set, SPUSTAT bit 11's turn (stamp E, the
 * sample clock's phase), a FIXED wait (two of them, half a sample apart: ph 0 / 1), stamp M, SPUCNT's mode 2, fine(n) nops,
 * D4_CHCR 01000201h (4 blocks of 16 words), then 300 turns of a loop that only reads Timer 2 and D4_MADR (22 cycles a turn; a
 * block's bus time is one long turn). ONE event a trial and its first few: the first block's turn, then three more.
 *   C n d                             the delay alone: stamp to stamp round a store of SPUCNT's own value and fine(n)
 *   R trial n ph E M F end k          F: the first loop turn's stamp less M; end: D4_CHCR's busy bit seen clear; k: MADR steps
 *   B trial  d:g d:g ...              each step of MADR: d = stamp - M of the turn that saw it, g = that turn's length
 * Every wait is bounded; a channel still live at its wait's end is stopped and printed ("T chcr madr bcr"). No assertions.
 * THE RULE: run here first: `node hwtests/run.js spu-wstart`.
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
static void __attribute__((noinline)) fine(uint32_t n) {
    for (uint32_t k = n >> 2; k; k--) __asm__ volatile("nop");
    switch (n & 3) { case 3: __asm__ volatile("nop"); /* fall through */ case 2: __asm__ volatile("nop"); /* fall through */ case 1: __asm__ volatile("nop"); default: break; }
}

#define NB 4
static uint32_t buf[NB * 16] __attribute__((aligned(16)));
static uint32_t st[NB + 8], gp[NB + 8];
#define TURNS 300
static uint16_t tt[TURNS], mm[TURNS];

static void mode0() {
    cnt = (uint16_t)(cnt & ~0x30); write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) { now(); }
}

static uint32_t edge() {                                             /* SPUSTAT bit 11's turn: the sample clock's phase */
    const uint32_t t0 = now();
    const uint16_t s0 = read16(SPU(0x1AE)) & 0x0800;
    for (;;) {
        const uint16_t t = read16(T2_COUNT);
        const uint16_t s = read16(SPU(0x1AE)) & 0x0800;
        const uint32_t tb = stamp(t);
        if (s != s0) return tb;
        if (tb - t0 > 600000u) { printf("E timeout\n"); return tb; }
    }
}

static void cal(uint32_t n) {
    mode0(); idle(4000);
    const uint32_t t0 = now();
    write16(SPU(0x1AA), cnt);
    fine(n);
    const uint32_t t1 = now();
    printf("C %u %u\n", (unsigned)n, (unsigned)(t1 - t0));
    clk = 0; lastT = read16(T2_COUNT);
}

static void trial(int id, uint32_t n, int ph) {
    mode0();
    write16(SPU(0x1A6), 0x1000 / 8);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D4_BCR, ((uint32_t)NB << 16) | 16);
    const uint16_t m0 = (uint16_t)read32(D4_MADR);
    const uint32_t tE = edge();
    idle(ph ? 1384u : 1000u);
    cnt = (uint16_t)((cnt & ~0x30) | 0x20);
    const uint32_t tM = now();
    write16(SPU(0x1AA), cnt);
    fine(n);
    write32(D4_CHCR, 0x01000201u);
    for (int i = 0; i < TURNS; i++) { tt[i] = read16(T2_COUNT); mm[i] = (uint16_t)read32(D4_MADR); }
    int k = 0; uint32_t F = 0;
    {
        uint16_t prevM = m0; uint32_t prevT = tM;
        for (int i = 0; i < TURNS; i++) {
            const uint32_t t = stamp(tt[i]);
            if (i == 0) F = t - tM;
            if (mm[i] != prevM) { if (k < NB + 8) { st[k] = t - tM; gp[k] = t - prevT; k++; } prevM = mm[i]; }
            prevT = t;
        }
    }
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) {
        printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR));
        write32(D4_CHCR, 0);
    }
    printf("R %d %u %d %u %u %u %u %d\n", id, (unsigned)n, ph, (unsigned)tE, (unsigned)tM, (unsigned)F, (unsigned)tEnd, k);
    printf("B %d", id);
    for (int i = 0; i < k; i++) printf(" %u:%u", (unsigned)st[i], (unsigned)gp[i]);
    printf("\n");
    clk = 0; lastT = read16(T2_COUNT);                              /* the print took longer than the counter holds */
    idle(6000);                                                     /* the SPU's FIFO empties before the next trial */
}

/* fine(n)'s n: the fuzzer's band, then the games' (256-767 cycles behind the mode store, C lines give each n's cycles), then past a sample */
static const uint16_t N[] = { 0, 4, 8, 12, 16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 128, 160, 200, 240,
                              280, 320, 360, 400, 440, 480, 520, 560, 600, 640, 680, 720, 760, 800, 840, 880, 920, 960, 1000, 1040,
                              1100, 1200, 1400, 1800, 2400 };
#define NN ((int)(sizeof(N) / sizeof(N[0])))

int main() {
    printf("\nspu/spu-wstart\n");
    printf("A DMA write's first block by the gap from SPUCNT's mode store to D4_CHCR's: C n d; R trial n ph E M F end k; B trial d:g per MADR step. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);
    const uint32_t spuDelay = read32(0x1F801014);
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(200000);
    for (int i = 0; i < NB * 16; i++) buf[i] = (uint32_t)(2 * i) | ((uint32_t)(2 * i + 1) << 16);
    for (int i = 0; i < NN; i++) cal(N[i]);
    int id = 0;
    for (int rep = 0; rep < 2; rep++)
        for (int ph = 0; ph < 2; ph++)
            for (int i = 0; i < NN; i++) trial(id++, N[i], ph);
    mode0();
    printf("D %08x\n", (unsigned)spuDelay);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-wstart: Done.\n");
    for (;;) VSync(0);
}
