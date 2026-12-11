/*
 * mdec/mdec-rstcold - does the MDEC reset's deaf window count from the reset store's ISSUE or from its BUS WRITE, and does an
 * instruction fill asked for after a held I/O store pass it? (2026-12-10, the MDEC session for cold-io; main's ask)
 *
 * WHY. hwtests/mdec-time's DC-only 24 bpp row: the reset and the enable stores (mdec_ctrl called twice, a return between) issue
 * 9 cycles apart. 38 console logs on nine models keep the enable; this core loses it at some starts (experiments/coldio/brrm-mdec/
 * R.md: the reset is a held I/O store, the return's target fill is asked for before it goes out, the store goes behind the fill
 * and lands 2 cycles before the enable, inside MDEC_RESET_CYCLES 7, mdec-reset2 / 4). Two shapes keep it:
 *   (a) a held I/O store goes out before a fill asked for after it issued (the window still counts from the bus write);
 *   (b) the window counts from the store's issue, not its bus write.
 * mdec-reset2 / 4 / 7 cannot part them (cached nops: issue = write). This does, three ways:
 *   W  the reset, then a jump into a slide of cached nops, the enable: issue gap 2 + N (mdec-reset4's shape; the control).
 *   U  the same, then a jump to the enable placed at an UNCACHED (KSEG1) address: every try fetches it from RAM.
 *   L  the same, then a jump to the enable at a CACHED address whose line was evicted just before the call (a routine at the same
 *      cache index 4 KB multiples away is called first): every try has a line fill between the two stores.
 *   L2 the jump to the evicted line straight behind the reset, the slide after it: the fill asked while the reset may still be
 *      held.
 *   FW, FL  W and L2 with the BIOS FlushCache before every try: the reset issued from cold code, every line a fill - mdec-time's
 *      case (its reset follows a return through cold code).
 *   PL1-3  d SPU stores, the reset (held behind them), then at once the jump to an evicted line, the slide, the enable: the fill is
 *      asked while the reset is held. (a): the reset goes out first, the row as P; this core: the fill passes it.
 *   P  d = 1, 2, 3 SPU stores (reverb output volume L, 0) just before the reset: the reset's bus write waits behind them in the
 *      write queue while its issue does not move.
 * FORECAST (STATUS "mdec-rstcold"): W turns on at the same N under every shape. L: this core loses more N than W (the fill passes
 * the held store), (a) and (b) as W less the jump and fill's own cycles. P: (b) as W (the issue is what counts); a bus-write window -
 * this core and (a) - loses N until the enable's write is 7 past the reset's, later by the SPU stores' queue time.
 *
 * WHAT IT DOES. Each row: N 0 to 31, 8 tries each (the first 2 dropped: they warm the cache), MDEC reset and settled before each
 * try; after the call, 800 cycles, a table command (40000001h), and status bit 28 (data-in request) says the enables were kept.
 * READ IT LIKE THIS. 32 digits a row, N left to right: how many of 6 tries kept the enable. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR     0x1F8010F0u
#define CHCR0    0x1F801088u
#define MDEC0    0x1F801820u
#define MDEC1    0x1F801824u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitCycles(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

#define REGS ".set push\n.set noreorder\n lui $t0, 0x1F80\n lui $t1, 0x8000\n lui $t2, 0x6000\n la $t4, 1f\n subu $t4, $t4, %[k]\n"
#define SLIDE "sw $t1, 0x1824($t0)\n jr $t4\n nop\n .rept 32\n nop\n .endr\n1:\n"
#define CLOBBER "t0", "t1", "t2", "t3", "t4", "t5", "memory"

__attribute__((noinline, aligned(32))) static void goW(uint32_t n) {
    __asm__ volatile(REGS SLIDE "sw $t2, 0x1824($t0)\n .set pop\n" : : [k] "r"(n * 4) : CLOBBER);
}
/* the enable at the KSEG1 alias of label 2; back to cached code at 3 */
__attribute__((noinline, aligned(32))) static void goC(uint32_t n) {
    __asm__ volatile(REGS "la $t5, 2f\n lui $t3, 0x2000\n or $t5, $t5, $t3\n la $t3, 3f\n" SLIDE
                     "jr $t5\n nop\n2:\n sw $t2, 0x1824($t0)\n jr $t3\n nop\n3:\n .set pop\n" : : [k] "r"(n * 4) : CLOBBER);
}
__attribute__((noinline, aligned(32))) static void goP1(uint32_t n) {
    __asm__ volatile(REGS "sh $zero, 0x1D84($t0)\n" SLIDE "sw $t2, 0x1824($t0)\n .set pop\n" : : [k] "r"(n * 4) : CLOBBER);
}
/* the enable at a CACHED address whose line was evicted before the call (L: rc_target, first word of its line) */
__attribute__((noinline, aligned(32))) static void goL(uint32_t n) {
    __asm__ volatile(REGS "la $t5, rc_target\n" SLIDE
                     "jr $t5\n nop\n .align 4\n.global rc_target\nrc_target:\n sw $t2, 0x1824($t0)\n .set pop\n" : : [k] "r"(n * 4) : CLOBBER);
}
/* the jump to an evicted line straight behind the reset (L2: rc_target2 holds the jump into the warm slide) - the reset's bus
 * write still pending when the fill is asked for, as in experiments/coldio/brrm-mdec/R.md */
__attribute__((noinline, aligned(32))) static void goL2(uint32_t n) {
    __asm__ volatile(REGS "la $t5, rc_target2\n sw $t1, 0x1824($t0)\n jr $t5\n nop\n .align 4\n.global rc_target2\nrc_target2:\n jr $t4\n nop\n"
                     " .rept 32\n nop\n .endr\n1:\n sw $t2, 0x1824($t0)\n .set pop\n" : : [k] "r"(n * 4) : CLOBBER);
}
/* PL: d SPU stores, the reset (held behind them), the jump to an evicted line (rc_target3), the slide: the fill asked while the
 * reset is still held - (a) puts the reset out first, this core lets the fill pass it */
#define GOPL(NAME, SPU, LBL) __attribute__((noinline, aligned(32))) static void NAME(uint32_t n) { \
    __asm__ volatile(REGS "la $t5, " LBL "\n" SPU " sw $t1, 0x1824($t0)\n jr $t5\n nop\n .align 4\n.global " LBL "\n" LBL ":\n jr $t4\n nop\n" \
                     " .rept 32\n nop\n .endr\n1:\n sw $t2, 0x1824($t0)\n .set pop\n" : : [k] "r"(n * 4) : CLOBBER); }
GOPL(goPL1, "sh $zero, 0x1D84($t0)\n", "rc_target3")
GOPL(goPL2, "sh $zero, 0x1D84($t0)\n sh $zero, 0x1D84($t0)\n", "rc_target4")
GOPL(goPL3, "sh $zero, 0x1D84($t0)\n sh $zero, 0x1D84($t0)\n sh $zero, 0x1D84($t0)\n", "rc_target5")
extern "C" char rc_target[], rc_target2[], rc_target3[], rc_target4[], rc_target5[];
typedef void (*Fn)();
static Fn evictor, evictor2, evPL[3];
/* a jr ra at the same cache index as the target, in free RAM 4 KB multiples away: calling it fills that index with its own line */
static Fn makeEvictor(const char* target, uint32_t base) {
    uint32_t* const e = (uint32_t*)(base | ((uint32_t)target & 0xFF0u));
    e[0] = 0x03E00008u; e[1] = 0; e[2] = 0; e[3] = 0;
    return (Fn)e;
}
static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
__attribute__((noinline, aligned(32))) static void goP2(uint32_t n) {
    __asm__ volatile(REGS "sh $zero, 0x1D84($t0)\n sh $zero, 0x1D84($t0)\n" SLIDE "sw $t2, 0x1824($t0)\n .set pop\n" : : [k] "r"(n * 4) : CLOBBER);
}
__attribute__((noinline, aligned(32))) static void goP3(uint32_t n) {
    __asm__ volatile(REGS "sh $zero, 0x1D84($t0)\n sh $zero, 0x1D84($t0)\n sh $zero, 0x1D84($t0)\n" SLIDE "sw $t2, 0x1824($t0)\n .set pop\n"
                     : : [k] "r"(n * 4) : CLOBBER);
}

static void prepare() {
    write32(CHCR0, 0);
    write32(MDEC1, 0x80000000u);
    waitCycles(600);
}

static const int TRIES = 8, DROP = 2, ROWS = 12, NS = 32;
static uint8_t kept[ROWS][NS];

int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-rstcold\n");
    printf("The MDEC reset's window behind a fill (C) and behind queued SPU stores (P1-P3), against cached nops (W).\n");
    printf("N 0 to 31 left to right: how many of 6 tries kept the enable. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x8u);
    const uint16_t rv = read16(0x1F801D84u);
    evictor = makeEvictor(rc_target, 0x80180000u);
    evictor2 = makeEvictor(rc_target2, 0x80190000u);
    evPL[0] = makeEvictor(rc_target3, 0x801A0000u); evPL[1] = makeEvictor(rc_target4, 0x801B0000u); evPL[2] = makeEvictor(rc_target5, 0x801C0000u);
    flushCache();
    for (int r = 0; r < ROWS; r++)
        for (int n = 0; n < NS; n++)
            for (int i = 0; i < TRIES; i++) {
                prepare();
                if (r == 5) evictor();
                if (r == 6) evictor2();
                if (r == 7 || r == 8) flushCache();
                if (r >= 9) evPL[r - 9]();
                switch (r) { case 0: goW(n); break; case 1: goC(n); break; case 2: goP1(n); break; case 3: goP2(n); break; case 4: goP3(n); break;
                             case 5: goL(n); break; case 6: goL2(n); break; case 7: goW(n); break; case 8: goL2(n); break;
                             case 9: goPL1(n); break; case 10: goPL2(n); break; default: goPL3(n); }
                waitCycles(800);
                write32(MDEC0, 0x40000001u);
                if (i >= DROP && (read32(MDEC1) & (1u << 28))) kept[r][n]++;
            }
    write16(0x1F801D84u, rv);
    write32(MDEC1, 0x80000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();

    static const char* NAMES[ROWS] = { "W  cached nops      ", "U  uncached target  ", "P1 1 SPU store first", "P2 2 SPU stores     ",
                                       "P3 3 SPU stores     ", "L  evicted line     ", "L2 reset, evicted   ", "FW W all cold       ",
                                       "FL L2 all cold      ", "PL1 SPU, rst, evict ", "PL2                 ", "PL3                 " };
    for (int r = 0; r < ROWS; r++) {
        printf("%s ", NAMES[r]);
        for (int n = 0; n < NS; n++) printf("%d", kept[r][n]);
        printf("\n");
    }
    printf("\nmdec/mdec-rstcold: Done.\n");
    for (;;) VSync(0);
}
