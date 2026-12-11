/*
 * cdrom/cd-dma3len2 - cd-dma3len's DMA3 alone, on a fine length grid and at both CD_DELAY settings (24 and 40 clocks a word)
 * (2026-12-11, the CD session; the owner is AngryEmpath).
 *
 * WHY. cd-dma3len (0f1757e85; 7001 x2, 9001, 1001, alike): a DMA3 alone reads 16 + 24 x L exactly up to 16 words, then the best of 8
 * rounds runs over by +3 (32 words), +12 (64), +35 (128), +83 (256), +131 (384), +179 (512) - 0.375 a word from ~32 words on, the
 * rounds spread up to ~15 above it. Two readings fit: a per-word cost past a head start of ~32 words (a buffer that runs ahead, then
 * the feed's own rate), or DRAM refresh (~4 a period) hidden at first. They part at the games' CD_DELAY (00020943h, 40 a word under
 * COM_DELAY 00031125h; psx-spx "most games change it to 40 clks"): a per-word cost stays 0.375 a word, a per-time cost grows to ~0.62.
 * The fine grid (24-80 words, step 4) shows where the excess starts and whether it comes in steps (every K words) or smoothly.
 *
 * WHAT IT DOES. cd-dma3len's row (a sector loaded, MADR/BCR, Timer 2, CHCR 11000000h, 4 nops, Timer 2, Busy polled) at lengths
 * 24, 28, ... 80, 128, 256, 512 words, first with the BIOS's CD_DELAY (as found), then with 00020943h, 4 rounds each, the order
 * rotated; CD_DELAY restored before the end. Interrupts off, every wait bounded (console rule 1); the ordinary command set only.
 *
 * READ IT LIKE THIS. `D<delay> L<len>: a/b ...` per round, as cd-dma3len. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3len2 --disc --ntsc --frames=12000 --quiet=3000`.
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
#define NL 18
#define NROUND 4
static const uint16_t LENS[NL] = { 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 128, 256, 512 };
struct Row { uint16_t a, b; uint8_t ok; };
static Row rows[2][NL][NROUND];
static uint32_t delays[2];

static void __attribute__((noinline)) one(uint32_t len, Row &r) {
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF;
    *MADR3 = m; *BCR3 = len;
    const uint16_t s = *T2;
    *CHCR3 = 0x11000000u;
    __asm__ volatile(".set noreorder\nnop\nnop\nnop\nnop\n.set reorder" : : : "memory");
    const uint16_t e = *T2;
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    const uint16_t f = *T2;
    if (n >= 100000) *CHCR3 = 0;   /* still busy at the bound: stop it */
    r.a = (uint16_t)(e - s); r.b = (uint16_t)(f - s); r.ok = n < 100000 ? 1 : 2;
}

int main() {
    printf("\ncdrom/cd-dma3len2\n");
    printf("One DMA3 out of the CD FIFO, alone, 24-80 words step 4 and 128/256/512, at the BIOS's CD_DELAY and at 00020943h, 4 rounds;\n");
    printf("per row a = cycles to the timer read 4 nops after the CHCR store, b = to Busy seen clear. Needs a data disc. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    const uint32_t d0 = read32(CD_DELAY);
    delays[0] = d0; delays[1] = 0x00020943u;
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x\n", i3, i2, sm, (unsigned)d0, (unsigned)read32(0x1F801020));
    uint32_t lba = 300, fails = 0;
    for (int d = 0; d < 2; d++) {
        write32(CD_DELAY, delays[d]);
        for (int r = 0; r < NROUND; r++)
            for (int j = 0; j < NL; j++) {
                const int k = (j + 5 * r) % NL;
                const uint32_t f = load(lba++);
                if (f) { fails++; printf("load %u failed at step %u\n", (unsigned)(lba - 1), (unsigned)f); rows[d][k][r].ok = 0; if (fails > 4) goto out; continue; }
                one(LENS[k], rows[d][k][r]);
            }
    }
out:
    write32(CD_DELAY, d0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int d = 0; d < 2; d++)
        for (int k = 0; k < NL; k++) {
            printf("D%08x L%u:", (unsigned)delays[d], (unsigned)LENS[k]);
            for (int r = 0; r < NROUND; r++) {
                const Row &o = rows[d][k][r];
                if (o.ok == 0) printf(" -"); else if (o.ok == 2) printf(" STUCK"); else printf(" %u/%u", (unsigned)o.a, (unsigned)o.b);
            }
            printf("\n");
        }
    printf("\ncdrom/cd-dma3len2: Done.\n");
    for (;;) {}
}
