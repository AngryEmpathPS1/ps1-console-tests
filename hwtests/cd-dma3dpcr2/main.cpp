/*
 * cdrom/cd-dma3dpcr2 - cd-dma3dpcr's DPCR store in the fuzz op's own layout: when does it land before a DMA3 takes the bus (2026-12-07,
 * the CD session, for main's SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3dpcr (five consoles alike): a DPCR store turning channel 3 off stops a DMA3 only if it lands before the transfer takes
 * the bus - right behind the CHCR store, the write queue empty before it; one nop later it waits and stops nothing. experiments/land_cdgo.js
 * models that (the take 3 cycles after the CHCR write here). But the r3 cases it should explain, 900011-300 (froze warm, not cold) and
 * 900013-309 (froze cold, not warm), hold `sw MADR; lui; ori; sw BCR; lui; sw CHCR` then `lui; ori; sw DPCR` - the stores queued - and this
 * core lands their DPCR write 3 cycles after the CHCR write in both runs, on the edge. This test asks that layout a nop at a time.
 *
 * WHAT IT DOES. cd-dma3dpcr's load and rows, two layouts, unchopped 32-word DMA3, a Timer 2 read before them (the queue empty):
 *   F  the fuzz op's words: sw MADR; lui; ori; sw BCR; lui; sw CHCR; N nops; or; nop; sw DPCR (bit 15 clear)
 *   Q  three stores back to back: sw MADR; sw BCR; sw CHCR; N nops; sw DPCR
 *   N  0, 1, 2, 3, 4, 5, 6, 8; each row cold (C, code from RAM) then warm (W).
 * Then as cd-dma3dpcr: Timer 2 (e), Busy polled 300 times (f / polls), BCR, MADR, CHCR, words moved; DPCR on again, Busy's end (h).
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1). Only the drive's normal commands.
 *
 * READ IT LIKE THIS. `F W N<n>: e .. f ../<polls> moved <w> ...`: polls 300 and moved 0 = the store landed before the take. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3dpcr2 --disc --ntsc --frames=6000 --quiet=3000`.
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
#define DPCRR ((volatile uint32_t *)0x1F8010F0u)
struct Row { uint16_t e, f, polls, h; uint8_t moved1, moved2; uint32_t bcr1, madr1, chcr1, bcr2, madr2; };
static Row rows[2][2][8];   /* [layout F, Q][cold, warm][N] */
static uint32_t dOn, dOff;

static uint8_t moved() { uint8_t n = 0; for (int i = 0; i < 32; i++) if (((volatile uint32_t *)buf)[i] != 0x5A5A5A5Au) n++; return n; }
static void __attribute__((noinline)) after(Row &r, uint16_t s) {
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 300) n++;
    r.f = (uint16_t)(*T2 - s); r.polls = (uint16_t)n;
    r.bcr1 = *BCR3; r.madr1 = *MADR3; r.chcr1 = *CHCR3; r.moved1 = moved();
    *DPCRR = dOn;
    for (uint32_t k = 0; (*CHCR3 & 0x01000000) && k < 100000; k++) { }
    r.h = (uint16_t)(*T2 - s);
    r.bcr2 = *BCR3; r.madr2 = *MADR3; r.moved2 = moved();
}
template <int N> static void __attribute__((noinline)) rowF(Row &r) {   /* the fuzz's own words: sw MADR, lui/ori/sw BCR, lui/sw CHCR, (or/nop)/sw DPCR */
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF, off = dOff; uint32_t t;
    const uint16_t s = *T2;
    __asm__ volatile(".set noreorder\n"
        "sw %[m], 0xB0(%[b])\n lui %[t], 0\n ori %[t], %[t], 32\n sw %[t], 0xB4(%[b])\n lui %[t], 0x1100\n sw %[t], 0xB8(%[b])\n"
        ".rept %[n]\nnop\n.endr\n"
        "or %[t], %[o], $zero\n nop\n sw %[t], 0xF0(%[b])\n"
        ".set reorder" : [t] "=&r"(t) : [m] "r"(m), [o] "r"(off), [b] "r"(0x1F801000u), [n] "i"(N) : "memory");
    r.e = (uint16_t)(*T2 - s);
    after(r, s);
}
template <int N> static void __attribute__((noinline)) rowQ(Row &r) {   /* three stores queued back to back (MADR, BCR, CHCR), N nops, DPCR */
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF, off = dOff, bc = 32, ch = 0x11000000u;
    const uint16_t s = *T2;
    __asm__ volatile(".set noreorder\n"
        "sw %[m], 0xB0(%[b])\n sw %[bc], 0xB4(%[b])\n sw %[ch], 0xB8(%[b])\n"
        ".rept %[n]\nnop\n.endr\n"
        "sw %[o], 0xF0(%[b])\n"
        ".set reorder" : : [m] "r"(m), [bc] "r"(bc), [ch] "r"(ch), [o] "r"(off), [b] "r"(0x1F801000u), [n] "i"(N) : "memory");
    r.e = (uint16_t)(*T2 - s);
    after(r, s);
}
typedef void (*RowFn)(Row &);
static const int NS[8] = { 0, 1, 2, 3, 4, 5, 6, 8 };
static const RowFn FR[2][8] = { { rowF<0>, rowF<1>, rowF<2>, rowF<3>, rowF<4>, rowF<5>, rowF<6>, rowF<8> }, { rowQ<0>, rowQ<1>, rowQ<2>, rowQ<3>, rowQ<4>, rowQ<5>, rowQ<6>, rowQ<8> } };

int main() {
    printf("\ncdrom/cd-dma3dpcr\n");
    printf("A 32-word DMA3 out of the CD FIFO, DPCR's channel 3 off N nops after the CHCR store: F the fuzz op's own words, Q three stores queued.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    const uint32_t dpcr0 = read32(0x1F8010F0);
    dOn = dpcr0 | 0x00008000u; dOff = dOn & ~0x00008000u;
    write32(0x1F8010F0, dOn);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x, DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020), dpcr0);
    uint32_t lba = 600, used = 16, fails = 0;
    for (int v = 0; v < 2; v++)
        for (int k = 0; k < 8; k++)
            for (int w = 0; w < 2; w++) {
                if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                FR[v][k](rows[v][w][k]); used++;
            }
out:
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int v = 0; v < 2; v++)
        for (int w = 0; w < 2; w++)
            for (int k = 0; k < 8; k++) {
                const Row &r = rows[v][w][k];
                printf("%c %c N%u: e %u f %u/%u moved %u bcr %08x madr %06x chcr %08x | on: h %u moved %u bcr %08x madr %06x\n", v ? 'Q' : 'F', w ? 'W' : 'C', NS[k],
                       r.e, r.f, r.polls, r.moved1, r.bcr1, r.madr1 & 0xFFFFFF, r.chcr1, r.h, r.moved2, r.bcr2, r.madr2 & 0xFFFFFF);
            }
    printf("\nDone.\n");
    for (;;) {}
}
