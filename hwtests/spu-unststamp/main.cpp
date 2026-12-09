/*
 * spu/spu-unststamp - the unstable DMA read's bad halfword beside the block's REAL start (2026-12-09, the spu-fuzz session,
 * AngryEmpath's 7001 scoreboard; the test SPU.dmaReadUnstable's KNOWN-OPEN names)
 *
 * WHY. hwtests/spu-unstsweep (SCPH-7001): a one-block read at 1F801014h bits 24-27 = 0 gets one bad halfword when r3's dmar op
 * starts in one of two ~100-cycle windows a sample. But at the same op time the voice groups never agree on WHICH halfword (0 of
 * 50 places), and one core block start maps to console misses and to 2-3 different places (experiments/spuwgap/unstdata). The
 * op's time after SPUSTAT bit 11's turn is not the block's time on the bus. This stamps the block on the bus.
 *
 * WHAT IT DOES. As spu-unstsweep (main volume 0, reverb off, the block at 1000h zero, sound RAM 2000h-DFFFh in 24 voice regions,
 * attack rate 7Fh so nothing sounds), r3's dmar op started a swept time after bit 11's turn - offsets 0-140 and 430-600 in steps
 * of 2 cycles (156 places) - in three groups: P voices keyed on at pitch 1000h, Z at pitch 0, O keyed off. Right after the D4_CHCR
 * write, 400 turns of a loop that only reads Timer 2 and D4_MADR (spu-readstart's, ~22 cycles a turn; the block's bus time is one
 * long turn). Lines:
 *   T g i e : d g n | h:v ...   trial i of group g; e = cycles from bit 11's turn seen to the SPUCNT C000h write (Timer 2);
 *                               d = cycles from that write to the start of the turn that saw D4_MADR move, g = that turn's
 *                               length, n = MADR moves seen (1 for one block); then each halfword h (0-31) of the read that
 *                               is not FFFFh-then-zero, as h:value in hex
 * Every wait is bounded. No assertions.
 * THE RULE: run here first: `node hwtests/run.js spu-unststamp`.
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
static void __attribute__((noinline)) fine(uint32_t n) {
    for (uint32_t k = n >> 2; k; k--) __asm__ volatile("nop");
    switch (n & 3) { case 3: __asm__ volatile("nop"); /* fall through */ case 2: __asm__ volatile("nop"); /* fall through */ case 1: __asm__ volatile("nop"); default: break; }
}

static uint16_t cnt;
static void modeShown(int m) {
    cnt = (uint16_t)((cnt & ~0x30) | (m << 4)); write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) { now(); }
}
static uint32_t edge() {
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

static uint32_t pat[4096] __attribute__((aligned(16)));
static uint32_t buf[16] __attribute__((aligned(16)));
#define TURNS 400
static uint16_t tt[TURNS], mm[TURNS];

static void fill(uint32_t addr, uint32_t words) {
    modeShown(0);
    write16(SPU(0x1A6), (uint16_t)(addr / 8));
    modeShown(2);
    write32(D4_MADR, (uint32_t)pat & 0xFFFFFF);
    write32(D4_BCR, ((words / 16) << 16) | 16);
    write32(D4_CHCR, 0x01000201u);
    for (int i = 0; i < 400000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    if (read32(D4_CHCR) & 0x01000000) { printf("T fill %x\n", (unsigned)read32(D4_CHCR)); write32(D4_CHCR, 0); }
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x0400); i++) { now(); }
    idle(20000);
    modeShown(0);
}

static void voices(uint16_t pitch, bool on) {
    for (int v = 0; v < 24; v++) {
        const uint32_t o = (uint32_t)v * 16;
        write16(SPU(o + 0), 0); write16(SPU(o + 2), 0);
        write16(SPU(o + 4), pitch);
        write16(SPU(o + 6), (uint16_t)((0x2000u + (uint32_t)v * 0x800u) / 8));
        write16(SPU(o + 8), 0x7F00);
        write16(SPU(o + 10), 0);
        write16(SPU(o + 14), (uint16_t)((0x2000u + (uint32_t)v * 0x800u) / 8));
    }
    if (on) { write16(SPU(0x188), 0xFFFF); write16(SPU(0x18A), 0x00FF); }
    else { write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF); }
    idle(20000);
}

static uint32_t offsetOf(int i) { return i < 71 ? 2u * (uint32_t)i : 430u + 2u * (uint32_t)(i - 71); }
#define PLACES 156

static void trial(char g, int i) {
    for (int k = 0; k < 16; k++) buf[k] = 0xEEEEEEEEu;
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    const uint16_t m0 = (uint16_t)read32(D4_MADR);
    const uint32_t tE = edge();
    fine(1000u + offsetOf(i));
    const uint32_t tA = now();
    /* r3's dmar op (tools/fuzzall.js): sh SPUCNT C000h, the address, sh SPUCNT C030h, MADR, BCR, CHCR - nothing between */
    write16(SPU(0x1AA), 0xC000);
    write16(SPU(0x1A6), 0x1000 / 8);
    write16(SPU(0x1AA), 0xC030);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D4_BCR, (1u << 16) | 16);
    write32(D4_CHCR, 0x01000200u);
    for (int k = 0; k < TURNS; k++) { tt[k] = read16(T2_COUNT); mm[k] = (uint16_t)read32(D4_MADR); }
    uint32_t d = 0, gl = 0; int n = 0;
    {
        uint16_t prevM = m0; uint32_t prevT = tA;
        for (int k = 0; k < TURNS; k++) {
            const uint32_t t = stamp(tt[k]);
            if (mm[k] != prevM) { if (!n) { d = prevT - tA; gl = t - prevT; } n++; prevM = mm[k]; }
            prevT = t;
        }
    }
    for (int k = 0; k < 20000 && (read32(D4_CHCR) & 0x01000000); k++) { now(); }
    if (read32(D4_CHCR) & 0x01000000) {
        printf("X %c %d %x %x %x\n", g, i, (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR));
        write32(D4_CHCR, 0);
    }
    cnt = 0xC000; write16(SPU(0x1AA), cnt);
    const uint16_t* h = (const uint16_t*)buf;
    printf("T %c %d %u : %u %u %d |", g, i, (unsigned)(tA - tE), (unsigned)d, (unsigned)gl, n);
    for (int k = 0; k < 32; k++) if (h[k] != (k ? 0 : 0xFFFF)) printf(" %d:%04x", k, h[k]);
    printf("\n");
    clk = 0; lastT = read16(T2_COUNT);                              /* the print took longer than the counter holds */
}

int main() {
    printf("\nspu/spu-unststamp\n");
    printf("The unstable SPU DMA read's bad halfword beside the block's stamped start: T group trial e : d g n | halfword:value. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);
    const uint32_t spuDelay = read32(0x1F801014);
    write32(0x1F801014, 0x220931E1u);                               /* the fills stable */
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1B0), 0); write16(SPU(0x1B2), 0);
    write16(SPU(0x198), 0); write16(SPU(0x19A), 0);
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(100000);
    {
        uint16_t* p = (uint16_t*)pat;
        for (uint32_t k = 0; k < 64; k++) p[k] = 0;
        fill(0x1000, 32);
        for (uint32_t base = 0x2000; base < 0xE000; base += 0x4000) {
            for (uint32_t k = 0; k < 8192; k++) {
                const uint32_t a = base + 2 * k, blk = a >> 4, j = (a >> 1) & 7, inReg = (a - 0x2000) & 0x7FF;
                p[k] = j ? (uint16_t)(0x8000u | ((blk & 0xFFFu) << 3) | j) : inReg == 0 ? 0x0400 : inReg == 0x7F0 ? 0x0300 : 0;
            }
            fill(base, 4096);
        }
    }
    write32(0x1F801014, spuDelay);
    printf("D %08x\n", (unsigned)spuDelay);
    voices(0x1000, true);
    for (int i = 0; i < PLACES; i++) trial('P', i);
    voices(0x0000, true);
    for (int i = 0; i < PLACES; i++) trial('Z', i);
    voices(0x1000, true); voices(0x1000, false);
    for (int i = 0; i < PLACES; i++) trial('O', i);
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    modeShown(0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-unststamp: Done.\n");
    for (;;) VSync(0);
}
