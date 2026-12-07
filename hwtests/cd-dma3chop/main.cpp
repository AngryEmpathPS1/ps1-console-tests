/*
 * cdrom/cd-dma3chop - what a CHOPPED DMA3 out of the CD's data FIFO holds up, and for how long (2026-12-07, the CD session, for
 * main's SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. The 7001 scoreboard r3 (experiments/fuzz-all/scoreboard/r3) has 50 CD cases and none inside the console's spread. The
 * cases whose core time is 300-1,500 cycles long all hold a chopped DMA3 (CHCR bit 8), and on the emulator a probe that halts
 * the CPU for the transfer's FIRST DMA window only (the core halts it for every word) brings four of them to within 25 cycles
 * (scratch/cd7/cdchop.patch: 900012-305 917 -> 5, 900013-306 1,269 -> -3, 900012-304 714 -> 14, 900011-304 1,204 -> -82) and
 * sends others 400-1,100 short where a DMA register, an MDEC start or a read on the CD's side of the bus follows the chop - those
 * wait on the console. Waiting them to the channel's Busy end overshoots (scratch/cd7/cdwait.patch: 900014-308 +449). The fuzz
 * cases mix too much to say WHAT waits and UNTIL WHEN. This test asks one access at a time.
 *
 * WHAT IT DOES. The fuzz host's own load (hwtests/fuzz-all main.cpp cdLoad: Setloc, ReadN, the INT1, acknowledge, Want Data off
 * then on, Pause, its INT2; double speed as the host sets it), so a sector waits in the data FIFO with the drive paused. Then
 * rows: a 32-word DMA3 from the FIFO into RAM (MADR, BCR 32, CHCR), a delay loop of K iterations in registers, ONE access of a
 * kind, and Timer 2 (system clock) read after it; then CHCR polled until Busy clears (bounded) and the time read again.
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *   CHCR  11000000h (not chopped), 11400100h (1-word windows, 16-cycle CPU windows: psx-spx's "chopped, rarely used"),
 *         11220100h (4 / 4), 11530100h (8 / 32), 11040100h (16 / 1)
 *   K     0, 40, 160 loop iterations (two instructions each, from the cache after the first pass)
 *   kind  0 none, 1 RAM lw (uncached), 2 BIOS ROM lw, 3 SPU status lhu, 4 CD status lbu, 5 DMA3 CHCR lw, 6 DMA2 MADR lw,
 *         7 DPCR lw, 8 DMA2 MADR sw, 9 SPU voice 23 volume sh (0), 10 Timer 1 lhu, 11 GPUSTAT lw, 12 MDEC status lw
 * Two passes over every row (the first fetches its code from RAM). 32 words a row, 16 rows a sector, the next sector loaded after.
 *
 * READ IT LIKE THIS. A chop P K kind a b: a = cycles from before the CHCR store to after the access, b = to Busy seen clear.
 * An access that does not wait reads like kind 0 at the same K plus its own cost; one that waits for the channel reads b or
 * near it. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3chop --disc --ntsc --frames=6000 --quiet=3000`.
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

/* Timer 2 at the system clock, unwrapped in software for the long waits */
static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { uint16_t t = readTimer(2); clk += (uint16_t)(t - lastT); lastT = t; return clk; }

/* psx-spx's polling: a first 1 or 4 read again before acting on it (console rule 1); 0 on a timeout */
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
/* the fuzz host's load: 0, or the step that failed */
static uint32_t load(uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t loc[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    if (cmd(0x02, loc, 3) != 3) return 1;
    if (cmd(0x06, 0, 0) != 3) return 2;
    if (waitInt(135476000u) != 1) return 3;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0); *CD3 = 0x00; *CD3 = 0x80;              /* Want Data, after the INT1's acknowledge */
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0);
    return (*CD0 & 0x40) ? 0 : 6;
}

static uint32_t buf[64];
static volatile uint32_t sinkv;
static const uint32_t CHCRS[5] = { 0x11000000u, 0x11400100u, 0x11220100u, 0x11530100u, 0x11040100u };
static const uint32_t KS[3] = { 0, 40, 160 };
struct Row { uint16_t a, b; };
static Row rows[2][5][3][13];

#define T2 0x1F801120u
static inline uint16_t t2() { return *(volatile uint16_t *)T2; }
static inline void spin(uint32_t k) {
    if (!k) return;
    __asm__ volatile(".set noreorder\n1: bnez %0, 1b\n addiu %0, %0, -1\n.set reorder\n" : "+r"(k));
}
static void one(int pass, int c, int k, int kind) {
    write32(0x1F8010B0, (uint32_t)buf & 0x1FFFFFFF);
    write32(0x1F8010B4, 32);
    uint32_t v = 0;
    const uint32_t ch = CHCRS[c], K = KS[k];
    const uint16_t s = t2();
    write32(0x1F8010B8, ch);
    spin(K);
    switch (kind) {
        case 1: v = *(volatile uint32_t *)0xA0010000u; break;
        case 2: v = *(volatile uint32_t *)0xBFC00000u; break;
        case 3: v = *(volatile uint16_t *)0x1F801DAEu; break;
        case 4: v = *(volatile uint8_t *)0x1F801800u; break;
        case 5: v = *(volatile uint32_t *)0x1F8010B8u; break;
        case 6: v = *(volatile uint32_t *)0x1F8010A0u; break;
        case 7: v = *(volatile uint32_t *)0x1F8010F0u; break;
        case 8: *(volatile uint32_t *)0x1F8010A0u = 0; break;
        case 9: *(volatile uint16_t *)0x1F801D70u = 0; break;
        case 10: v = *(volatile uint16_t *)0x1F801110u; break;
        case 11: v = *(volatile uint32_t *)0x1F801814u; break;
        case 12: v = *(volatile uint32_t *)0x1F801824u; break;
        default: break;
    }
    const uint16_t e = t2();
    sinkv = v;
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { }
    const uint16_t f = t2();
    rows[pass][c][k][kind].a = (uint16_t)(e - s);
    rows[pass][c][k][kind].b = (uint16_t)(f - s);
}

int main() {
    printf("\ncdrom/cd-dma3chop\n");
    printf("A 32-word DMA3 out of the CD FIFO, chopped or not, then one access after K loop turns; Timer 2 at the system clock.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;                                 /* CD interrupts masked: polled */
    ackAll();
    const uint16_t prev = initTimer(2, 0);            /* the system clock */
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);   /* DMA3 on */
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020));
    uint32_t lba = 100, used = 16, fails = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int c = 0; c < 5; c++)
            for (int k = 0; k < 3; k++)
                for (int kind = 0; kind < 13; kind++) {
                    if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                    one(pass, c, k, kind); used++;
                }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int pass = 0; pass < 2; pass++)
        for (int c = 0; c < 5; c++)
            for (int k = 0; k < 3; k++) {
                printf("P%u %08x K%3u:", pass, CHCRS[c], KS[k]);
                for (int kind = 0; kind < 13; kind++) printf(" %u/%u", rows[pass][c][k][kind].a, rows[pass][c][k][kind].b);
                printf("\n");
            }
    printf("\nDone.\n");
    for (;;) {}
}
