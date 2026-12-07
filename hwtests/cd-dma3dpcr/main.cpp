/*
 * cdrom/cd-dma3dpcr - what a DPCR store that turns channel 3 off does to a DMA3 already started out of the CD's FIFO (2026-12-07, the CD
 * session, for main's SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. Two of the 7001 scoreboard's r3 CD cases hold most of what is left of its CD error after land_cdpace: 900011-300 warm reads 10,129
 * where the core gives 1,578, 900013-309 cold 8,257 against 3,776 - and only in that one run each (the other run matches). Both have a
 * fuzz `dpcr` op right after a `dma3` op, and the fuzz's DPCR value never sets bit 15 (tools/fuzzall.js: & 07070777h | 08080888h), so it
 * turns DMA3 off. A probe that freezes a DMA3 whose channel is turned off mid-transfer, Busy held until DPCR turns it on again
 * (scratch/cd7/dpcrfreeze.patch), gives 10,116 and 8,244 - the later dma3Idle loops running out their 400 polls - but in BOTH runs. So
 * which DPCR stores freeze a transfer, and what turning it on again does, is the question. This test asks it a cycle at a time.
 *
 * WHAT IT DOES. The fuzz host's load (Setloc, ReadN, INT1, acknowledge, Want Data off then on, Pause, INT2), then rows: a 32-word DMA3
 * from the FIFO into RAM (filled with 5A5A5A5Ah first), MADR / BCR stored, Timer 2 read, CHCR stored, N nops, DPCR stored with bit 15
 * clear, Timer 2 read (e), CHCR polled at most 300 times for Busy (f, the polls), then BCR, MADR, CHCR and the words written read; then
 * DPCR stored with bit 15 set again, CHCR polled until Busy clears (bounded), the time (h) and the same registers and count again.
 *   V0 CHCR 11000000h (not chopped), V1 11220100h (chopped, 4-word pieces, 4-cycle CPU windows)
 *   N  0, 1, 2, 3, 4, 5, 6, 8, 12, 16, 32, 64, 128, 256, 512, 1024 nops (cached code in the warm run)
 * Each row runs twice back to back: C (its code fetched from RAM) and W (from the cache).
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1). Only the drive's normal commands.
 *
 * READ IT LIKE THIS. `V0 C N<n>: e <e> f <f>/<polls> moved <w> bcr <b> madr <m> chcr <c> | on: h <h> moved <w> bcr <b> madr <m>`, times
 * from the timer read before the CHCR store. A transfer the store froze shows polls 300, moved < 32 and Busy set until `on`; one it
 * did not, polls 0 and moved 32. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3dpcr --disc --ntsc --frames=6000 --quiet=3000`.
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
static const int NS[16] = { 0, 1, 2, 3, 4, 5, 6, 8, 12, 16, 32, 64, 128, 256, 512, 1024 };
static const uint32_t CHCRS[2] = { 0x11000000u, 0x11220100u };
static Row rows[2][2][16];   /* [variant][cold, warm][N] */
static uint32_t dOn, dOff, chcrV;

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
template <int N> static void __attribute__((noinline)) row(Row &r) {
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF, off = dOff, ch = chcrV;
    *MADR3 = m; *BCR3 = 32;
    const uint16_t s = *T2;
    *CHCR3 = ch;
    __asm__ volatile(".set noreorder\n.rept %0\nnop\n.endr\n.set reorder" : : "i"(N) : "memory");
    *DPCRR = off;
    r.e = (uint16_t)(*T2 - s);
    after(r, s);
}
typedef void (*RowFn)(Row &);
static const RowFn FR[16] = { row<0>, row<1>, row<2>, row<3>, row<4>, row<5>, row<6>, row<8>, row<12>, row<16>, row<32>, row<64>, row<128>, row<256>, row<512>, row<1024> };

int main() {
    printf("\ncdrom/cd-dma3dpcr\n");
    printf("A 32-word DMA3 out of the CD FIFO, DPCR's channel 3 turned off N nops after its CHCR store, then on again.\n");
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
    uint32_t lba = 500, used = 16, fails = 0;
    for (int v = 0; v < 2; v++)
        for (int k = 0; k < 16; k++)
            for (int w = 0; w < 2; w++) {
                if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                chcrV = CHCRS[v];
                FR[k](rows[v][w][k]); used++;
            }
out:
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int v = 0; v < 2; v++)
        for (int w = 0; w < 2; w++)
            for (int k = 0; k < 16; k++) {
                const Row &r = rows[v][w][k];
                printf("V%u %c N%u: e %u f %u/%u moved %u bcr %08x madr %06x chcr %08x | on: h %u moved %u bcr %08x madr %06x\n", v, w ? 'W' : 'C', NS[k],
                       r.e, r.f, r.polls, r.moved1, r.bcr1, r.madr1 & 0xFFFFFF, r.chcr1, r.h, r.moved2, r.bcr2, r.madr2 & 0xFFFFFF);
            }
    printf("\nDone.\n");
    for (;;) {}
}
