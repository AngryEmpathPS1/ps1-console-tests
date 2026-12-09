/*
 * spu/spu-unstval - WHAT the unstable DMA read ORs into its halfword: against the data, and against the voices (2026-12-09, the
 * spu-fuzz session, AngryEmpath's 7001 scoreboard)
 *
 * WHY. hwtests/spu-unstsweep (experiments/spuwgap/unstsweep, SCPH-7001, six runs alike to the line): with 1F801014h bits 24-27 =
 * 0, a one-block read of a zero block gets one halfword ORed - FFFEh or FFFFh, never a value of sound RAM, the same with the
 * voices fetching or not - when the read starts in one of two ~100-cycle windows a sample, its place stepping 12 halfwords a
 * slot. But r3's dmar cases (experiments/spuwgap/dmarv) show partial ORs on non-zero data: 5B70h -> 5B76h, B40Dh -> B7FDh,
 * 25A5h -> FDA5h, 539Eh -> 7F9Eh. So is the ORed value the data's own (a function of the halfword), or the voices' (a sample
 * level inside the SPU, -1 / -2 when silent)?
 *
 * WHAT IT DOES. spu-unstsweep's sweep (r3's dmar op a swept time after SPUSTAT bit 11's turn, 200 steps of ~4 cycles), main
 * volume 0, reverb off, in four groups:
 *   Z  the block zero, the voices silent (attack rate 7Fh) - spu-unstsweep's P again, to show the two runs line up
 *   A  the block's halfword k = 1 << (k & 15) (one bit each), the voices silent
 *   B  the block as A, all 24 voices on a constant ADPCM loop (every nibble 1, shift 0: the decoder's sample 1000h) at pitch
 *      1000h, the envelope at its top (attack 0, sustain level Fh, sustain rising), the voice volumes 0
 *   C  as B, the voice volumes 3FFFh (the mix non-zero, the output muted by the main volume)
 * Sound RAM 1000h-107Fh holds the block; 2000h-DFFFh the 24 voice regions (800h bytes each: the first ADPCM block's header
 * 0400h, the last 0300h, every data halfword 1111h). Lines:
 *   T g i e : h:v ...      trial i of group g; e = cycles from bit 11's turn being seen to the SPUCNT C000h write (Timer 2);
 *                          then each halfword h (0-31) of the block read that is not what a plain unstable read gives (FFFFh at
 *                          0, then the block's halfwords 0-30), as h:value in hex
 * Every wait is bounded. No assertions.
 * THE RULE: run here first: `node hwtests/run.js spu-unstval`.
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
static uint16_t data[32];

/* sound RAM from addr, n words of pat, by DMA in 16-word blocks */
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
/* the block at 1000h: zero, or one bit a halfword */
static void block(bool bits) {
    const uint32_t keep = read32(0x1F801014);
    write32(0x1F801014, 0x220931E1u);
    uint16_t* p = (uint16_t*)pat;
    for (uint32_t k = 0; k < 64; k++) p[k] = bits ? (uint16_t)(1u << (k & 15)) : 0;
    for (uint32_t k = 0; k < 32; k++) data[k] = p[k];
    fill(0x1000, 32);
    write32(0x1F801014, keep);
}

static void voices(bool loud, uint16_t vol) {
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    idle(20000);
    for (int v = 0; v < 24; v++) {
        const uint32_t o = (uint32_t)v * 16;
        write16(SPU(o + 0), vol); write16(SPU(o + 2), vol);
        write16(SPU(o + 4), 0x1000);
        write16(SPU(o + 6), (uint16_t)((0x2000u + (uint32_t)v * 0x800u) / 8));
        write16(SPU(o + 8), loud ? 0x000F : 0x7F00);   /* loud: attack shift 0 step 0, sustain level Fh; else the envelope never rises */
        write16(SPU(o + 10), 0);                       /* sustain linear, rising, rate 0 */
        write16(SPU(o + 14), (uint16_t)((0x2000u + (uint32_t)v * 0x800u) / 8));
    }
    write16(SPU(0x188), 0xFFFF); write16(SPU(0x18A), 0x00FF);
    idle(100000);
}

static void trial(char g, int i) {
    for (int k = 0; k < 16; k++) buf[k] = 0xEEEEEEEEu;
    const uint32_t tE = edge();
    fine(1000u + 4u * (uint32_t)i);
    const uint32_t tA = now();
    /* r3's dmar op (tools/fuzzall.js): sh SPUCNT C000h, the address, sh SPUCNT C030h, MADR, BCR, CHCR - nothing between */
    write16(SPU(0x1AA), 0xC000);
    write16(SPU(0x1A6), 0x1000 / 8);
    write16(SPU(0x1AA), 0xC030);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D4_BCR, (1u << 16) | 16);
    write32(D4_CHCR, 0x01000200u);
    for (int k = 0; k < 20000 && (read32(D4_CHCR) & 0x01000000); k++) { now(); }
    if (read32(D4_CHCR) & 0x01000000) {
        printf("X %c %d %x %x %x\n", g, i, (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR));
        write32(D4_CHCR, 0);
    }
    cnt = 0xC000; write16(SPU(0x1AA), cnt);
    const uint16_t* h = (const uint16_t*)buf;
    printf("T %c %d %u :", g, i, (unsigned)(tA - tE));
    for (int k = 0; k < 32; k++) if (h[k] != (k ? data[k - 1] : 0xFFFF)) printf(" %d:%04x", k, h[k]);
    printf("\n");
    clk = 0; lastT = read16(T2_COUNT);                              /* the print took longer than the counter holds */
}

int main() {
    printf("\nspu/spu-unstval\n");
    printf("The unstable SPU DMA read's ORed value against the data and the voices: T group trial e : halfword:value (only those not FFFFh-then-the-block). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);
    const uint32_t spuDelay = read32(0x1F801014);
    write32(0x1F801014, 0x220931E1u);                               /* the fills stable */
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1B0), 0); write16(SPU(0x1B2), 0);                 /* CD volume */
    write16(SPU(0x198), 0); write16(SPU(0x19A), 0);                 /* reverb on no voice */
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(100000);
    {
        uint16_t* p = (uint16_t*)pat;
        for (uint32_t base = 0x2000; base < 0xE000; base += 0x4000) {
            for (uint32_t k = 0; k < 8192; k++) {
                const uint32_t a = base + 2 * k, j = (a >> 1) & 7, inReg = (a - 0x2000) & 0x7FF;
                p[k] = j ? 0x1111 : inReg == 0 ? 0x0400 : inReg == 0x7F0 ? 0x0300 : 0;
            }
            fill(base, 4096);
        }
    }
    write32(0x1F801014, spuDelay);
    printf("D %08x\n", (unsigned)spuDelay);
    block(false); voices(false, 0);
    for (int i = 0; i < 200; i++) trial('Z', i);
    block(true);
    for (int i = 0; i < 200; i++) trial('A', i);
    voices(true, 0);
    for (int i = 0; i < 200; i++) trial('B', i);
    voices(true, 0x3FFF);
    for (int i = 0; i < 200; i++) trial('C', i);
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    for (int v = 0; v < 24; v++) { write16(SPU(v * 16 + 0), 0); write16(SPU(v * 16 + 2), 0); }
    modeShown(0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-unstval: Done.\n");
    for (;;) VSync(0);
}
