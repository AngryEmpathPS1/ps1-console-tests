/*
 * cdrom/cd-dma3edge - WHERE a CPU read gets in between the pieces of a chopped DMA3, read one cycle at a time (2026-12-11, the CD session,
 * main's go; the owner is AngryEmpath).
 *
 * WHY. Three models of the window between a chopped DMA3's pieces were fitted on hwtests/cd-dma3fill and each broke a held-out test
 * (STATUS "The cd-dma3fill E row traced", "The DMA3 bus grab is not CD_DMA_FREE"): on the 7001, fill's E-row Busy poll arrives 4
 * cycles after a 16-word piece with 5 left and waits for the transfer's end, while fill2's polls get in through 1-cycle CPU windows.
 * A sum cannot say where the edge is. This test puts ONE read at a chosen cycle after the CHCR store and prints what it saw.
 *
 * WHAT IT DOES. cd-dma3fill's load (Setloc / ReadN / INT1 / Want Data / Pause / INT2: a sector waits in the FIFO, the drive paused),
 * then rows: MADR / BCR (32 words) / CHCR stored, a register loop of n turns, then in a cache line of its own p nops (0 / 1: the
 * odd cycle) and one read of CHCR3 (the probe) and a Timer 2 read behind it, then Busy polled to its end (bounded). n slides the probe across the place
 * a piece ends and the next begins:
 *   G (the grab, any chop): n 0-8
 *   A 16-word pieces, 4-cycle CPU window (CHCR 11240100h): n 180-220 (the first window, ~400 cycles in)
 *   B 8-word pieces, 2-cycle CPU window (CHCR 11130100h): n 88-114 and 188-214 (the first and second windows)
 *   N no transfer (CHCR 00000000h: the stores' spacing, no DMA): n 0, 4, 8, 90, 100, 190, 200, 210 - the probe's own time per n
 * Each row two ways: E (only the probe's line evicted first: its fetch fills, as cd-dma3fill's E) and W (at once again: warm). Two
 * passes, the second printed (the first warms the host's code). Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md
 * console rule 1). Only the drive's normal commands.
 *
 * READ IT LIKE THIS. "A 200 1 W: t 412 v 11240100 f 826/1": t = Timer 2 (system clock) from just before the call to just after the
 * probe, v = the probe's CHCR3 (bit 24 = Busy), f = Busy seen clear / polls after the probe. A probe that gets in reads Busy at t near
 * its own time (N's t for that n); one that waits reads at the next piece's end (t jumps); one that waits to the transfer's end reads
 * not Busy. The edge per class is the last n that gets in. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3edge --disc --ntsc --frames=8000 --quiet=3000`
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
    if (cmd(0x02, loc, 3, 33868800u) != 3) return 1;   /* bounded at 1 s: the drive program may still be spinning up */
    if (cmd(0x06, 0, 0, 33868800u) != 3) return 2;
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
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
extern "C" { void ed0(uint32_t, uint32_t, uint32_t, uint32_t *); void ed1(uint32_t, uint32_t, uint32_t, uint32_t *); void ev0(); }

struct Item { char cls; uint16_t n; uint8_t p; uint32_t chcr; };
struct Row { uint16_t t, f, polls; uint32_t v; };
static Item items[400];
static Row rows[400][2];   /* [item][E, W] */
static int ni = 0;
static void add(char cls, int n0, int n1, uint32_t chcr) { for (int n = n0; n <= n1; n++) for (int p = 0; p < 2; p++) items[ni++] = { cls, (uint16_t)n, (uint8_t)p, chcr }; }

static void __attribute__((noinline)) row(const Item &it, int how, Row &r) {
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF;
    uint32_t out[2];
    if (how == 0) ev0();
    const uint16_t s = *T2;
    if (it.p) ed1(m, it.chcr, it.n, out); else ed0(m, it.chcr, it.n, out);
    r.t = (uint16_t)((uint16_t)out[1] - s); r.v = out[0];
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    if (n >= 100000) *CHCR3 = 0;
    r.f = (uint16_t)(*T2 - s); r.polls = (uint16_t)n;
}

int main() {
    printf("\ncdrom/cd-dma3edge\n");
    printf("One CHCR3 read slid across a chopped 32-word DMA3's piece boundaries (G grab, A 16/4, B 8/2, N no DMA); E probe line evicted, W warm.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    add('G', 0, 8, 0x11000000u); add('G', 0, 8, 0x11240100u);
    add('A', 180, 220, 0x11240100u);
    add('B', 88, 114, 0x11130100u); add('B', 188, 214, 0x11130100u);
    static const uint16_t NN[8] = { 0, 4, 8, 90, 100, 190, 200, 210 };
    for (int k = 0; k < 8; k++) for (int p = 0; p < 2; p++) items[ni++] = { 'N', NN[k], (uint8_t)p, 0x00000000u };
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    const uint32_t dpcr0 = read32(0x1F8010F0);
    write32(0x1F8010F0, dpcr0 | 0x00008000u);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x, DPCR %08x, %d items\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020), dpcr0, ni);
    uint32_t lba = 700, used = 16, fails = 0;
    for (int rep = 0; rep < 2; rep++)
        for (int i = 0; i < ni; i++)
            for (int how = 0; how < 2; how++) {
                const bool dma = items[i].chcr != 0;
                if (dma && used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                Row t; row(items[i], how, t); if (dma) used++;
                if (rep) rows[i][how] = t;   /* the first pass warms the host's own code; the second is printed */
            }
out:
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int i = 0; i < ni; i++)
        for (int how = 0; how < 2; how++) {
            const Row &r = rows[i][how];
            printf("%c %u %u %c: t %u v %08x f %u/%u\n", items[i].cls, items[i].n, items[i].p, "EW"[how], r.t, r.v, r.f, r.polls);
        }
    printf("\nDone.\n");
    for (;;) {}
}
