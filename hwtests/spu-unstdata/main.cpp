/*
 * spu/spu-unstdata - the unstable DMA read's bad halfword AGAINST THE DATA: uniform and random blocks, swept over the two windows
 * (2026-12-09, the spu-fuzz session, AngryEmpath's 7001 scoreboard)
 *
 * WHY. hwtests/spu-unstsweep and spu-unstval (experiments/spuwgap/unstsweep, unstval; SCPH-7001): with 1F801014h bits 24-27 = 0,
 * a one-block read gets one bad halfword when it starts in one of two ~100-cycle windows a sample. On a zero block it reads FFFEh
 * (halfword = 0 mod 4) or FFFFh (2 mod 4), and the voices change nothing. On one-bit data the value is not a plain OR (data 0008h
 * at halfword 20: FFF8h / FFFCh). The rule for non-zero data is to be fitted on THIS test's rows, and r3's own values (dmarv:
 * 5B70h -> 5B76h, B40Dh -> B7FDh, ...) held out to judge it.
 *
 * WHAT IT DOES. As spu-unstval's group A (voices silent, main volume 0, reverb off), r3's dmar op started a swept time after
 * SPUSTAT bit 11's turn - only the windows: offsets 0-140 and 430-600 in steps of 4 (79 places). Before each trial the block at
 * 1000h (32 halfwords) is written by DMA at the stable setting:
 *   U v   every halfword v: 0, FFFFh, each 1 << b, each ~(1 << b), and 16 more from the generator (49 values), at every place
 *   R s   halfword k = the generator's (s, k) value (lcg below, seeded with s), 8 blocks at every place (s = place * 8 + j)
 * Lines:
 *   U v i e : h:val ...    / R s i e : h:val ...    i the place's index (offset 4i, or 430 + 4(i - 36)); e = cycles from bit 11's
 *                          turn seen to the SPUCNT C000h write; then each halfword h (0-31) of the read not what a plain unstable
 *                          read gives (FFFFh at 0, then the block's halfwords 0-30), as h:value in hex
 * The generator: x = x * 1664525 + 1013904223 (32 bits), a value = x >> 16; seeded per block with 0x9E3779B9 ^ s, then once per
 * halfword. Every wait is bounded. No assertions.
 * THE RULE: run here first: `node hwtests/run.js spu-unstdata`.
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
static uint32_t spuDelay;

/* sound RAM from addr, n words of pat, by DMA in 16-word blocks, at the stable setting */
static void fill(uint32_t addr, uint32_t words) {
    write32(0x1F801014, 0x220931E1u);
    modeShown(0);
    write16(SPU(0x1A6), (uint16_t)(addr / 8));
    modeShown(2);
    write32(D4_MADR, (uint32_t)pat & 0xFFFFFF);
    write32(D4_BCR, ((words / 16) << 16) | 16);
    write32(D4_CHCR, 0x01000201u);
    for (int i = 0; i < 400000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    if (read32(D4_CHCR) & 0x01000000) { printf("T fill %x\n", (unsigned)read32(D4_CHCR)); write32(D4_CHCR, 0); }
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x0400); i++) { now(); }
    idle(2000);
    modeShown(0);
    write32(0x1F801014, spuDelay);
}
static void blockUniform(uint16_t v) {
    uint16_t* p = (uint16_t*)pat;
    for (uint32_t k = 0; k < 64; k++) p[k] = v;
    for (uint32_t k = 0; k < 32; k++) data[k] = v;
    fill(0x1000, 32);
}
static void blockRandom(uint32_t s) {
    uint16_t* p = (uint16_t*)pat;
    uint32_t x = 0x9E3779B9u ^ s;
    for (uint32_t k = 0; k < 64; k++) { x = x * 1664525u + 1013904223u; p[k] = (uint16_t)(x >> 16); }
    for (uint32_t k = 0; k < 32; k++) data[k] = p[k];
    fill(0x1000, 32);
}

static void voicesSilent() {
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    idle(20000);
    for (int v = 0; v < 24; v++) {
        const uint32_t o = (uint32_t)v * 16;
        write16(SPU(o + 0), 0); write16(SPU(o + 2), 0);
        write16(SPU(o + 4), 0x1000);
        write16(SPU(o + 6), (uint16_t)((0x2000u + (uint32_t)v * 0x800u) / 8));
        write16(SPU(o + 8), 0x7F00);
        write16(SPU(o + 10), 0);
        write16(SPU(o + 14), (uint16_t)((0x2000u + (uint32_t)v * 0x800u) / 8));
    }
    write16(SPU(0x188), 0xFFFF); write16(SPU(0x18A), 0x00FF);
    idle(100000);
}

static uint32_t offsetOf(int i) { return i < 36 ? 4u * (uint32_t)i : 430u + 4u * (uint32_t)(i - 36); }
#define PLACES 79

static void trial(char g, uint32_t tag, int i) {
    for (int k = 0; k < 16; k++) buf[k] = 0xEEEEEEEEu;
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
    for (int k = 0; k < 20000 && (read32(D4_CHCR) & 0x01000000); k++) { now(); }
    if (read32(D4_CHCR) & 0x01000000) {
        printf("X %c %x %d %x %x %x\n", g, (unsigned)tag, i, (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR));
        write32(D4_CHCR, 0);
    }
    cnt = 0xC000; write16(SPU(0x1AA), cnt);
    const uint16_t* h = (const uint16_t*)buf;
    printf("%c %x %d %u :", g, (unsigned)tag, i, (unsigned)(tA - tE));
    for (int k = 0; k < 32; k++) if (h[k] != (k ? data[k - 1] : 0xFFFF)) printf(" %d:%04x", k, h[k]);
    printf("\n");
    clk = 0; lastT = read16(T2_COUNT);                              /* the print took longer than the counter holds */
}

int main() {
    printf("\nspu/spu-unstdata\n");
    printf("The unstable SPU DMA read's bad halfword against the data: U value place e / R seed place e : halfword:value (only those not FFFFh-then-the-block). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);
    spuDelay = read32(0x1F801014);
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
    printf("D %08x\n", (unsigned)spuDelay);
    voicesSilent();
    {
        uint16_t vals[49]; int n = 0;
        vals[n++] = 0; vals[n++] = 0xFFFF;
        for (int b = 0; b < 16; b++) vals[n++] = (uint16_t)(1u << b);
        for (int b = 0; b < 16; b++) vals[n++] = (uint16_t)~(1u << b);
        uint32_t x = 0x2545F491u;
        while (n < 49) { x = x * 1664525u + 1013904223u; vals[n++] = (uint16_t)(x >> 16); }
        for (int vi = 0; vi < 49; vi++) {
            blockUniform(vals[vi]);
            for (int i = 0; i < PLACES; i++) trial('U', vals[vi], i);
        }
    }
    for (int i = 0; i < PLACES; i++)
        for (int j = 0; j < 8; j++) { const uint32_t s = (uint32_t)(i * 8 + j); blockRandom(s); trial('R', s, i); }
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    modeShown(0);
    write32(0x1F801014, spuDelay);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-unstdata: Done.\n");
    for (;;) VSync(0);
}
