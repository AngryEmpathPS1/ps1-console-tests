/*
 * spu/spu-unststamp11b - THE VERNIER PROBE'S OWN READ TIME, AND THE OP'S, IN TWO CODE LAYOUTS (2026-12-22, the spu-fuzz session; SPU.dmaReadUnstable)
 *
 * WHY. The unstable read's bad halfword follows the op's time in the SPU sample. hwtests/spu-unststamp6 and 9 put the same bands at offsets ~38
 * apart on the 7001 (22 -> 10 at o 91 against 129) while v0.377.533 puts the same op ~80 apart; the op's code is byte-identical, only its
 * addresses (and so its I-cache aliasing against the nop slides) differ. Which layout does the core time wrong, and by how much?
 *
 * spu-unststamp10a / b (the 7001): the op's own time matches v0.377.533 within ~4 cycles in both layouts, so the band shift is in the
 * vernier's edge E: its probe reads SPUSTAT right after rf_align. Here every probe also reads Timer 2 right after that SPUSTAT read:
 * p = that read - the probe's target; printed on a P line (probe order) before V.
 * WHAT (as 10b). spu-unststamp9's trial at offsets 100 and 72, 20 trials each, every trial reading Timer 2 right after the CHCR write: d = that read
 * - the aligned target (tA). Layout b: 1,024 bytes of nops after slide(), moving rf_align and every C function against the slide.
 * Lines: V vernier; D o : d then the bad halfword, per trial; W re-check. No assertions.
 * PREDICTED (written before a console runs it): experiments/spuwgap/miss522/u11-forecast.md.
 * THE RULE: run here first: `node hwtests/run.js spu-unststamp11b`.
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
#define PERIOD 196608u

extern "C" void rf_align(volatile uint16_t *t2, uint32_t target);
extern "C" void slide(uint32_t n);
/* exactly n cycles of cached nops (n < 512): a jump into a 512-nop slide */
__asm__(
    ".text\n.set push\n.set noreorder\n.set noat\n"
    ".global slide\nslide:\n"
    "  la $t3, 2f\n  sll $t1, $a0, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "  .rept 512\n  nop\n  .endr\n"
    "2:\n  jr $ra\n  nop\n"
    "  .rept 256\n  nop\n  .endr\n"   /* layout b: 1,024 bytes after the slide move rf_align and every C function */
    ".set pop\n");
/* hwtests/rfr-anchor4's align, instruction for instruction: polls Timer 2 until the target is under 240 ahead, then jumps into a
 * 256-nop slide so it leaves at one Timer 2 value whatever the poll's phase (the slide and the poll cached) */
__asm__(
    ".text\n.set push\n.set noreorder\n.set noat\n"
    ".global rf_align\nrf_align:\n"
    "  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n"
    "  bltz $t1, 3f\n  nop\n"
    "  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    ".set pop\n");

static volatile uint16_t *const T2C = (volatile uint16_t *)T2_COUNT;
static uint32_t clk; static uint16_t lastT;
static inline uint32_t stamp(uint16_t t) { clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint32_t now() { return stamp(read16(T2_COUNT)); }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }
static void waitUntil(uint32_t t) { for (int i = 0; i < 2000000 && (int32_t)(t - now()) > 0; i++) {} }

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

/* 1 if a SPUSTAT read issued right after rf_align leaves at clk time t sees bit 11 turned against its value 300 cycles before */
static uint16_t PP[24]; static int np;
static int probeAt(uint32_t t) {
    waitUntil(t - 300);
    const uint16_t s0 = read16(SPU(0x1AE)) & 0x0800;
    waitUntil(t - 150);
    rf_align(T2C, t & 0xFFFF);
    const uint16_t s = read16(SPU(0x1AE)) & 0x0800;
    const uint16_t p1 = read16(T2_COUNT);
    if (np < 24) PP[np++] = (uint16_t)(p1 - (uint16_t)t);
    now();
    return s != s0;
}
static uint32_t E;                                                  /* a turn of bit 11, exact (clk); its Timer 2 value is every turn's */
/* the turn just past, exact: a coarse poll (clk stays whole while nothing prints), then the instant nearest it at the vernier's phase */
static uint32_t turnNow() { const uint32_t tb = edge(); return tb + (uint32_t)(int32_t)(int16_t)(uint16_t)((E - tb) & 0xFFFF); }

static uint32_t pat[4096] __attribute__((aligned(16)));
static uint32_t buf[16] __attribute__((aligned(16)));
#define TURNS 240
static volatile uint16_t *const TT = (volatile uint16_t *)0x1F800000u;   /* the scratchpad: 240 Timer 2 values, then 240 MADRs */
static volatile uint16_t *const MM = (volatile uint16_t *)0x1F800200u;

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

static uint32_t vread; static uint16_t T0, TA0;
static uint8_t RES[1500];
static int badOf() { const uint16_t* h = (const uint16_t*)buf; for (int k = 0; k < 32; k++) if (h[k] != (k ? 0 : 0xFFFF)) return k; return 255; }
static void trial(char g, int o, int k, bool show) {
    const bool reads = g == 'P';
    for (int k = 0; k < 16; k++) buf[k] = 0xEEEEEEEEu;
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    const uint16_t m0 = (uint16_t)read32(D4_MADR);
    const uint32_t tA = turnNow() + 1000u + (uint32_t)o;
    waitUntil(tA - 150);
    rf_align(T2C, tA & 0xFFFF);
    /* r3's dmar op (tools/fuzzall.js): sh SPUCNT C000h, the address, sh SPUCNT C030h, MADR, BCR, CHCR - nothing between */
    write16(SPU(0x1AA), 0xC000);
    write16(SPU(0x1A6), 0x1000 / 8);
    write16(SPU(0x1AA), 0xC030);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D4_BCR, (1u << 16) | 16);
    write32(D4_CHCR, 0x01000200u);
    T0 = read16(T2_COUNT); TA0 = (uint16_t)tA;
    if (!reads) { slide(500); slide(500); slide(150); }
    if (reads) { for (int k = 0; k < TURNS; k++) { TT[k] = read16(T2_COUNT); MM[k] = (uint16_t)read32(D4_MADR); } write16(SPU(0x1AA), 0xC000); vread = 0; }
    else if (g == 'T') { slide((uint32_t)k); write16(SPU(0x1AA), 0xC000); slide((uint32_t)(400 - k)); vread = 0; }
    else if (g == 'R') { slide((uint32_t)k); vread = read32(D4_MADR); slide((uint32_t)(400 - k)); write16(SPU(0x1AA), 0xC000); }
    else { slide(400); write16(SPU(0x1AA), 0xC000); vread = 0; }
    for (int k = 0; k < 1000; k++) __asm__ volatile("nop");
    uint32_t d = 0, gl = 0; int n = 0;

    if (reads) {
        uint32_t prevT = tA; uint16_t prevM = m0;
        for (int k = 0; k < TURNS; k++) {
            const uint32_t t = stamp(TT[k]);
            if (MM[k] != prevM) { if (!n) { d = prevT - tA; gl = t - prevT; } n++; prevM = MM[k]; }
            prevT = t;
        }
    }
    now();
    for (int k = 0; k < 20000 && (read32(D4_CHCR) & 0x01000000); k++) { now(); }
    if (read32(D4_CHCR) & 0x01000000) {
        printf("X %c %d %x %x %x\n", g, o, (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR));
        write32(D4_CHCR, 0);
    }
    cnt = 0xC000; write16(SPU(0x1AA), cnt);
    if (show) {
        const uint16_t* h = (const uint16_t*)buf;
        (void)d; (void)gl; (void)n;
        printf("T %c %d %d : %x |", g, o, k, (unsigned)(vread & 0xFFFF));
        for (int k = 0; k < 32; k++) if (h[k] != (k ? 0 : 0xFFFF)) printf(" %d:%04x", k, h[k]);
        printf("\n");
    }
    { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - (uint16_t)clk); lastT = t; }   /* the print outlasts the counter: */
}                                   /* clk loses whole wraps (each trial finds its turn again, turnNow) but its low half stays Timer 2 */

static void vernier() {
    const uint32_t tb = edge();
    uint32_t lo = tb - 64, hi = tb + 16; int probes = 0;
    uint32_t k = PERIOD;
    probeAt(lo + k); probeAt(hi + 2 * k); k += 2 * PERIOD;          /* warm the slide and the probe */
    const int a = probeAt(lo + k); k += PERIOD;
    const int b = probeAt(hi + k); k += PERIOD; probes = 2;
    if (a || !b) { printf("V %u %u %u - %d %d\n", (unsigned)tb, (unsigned)lo, (unsigned)hi, a, b); E = tb; return; }
    while (hi - lo > 1) { const uint32_t m = lo + (hi - lo) / 2; if (probeAt(m + k)) hi = m; else lo = m; k += PERIOD; probes++; }
    E = hi;
    printf("P"); for (int i = 0; i < np; i++) printf(" %u", (unsigned)PP[i]); printf("\n");
    printf("V %u %u %u %u %d\n", (unsigned)tb, (unsigned)lo, (unsigned)hi, (unsigned)E, probes);
}

/* the vernier re-checked: one cycle before a turn and at it, twice (0 1 0 1 = it holds), from a fresh coarse poll */
static void check() {
    probeAt(now() + 1000);                                          /* warm: a print evicts the probe (its first read 32 cycles late) */
    const uint32_t t = turnNow();
    const int a = probeAt(t + PERIOD - 1), b = probeAt(t + 2 * PERIOD), c = probeAt(t + 3 * PERIOD - 1), e = probeAt(t + 4 * PERIOD);
    printf("W %d %d %d %d\n", a, b, c, e);
}

int main() {
    printf("\nspu/spu-unststamp11b\n");
    printf("The unstable SPU DMA read's bad halfword against an op time exact to the cycle: V vernier, T group o : d g n | halfword:value, W re-check. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = lastT;                          /* clk's low half IS Timer 2: rf_align's target is t & FFFFh */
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
    vernier();
    check();
    trial('N', 0, 0, false); trial('T', 0, 0, false); trial('R', 0, 0, false);   /* warm the trial's code */
    /* each trial run twice, on two turns: the first unprinted, so the second's code is in the I-cache (a print evicts it) */
    const int PR[2] = { 100, 72 };
    for (int i = 0; i < 2; i++) {
        uint16_t dd[20]; uint8_t hb[20];
        for (int r = 0; r < 20; r++) { trial('N', PR[i], 0, false); dd[r] = (uint16_t)(T0 - TA0); hb[r] = (uint8_t)badOf(); }
        printf("D %d :", PR[i]);
        for (int r = 0; r < 20; r++) { printf(" %u/", (unsigned)dd[r]); if (hb[r] == 255) printf("--"); else printf("%02x", hb[r]); }
        printf("\n");
    }
    check();
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    modeShown(0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nspu/spu-unststamp11b: Done.\n");
    for (;;) VSync(0);
}
