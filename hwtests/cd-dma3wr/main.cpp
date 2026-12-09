/*
 * cdrom/cd-dma3wr - what a run of CPU STORES to each bus region does while a chopped DMA3 runs, by piece size and CPU window (2026-12-09,
 * the CD session, for the SCPH-7001 scoreboard; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3fill2 (958c3c5d9) and cd-dma3io (ce33afba9), the 7001 x3 each, settled line fills and reads between a chopped DMA3's
 * pieces: up to 8-word pieces let fills in, and any window takes a read. The emulator built on them (experiments/land_cdfill2.js) runs r4's
 * cold cases 300 cycles worse than without it, from cases with stores and DPCR writes behind short chops, which neither test asks. This one
 * asks: do stores (through the write queue) and a DPCR write get in the way reads do?
 *
 * WHAT IT DOES. The fuzz host's own load (Setloc, ReadN, INT1, acknowledge, Want Data off then on, Pause, INT2), then rows of a 64-word
 * DMA3 from the FIFO into RAM: MADR, BCR and the CHCR stored, then EIGHT stores to one region back to back (warm code) and a Timer 2 read,
 * then CHCR polled until Busy clears (bounded) and the timer read again. The regions: RAM through KSEG1 (sw 0 to a buffer of its own), the BIOS ROM (sb 0, ignored),
 * the SPU's main volume left (sh 0), the CD index register (sb 0), Timer 1's count (sh 0), DPCR (sw of its own value, DMA3 on), the
 * scratchpad (sw 0, no bus). The CHCRs: d0 c0, d2 c0, d2 c2, d3 c2, d4 c2, d2 c3 (2^d words a piece, 2^c cycles a window) and not chopped.
 * Interrupts off, the CD's flags polled, every wait bounded. No store reaches EXP1 (a cart's flash may sit there).
 *
 * READ IT LIKE THIS. `<region> <chcr>: a <a> f <f>/<polls>`: a = cycles from the first timer read to the one after the eight stores; f = to
 * Busy seen clear. Stores that wait for the transfer's end put a near f. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3wr --disc --ntsc --frames=8000 --quiet=3000`.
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

static uint32_t buf[96];
#define T2 ((volatile uint16_t *)0x1F801120u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
struct Row { uint16_t a, f, polls; uint8_t moved; };
#define NCH 7
#define NRG 7
static Row rows[NRG][NCH];
static const uint32_t CHCRS[NCH] = { 0x11000100u, 0x11020100u, 0x11220100u, 0x11230100u, 0x11240100u, 0x11320100u, 0x11000000u };
static uint32_t sink[8];   /* the RAM row stores here, through KSEG1 (0xA0010000 is this program's own code) */
static uint32_t ADDR[NRG] = { 0u, 0xBFC00000u, 0x1F801D80u, 0x1F801800u, 0x1F801110u, 0x1F8010F0u, 0x1F800000u };
static uint32_t VAL[NRG];   /* what each row stores: 0, but DPCR its own value (set in main) */
static const char *NAME[NRG] = { "ram", "bios", "spu", "cd", "timer", "dpcr", "spad" };
static const uint8_t WID[NRG] = { 0, 2, 1, 2, 1, 0, 0 };   /* sw, sb, sh, sb, sh, sw, sw */

static uint8_t moved() { uint8_t n = 0; for (int i = 0; i < 64; i++) if (((volatile uint32_t *)buf)[i] != 0x5A5A5A5Au) n++; return n; }
extern "C" { uint32_t ioW(uint32_t, uint32_t, uint32_t, uint32_t); uint32_t ioH(uint32_t, uint32_t, uint32_t, uint32_t); uint32_t ioB(uint32_t, uint32_t, uint32_t, uint32_t); }
typedef uint32_t (*IoFn)(uint32_t, uint32_t, uint32_t, uint32_t);
static const IoFn IO[3] = { ioW, ioH, ioB };
static void __attribute__((noinline)) row(int g, int k, Row &r) {
    for (int i = 0; i < 96; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF;
    (void)IO[WID[g]](m, 0, ADDR[g], VAL[g]);   /* CHCR 0 starts nothing: this call only puts the row's code in the I-cache (the host's own code between rows evicts it) */
    const uint16_t s = *T2;
    const uint16_t e = (uint16_t)IO[WID[g]](m, CHCRS[k], ADDR[g], VAL[g]);
    r.a = (uint16_t)(e - s);
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    r.f = (uint16_t)(*T2 - s); r.polls = (uint16_t)n; r.moved = moved();
}

int main() {
    printf("\ncdrom/cd-dma3wr\n");
    printf("A 64-word DMA3 out of the CD FIFO, chopped at 2^d words / 2^c cycles or not; eight stores to one region behind the CHCR store (warm).\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    const uint32_t dpcr0 = read32(0x1F8010F0);
    write32(0x1F8010F0, dpcr0 | 0x00008000u);
    VAL[5] = dpcr0 | 0x00008000u;
    ADDR[0] = ((uint32_t)sink & 0x1FFFFFFFu) | 0xA0000000u;
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x, DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020), dpcr0);
    uint32_t lba = 700, used = 8, fails = 0;
    for (int rep = 0; rep < 2; rep++)
        for (int g = 0; g < NRG; g++)
            for (int k = 0; k < NCH; k++) {
                if (used == 8) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                Row t; row(g, k, t); used++;
                if (rep) rows[g][k] = t;   /* the first pass warms the code; the second is printed */
            }
out:
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int g = 0; g < NRG; g++)
        for (int k = 0; k < NCH; k++) {
            const Row &r = rows[g][k];
            printf("%s %08x: a %u f %u/%u moved %u\n", NAME[g], CHCRS[k], r.a, r.f, r.polls, r.moved);
        }
    printf("\nDone.\n");
    for (;;) {}
}
