/*
 * spu/spu-wkick2 - a WAITING DMA4 write woken by SPUCNT's mode store, with an SPU access straight after the channel's start (2026-12-04, the
 * SPU session; the SCPH-7001 scoreboard r2).
 *
 * WHY. hwtests/spu-wkick (the 1001, 5501-u2, 7501-u2, 7001): with nothing but nops behind the fuzzer's six stores, the woken block takes the
 * bus 8-14 cycles after the mode store. The r2 case 900005-44 (C000h, the address, mode 2, MADR, BCR, CHCR, a GTE command, a LOAD of
 * 1DBAh) reads 81 cold / 59 warm on the 7001 - no block in either window - where this core counts the 12-word block (146 / 113); 19000 #12,
 * the same stores and SPU STORES behind them, reads the block on seven consoles warm (102). So: does an SPU load behind the start keep the
 * block out, where an SPU store does not?
 *
 * WHAT IT DOES. spu-wkick's variant B frame (one event a trial: mode 0 shown, SPUSTAT bit 11's turn, a fixed wait - two, half a sample apart -,
 * a Timer 2 read t0, the six stores, n nops (0-24), three Timer 2 reads A B C), with one more access straight after D4_CHCR's store:
 *   variant C: lhu 1DBAh (the current main volume, a control-block register) - 900005-44's
 *   variant D: sh voice 0's volume (1C00h) - 19000 #12's kind
 *   W variant n ph pass  A B C end        A B C: the three reads less t0; end: stamps until D4_CHCR's busy bit read clear
 * Each (variant, n, ph) three times running (the first pass fills the cache; read the second and third). 16-word blocks, as spu-wkick.
 * Every wait is bounded; a channel still live at its wait's end is stopped and printed ("T chcr madr bcr"). No assertions.
 * THE RULE: run here first: `node hwtests/run.js spu-wkick2`. Read with experiments/spuwgap/wkickread.js (variants C / D).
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
static volatile uint16_t sinkv;

static void __attribute__((noinline)) shotC(uint32_t n) {
    TABLE;
    const void *const tgt = T[n];
    volatile uint16_t *const t2 = (volatile uint16_t *)T2_COUNT;
    volatile uint32_t *const dma = (volatile uint32_t *)D4_MADR;
    volatile uint16_t *const spu = (volatile uint16_t *)SPU(0x1A6);
    volatile uint16_t *const mvol = (volatile uint16_t *)SPU(0x1BA);
    const uint16_t m0 = cnt, m2 = (uint16_t)(cnt | 0x20);
    const uint32_t go = 0x01000201u, madr = (uint32_t)buf & 0xFFFFFF, bcr = (1u << 16) | 16;
    const uint16_t t0 = *t2;
    spu[2] = m0;                                                     /* SPUCNT (1AAh): mode 0 */
    spu[0] = 0x1000 / 8;                                             /* the address (1A6h) */
    spu[2] = m2;                                                     /* SPUCNT: DMA write */
    dma[0] = madr;
    dma[1] = bcr;
    dma[2] = go;
    sinkv = *mvol;                                                   /* C: an SPU load straight behind the start */
    goto *tgt;
    SLED;
    { const uint16_t a = *t2, b = *t2, c = *t2; r0 = t0; rA = a; rB = b; rC = c; }
}

static void __attribute__((noinline)) shotD(uint32_t n) {
    TABLE;
    const void *const tgt = T[n];
    volatile uint16_t *const t2 = (volatile uint16_t *)T2_COUNT;
    volatile uint32_t *const dma = (volatile uint32_t *)D4_MADR;
    volatile uint16_t *const spu = (volatile uint16_t *)SPU(0x1A6);
    volatile uint16_t *const vvol = (volatile uint16_t *)SPU(0x000);
    const uint16_t m0 = cnt, m2 = (uint16_t)(cnt | 0x20);
    const uint32_t go = 0x01000201u, madr = (uint32_t)buf & 0xFFFFFF, bcr = (1u << 16) | 16;
    const uint16_t t0 = *t2;
    spu[2] = m0;
    spu[0] = 0x1000 / 8;
    spu[2] = m2;
    dma[0] = madr;
    dma[1] = bcr;
    dma[2] = go;
    *vvol = 0;                                                       /* D: an SPU store straight behind the start */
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
    if (v == 'C') shotC(n); else shotD(n);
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
    printf("\nspu/spu-wkick2\n");
    printf("A waiting DMA write behind SPUCNT's mode store, an SPU load (C) or store (D) straight after its start: W variant n ph pass A B C end. No assertions.\n\n");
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
                for (int pass = 0; pass < 3; pass++) trial(v ? 'D' : 'C', n, ph, pass);
    mode0();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-wkick2: Done.\n");
    for (;;) VSync(0);
}
