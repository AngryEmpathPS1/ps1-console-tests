/*
 * spu/spu-unstsweep - WHERE in the SPU's sample the unstable DMA read ORs a halfword, and WHAT it ORs (2026-12-09, the spu-fuzz
 * session, AngryEmpath's 7001 scoreboard)
 *
 * WHY. experiments/spuwgap/dmarv: r3's run-to-run memory fields are psx-spx's unstable SPU DMA read (1F801014h bits 24-27 = 0,
 * the BIOS's 200931E1h) - in a third of the landings every one-block read of a fuzz "dmar" op gets ONE halfword ORed with more
 * bits (halfword 4 or 16 of the block), and which third is "on" follows the SPU sample grid against the landing (48 of 48 runs,
 * two boots). The core has no such read. What it lacks: where in the sample the OR falls, and where its bits come from. The ORed
 * values (0 -> FFFEh, 5B70h -> 5B76h, 25A5h -> FDA5h ...) are no halfword of the core's sound RAM at that moment, and
 * spu-dmaread3's strays on eight consoles carry a mask of their own per console (7001: EFF0h-like, 9001: A300h).
 *
 * WHAT IT DOES. Interrupts off, sound muted, reverb off. Sound RAM 1000h-107Fh is zero (the block read), and 2000h-DFFFh holds
 * 24 voice regions of 800h bytes, every ADPCM block coded: its header 0 (the region's first block 0400h, loop start; its last
 * 0300h, loop end + repeat), halfword k (1-7) = 8000h | (block number & FFFh) << 3 | k - so an ORed value from a voice's fetch
 * names the block and the halfword. All 24 voices start at their region, volume 0, attack rate 7Fh (the envelope stays 0, so
 * the capture rings and the mix stay 0). Each trial is r3's dmar op as tools/fuzzall.js emits it - SPUCNT C000h, the transfer
 * address 1000h, SPUCNT C030h, D4_MADR, D4_BCR 1 block of 16 words, D4_CHCR 01000200h, no wait - started a swept time after
 * SPUSTAT bit 11's turn (a fixed point of the sample: the capture position crossing 200h), so 200 trials cover a sample (768
 * cycles) in steps of ~4. Five groups of 200: P voices keyed on at pitch 1000h; Z the same at pitch 0; X at pitch 3FFFh; O keyed
 * off (pitch 1000h); S as P with 1F801014h = 220931E1h (the stable read, a control). Lines:
 *   T g i e : h:v ...      trial i of group g; e = cycles from bit 11's turn being seen to the SPUCNT C000h write (Timer 2,
 *                          the CPU clock); then each halfword h (0-31) of the block read that
 *                          is not what a plain read gives (unstable: FFFFh at 0, zero after it; S: all zero), as h:value in hex
 * Every wait is bounded. No assertions.
 * THE RULE: run here first: `node hwtests/run.js spu-unstsweep`.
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

static void voices(uint16_t pitch, bool on) {
    for (int v = 0; v < 24; v++) {
        const uint32_t o = (uint32_t)v * 16;
        write16(SPU(o + 0), 0); write16(SPU(o + 2), 0);
        write16(SPU(o + 4), pitch);
        write16(SPU(o + 6), (uint16_t)((0x2000u + (uint32_t)v * 0x800u) / 8));
        write16(SPU(o + 8), 0x7F00);     /* attack shift 1Fh step 3: the envelope never rises */
        write16(SPU(o + 10), 0);
        write16(SPU(o + 14), (uint16_t)((0x2000u + (uint32_t)v * 0x800u) / 8));
    }
    if (on) { write16(SPU(0x188), 0xFFFF); write16(SPU(0x18A), 0x00FF); }
    else { write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF); }
    idle(20000);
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
    for (int k = 0; k < 32; k++) if (h[k] != ((k || g == 'S') ? 0 : 0xFFFF)) printf(" %d:%04x", k, h[k]);
    printf("\n");
    clk = 0; lastT = read16(T2_COUNT);                              /* the print took longer than the counter holds */
}

int main() {
    printf("\nspu/spu-unstsweep\n");
    printf("The unstable SPU DMA read swept over the sample: T group trial e : halfword:value (only those not FFFFh-then-zero; zero in S). No assertions.\n\n");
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
        for (uint32_t k = 0; k < 64; k++) p[k] = 0;
        fill(0x1000, 32);
        for (uint32_t base = 0x2000; base < 0xE000; base += 0x4000) {
            for (uint32_t k = 0; k < 8192; k++) {
                const uint32_t a = base + 2 * k, blk = a >> 4, j = (a >> 1) & 7, inReg = (a - 0x2000) & 0x7FF;
                uint16_t v;
                if (j) v = (uint16_t)(0x8000u | ((blk & 0xFFFu) << 3) | j);
                else v = inReg == 0 ? 0x0400 : inReg == 0x7F0 ? 0x0300 : 0;
                p[k] = v;
            }
            fill(base, 4096);
        }
    }
    write32(0x1F801014, spuDelay);
    printf("D %08x\n", (unsigned)spuDelay);
    voices(0x1000, true);
    for (int i = 0; i < 200; i++) trial('P', i);
    voices(0x0000, true);
    for (int i = 0; i < 200; i++) trial('Z', i);
    voices(0x3FFF, true);
    for (int i = 0; i < 200; i++) trial('X', i);
    voices(0x1000, true); voices(0x1000, false);
    for (int i = 0; i < 200; i++) trial('O', i);
    voices(0x1000, true);
    write32(0x1F801014, 0x220931E1u);
    for (int i = 0; i < 200; i++) trial('S', i);
    write32(0x1F801014, spuDelay);
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    modeShown(0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-unstsweep: Done.\n");
    for (;;) VSync(0);
}
