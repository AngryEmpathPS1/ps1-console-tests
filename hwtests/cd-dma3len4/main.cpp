/*
 * cdrom/cd-dma3len4 - does the DMA3 head start come back with time (a decoder FIFO that refills while the host is idle) or with every
 * new DMA (a count from the DMA's start)? (2026-12-11, the CD session; the owner is AngryEmpath).
 *
 * WHY. cd-dma3len / len2: a DMA3 alone costs 16 + w x L to ~40 words, then ~0.4 cycles a word more in steps (per word, not per time).
 * cd-dma3len3: reading M bytes of the sector by CPU first moves nothing - the head start is not fixed in the sector. Two readings
 * remain: (F) a decoder-side FIFO / prefetch that runs ahead and refills while the host is idle (the CPU's slow byte reads let it
 * refill, so len3 could not see it); (D) a cost the DMA controller counts from each DMA's start. They part on two DMAs back to back:
 * (F) the second one starts with the FIFO drained - no head start - unless the gap between them is long enough to refill it;
 * (D) every DMA gets its head start, whatever the gap.
 *
 * WHAT IT DOES. A sector loaded (cd-dma3len's load), a first DMA3 of 96 words (well past the head start), Busy polled, then G
 * delay-loop turns (G 0, 4, 16, 64, 256 - each turn a few cycles; Timer 2 gives the gap actually taken), then a second DMA3 of L words
 * timed as cd-dma3len (Timer 2 read 4 nops after its CHCR store). L 16, 32, 48, 64, 96, 128; 3 rounds, the order rotated. The BIOS's
 * CD_DELAY. Interrupts off, every wait bounded (console rule 1); the ordinary command set only.
 *
 * READ IT LIKE THIS. `G<turns> L<len>: gap/a ...` - gap = cycles from the first DMA's Busy seen clear to the second's CHCR store, a =
 * the second DMA's end as cd-dma3len. Excess = a - (16 + 24 x L). (F): at small gaps the excess grows from the first words (~0.4 a
 * word from L16 on) and shrinks back to cd-dma3len's as the gap grows; (D): cd-dma3len's excess at every gap. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3len4 --disc --ntsc --frames=12000 --quiet=3000`.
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

static uint32_t buf[512];
#define T2 ((volatile uint16_t *)0x1F801120u)
#define MADR3 ((volatile uint32_t *)0x1F8010B0u)
#define BCR3 ((volatile uint32_t *)0x1F8010B4u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
#define CD_DELAY 0x1F801018u
#define NG 5
#define NL 6
#define NROUND 3
static const uint16_t GS[NG] = { 0, 4, 16, 64, 256 };
static const uint16_t LENS[NL] = { 16, 32, 48, 64, 96, 128 };
struct Row { uint16_t gap, a; uint8_t ok; };
static Row rows[NG][NL][NROUND];

static void __attribute__((noinline)) two(uint32_t g, uint32_t len, Row &r) {
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF;
    *MADR3 = m; *BCR3 = 96; *CHCR3 = 0x11000000u;
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    if (n >= 100000) { *CHCR3 = 0; r.ok = 2; return; }
    const uint16_t c = *T2;
    for (volatile uint32_t i = 0; i < g; i++) { }
    *MADR3 = m; *BCR3 = len;
    const uint16_t s = *T2;
    *CHCR3 = 0x11000000u;
    __asm__ volatile(".set noreorder\nnop\nnop\nnop\nnop\n.set reorder" : : : "memory");
    const uint16_t e = *T2;
    n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    if (n >= 100000) { *CHCR3 = 0; r.ok = 2; return; }
    r.gap = (uint16_t)(s - c); r.a = (uint16_t)(e - s); r.ok = 1;
}

int main() {
    printf("\ncdrom/cd-dma3len4\n");
    printf("A 96-word DMA3, a gap of G loop turns, then a DMA3 of L words (16-128), 3 rounds; per row gap = cycles from the first's\n");
    printf("Busy clear to the second's CHCR store, a = the second's end (timer 4 nops after its store). Needs a data disc. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x\n", i3, i2, sm, (unsigned)read32(CD_DELAY), (unsigned)read32(0x1F801020));
    uint32_t lba = 300, fails = 0;
    for (int r = 0; r < NROUND; r++)
        for (int j = 0; j < NG * NL; j++) {
            const int q = (j + 7 * r) % (NG * NL), gi = q / NL, k = q % NL;
            const uint32_t f = load(lba++);
            if (f) { fails++; printf("load %u failed at step %u\n", (unsigned)(lba - 1), (unsigned)f); rows[gi][k][r].ok = 0; if (fails > 4) goto out; continue; }
            two(GS[gi], LENS[k], rows[gi][k][r]);
        }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int gi = 0; gi < NG; gi++)
        for (int k = 0; k < NL; k++) {
            printf("G%u L%u:", (unsigned)GS[gi], (unsigned)LENS[k]);
            for (int r = 0; r < NROUND; r++) {
                const Row &o = rows[gi][k][r];
                if (o.ok == 0) printf(" -"); else if (o.ok == 2) printf(" STUCK"); else printf(" %u/%u", (unsigned)o.gap, (unsigned)o.a);
            }
            printf("\n");
        }
    printf("\ncdrom/cd-dma3len4: Done.\n");
    for (;;) {}
}
