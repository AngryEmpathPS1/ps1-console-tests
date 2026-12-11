/*
 * cdrom/cd-dma3len3 - where cd-dma3len's extra cost sits: in the sector (the decoder's buffer side) or in the transfer (the DMA side)
 * (2026-12-11, the CD session; main asked that the cost come from a part; the owner is AngryEmpath).
 *
 * WHY. cd-dma3len / cd-dma3len2 (STATUS "cd-dma3len / cd-dma3len2 on four consoles"): a DMA3 alone reads 16 + w x L to ~40 words, then
 * ~0.39-0.43 cycles a word more, in steps of ~7-8 every ~20 words, at both CD_DELAY settings - per word moved, not per time. The
 * parts left that could give it (psx-spx; no CXD1815 datasheet here): the decoder's host side (its fetch from the buffer SRAM into
 * the data port runs ahead of the host, then pays per bytes fetched) or the DMA controller (a cost per words it has moved). They part
 * on WHERE the steps fall: the buffer side's are fixed in the SECTOR, the DMA's fixed from the DMA's START.
 *
 * WHAT IT DOES. As cd-dma3len (a sector loaded; MADR/BCR; Timer 2; CHCR 11000000h; 4 nops; Timer 2; Busy polled), but first M bytes of
 * the sector are read by the CPU from the data port (1F801802h, byte loads), then the DMA moves L words. M 0, 32, 64, 128 bytes;
 * L 24-96 words in steps of 4; 3 rounds, the order rotated. The BIOS's CD_DELAY. Interrupts off, every wait bounded (console rule 1);
 * the ordinary command set only.
 *
 * READ IT LIKE THIS. `M<bytes> L<len>: a/b ...` per round. If the steps (the excess over 16 + w x L) sit at the same L for every M, the
 * DMA side; if they move to smaller L by M/4 words, the buffer side. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3len3 --disc --ntsc --frames=14000 --quiet=3000`.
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
#define NM 4
#define NL 19
#define NROUND 3
static const uint16_t MS[NM] = { 0, 32, 64, 128 };
static const uint16_t LENS[NL] = { 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96 };
struct Row { uint16_t a, b; uint8_t ok; };
static Row rows[NM][NL][NROUND];

static void __attribute__((noinline)) one(uint32_t m, uint32_t len, Row &r) {
    volatile uint8_t *D = (volatile uint8_t *)0x1F801802;
    idx(0);
    for (uint32_t i = 0; i < m; i++) (void)*D;
    const uint32_t a = (uint32_t)buf & 0x1FFFFFFF;
    *MADR3 = a; *BCR3 = len;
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
    printf("\ncdrom/cd-dma3len3\n");
    printf("M bytes of a sector read by the CPU, then one DMA3 of L words (24-96, step 4), M 0/32/64/128, 3 rounds; a = cycles to the\n");
    printf("timer read 4 nops after the CHCR store, b = to Busy seen clear. Needs a data disc. No assertions.\n\n");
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
        for (int j = 0; j < NM * NL; j++) {
            const int q = (j + 7 * r) % (NM * NL), mi = q / NL, k = q % NL;
            const uint32_t f = load(lba++);
            if (f) { fails++; printf("load %u failed at step %u\n", (unsigned)(lba - 1), (unsigned)f); rows[mi][k][r].ok = 0; if (fails > 4) goto out; continue; }
            one(MS[mi], LENS[k], rows[mi][k][r]);
        }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int mi = 0; mi < NM; mi++)
        for (int k = 0; k < NL; k++) {
            printf("M%u L%u:", (unsigned)MS[mi], (unsigned)LENS[k]);
            for (int r = 0; r < NROUND; r++) {
                const Row &o = rows[mi][k][r];
                if (o.ok == 0) printf(" -"); else if (o.ok == 2) printf(" STUCK"); else printf(" %u/%u", (unsigned)o.a, (unsigned)o.b);
            }
            printf("\n");
        }
    printf("\ncdrom/cd-dma3len3: Done.\n");
    for (;;) {}
}
