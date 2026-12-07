/*
 * cdrom/cd-dma3start - how soon after its CHCR store an unchopped DMA3 out of the CD's FIFO takes the bus from the CPU (2026-12-07,
 * the CD session, for main's SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3chop showed the 7001 running the CPU beside a DMA3, every bus access after an unchopped one waiting for its end.
 * But on the 7001 scoreboard (round r3) the host's end-of-case timer read, a few instructions after a case's last DMA3 store, sometimes
 * does NOT wait: 900010-309 reads 4,860 where a wait gives ~5,700 (one 34-word transfer), 900014-304 cold 4,399 / warm 5,742, 900012-301
 * cold 465 / warm 734 - a knife edge between the store and the transfer's first bus cycle. This test measures the edge.
 *
 * WHAT IT DOES. The fuzz host's own load (Setloc, ReadN, INT1, acknowledge, Want Data off then on, Pause, INT2), then rows of a 32-word
 * unchopped DMA3 from the FIFO into RAM, the CHCR store followed by N nops (cached code) and a Timer 2 read (system clock):
 *   A  MADR and BCR stored, Timer 2 read (the write queue empty), CHCR stored, N nops, Timer 2 read
 *   B  Timer 2 read, MADR, BCR and CHCR stored back to back (three stores queued, as the fuzz cases' dma3 op), N nops, Timer 2 read
 * then CHCR polled until Busy clears (bounded) and the timer read again. N 0-40. Each row runs twice back to back: C (its code fetched
 * from RAM, as a fuzz case's cold run) and W (from the cache, its warm run).
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. `A C: N<n> a/b ...`: a = cycles from the first timer read to the one after the nops, b = to Busy seen clear. A read
 * that beats the transfer reads N + a few; one that waits reads the transfer's end (~840). No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3start --disc --ntsc --frames=6000 --quiet=3000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static uint8_t bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { uint16_t t = readTimer(2); clk += (uint16_t)(t - lastT); lastT = t; return clk; }

static uint8_t waitInt(uint32_t limit) {
    const uint32_t t0 = now();
    for (;;) {
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) f = irqFlag();
        if (f) return f;
        if (now() - t0 > limit) return 0;
    }
}
static uint8_t cmd(uint8_t c, const uint8_t *p, int np, uint32_t limit = 3386880) {
    idx(0); for (int i = 0; i < np; i++) param(p[i]);
    idx(0); *CD1 = c;
    const uint8_t f = waitInt(limit);
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    return f;
}
static uint32_t load(uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t loc[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    if (cmd(0x02, loc, 3) != 3) return 1;
    if (cmd(0x06, 0, 0) != 3) return 2;
    if (waitInt(135476000u) != 1) return 3;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0); *CD3 = 0x00; *CD3 = 0x80;
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0);
    return (*CD0 & 0x40) ? 0 : 6;
}

static uint32_t buf[64];
#define T2 ((volatile uint16_t *)0x1F801120u)
#define MADR3 ((volatile uint32_t *)0x1F8010B0u)
#define BCR3 ((volatile uint32_t *)0x1F8010B4u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
struct Row { uint16_t a, b; };
static const int NS[16] = { 0, 1, 2, 3, 4, 6, 8, 10, 12, 14, 16, 20, 24, 28, 32, 40 };
static Row rows[2][2][16];   /* [variant][cold, warm][N] */

static uint16_t busyEnd() {
    for (uint32_t n = 0; (*CHCR3 & 0x01000000) && n < 100000; n++) { }
    return *T2;
}
template <int N> static void __attribute__((noinline)) rowA(Row &r) {
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF;
    *MADR3 = m; *BCR3 = 32;
    const uint16_t s = *T2;
    *CHCR3 = 0x11000000u;
    __asm__ volatile(".set noreorder\n.rept %0\nnop\n.endr\n.set reorder" : : "i"(N) : "memory");
    const uint16_t e = *T2;
    const uint16_t f = busyEnd();
    r.a = (uint16_t)(e - s); r.b = (uint16_t)(f - s);
}
template <int N> static void __attribute__((noinline)) rowB(Row &r) {
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF;
    const uint16_t s = *T2;
    *MADR3 = m; *BCR3 = 32; *CHCR3 = 0x11000000u;
    __asm__ volatile(".set noreorder\n.rept %0\nnop\n.endr\n.set reorder" : : "i"(N) : "memory");
    const uint16_t e = *T2;
    const uint16_t f = busyEnd();
    r.a = (uint16_t)(e - s); r.b = (uint16_t)(f - s);
}
typedef void (*RowFn)(Row &);
static const RowFn FA[16] = { rowA<0>, rowA<1>, rowA<2>, rowA<3>, rowA<4>, rowA<6>, rowA<8>, rowA<10>, rowA<12>, rowA<14>, rowA<16>, rowA<20>, rowA<24>, rowA<28>, rowA<32>, rowA<40> };
static const RowFn FB[16] = { rowB<0>, rowB<1>, rowB<2>, rowB<3>, rowB<4>, rowB<6>, rowB<8>, rowB<10>, rowB<12>, rowB<14>, rowB<16>, rowB<20>, rowB<24>, rowB<28>, rowB<32>, rowB<40> };

int main() {
    printf("\ncdrom/cd-dma3start\n");
    printf("A 32-word DMA3 out of the CD FIFO; Timer 2 read N nops after its CHCR store (A: queue empty, B: three stores queued).\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020));
    uint32_t lba = 300, used = 16, fails = 0;
    for (int v = 0; v < 2; v++)
        for (int k = 0; k < 16; k++)
            for (int w = 0; w < 2; w++) {
                if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                (v ? FB : FA)[k](rows[v][w][k]); used++;
            }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int v = 0; v < 2; v++)
        for (int w = 0; w < 2; w++) {
            printf("%c %c:", v ? 'B' : 'A', w ? 'W' : 'C');
            for (int k = 0; k < 16; k++) printf(" N%u %u/%u", NS[k], rows[v][w][k].a, rows[v][w][k].b);
            printf("\n");
        }
    printf("\nDone.\n");
    for (;;) {}
}
