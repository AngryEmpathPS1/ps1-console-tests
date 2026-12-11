/*
 * cdrom/cd-dma3len - a DMA3 out of the CD FIFO, alone, by its length: 1 to 512 words (2026-12-11, the CD session; main's go after
 * the MDEC session's mdec-cddma; the owner is AngryEmpath).
 *
 * WHY. cd-dma3start and cd-dma3chop move 32 words (~790-802 cycles on the 7001, 1001, 9001, 7501-u2), and land_cdpace fits them as
 * CD_DMA_START + CD_DMA_FREE + 32 x cdWordCost() (24 a word under these BIOSes' CD_DELAY / COM_DELAY). mdec-cddma's control row (a
 * 512-word DMA3 alone, 7ee8b3f1e) reads 12,592-12,674 on the 7001 and 7501-u2 - ~24.55 a word against the 24 that fits 32 words -
 * and the core ~170 short. So something costs more the longer the transfer: per word, per block of words, or now and then (a DRAM
 * refresh, a FIFO refill). This test reads the end of one transfer at eleven lengths so the shape of the excess picks among them.
 *
 * WHAT IT DOES. Setmode 80h (2048-byte sectors, 512 words). Each row: one sector loaded into the buffer (Setloc, ReadN, INT1, Want
 * Data, Pause, INT2 - cd-dma3start's load), then MADR and BCR stored, Timer 2 read, CHCR 11000000h stored, 4 nops, Timer 2 read (a
 * read 4+ nops after the store waits for an unchopped transfer's end: cd-dma3start's N4+ rows), then CHCR polled until Busy clears
 * (bounded) and the timer read again. Lengths 1, 2, 4, 8, 16, 32, 64, 128, 256, 384, 512 words; 8 rounds, the order rotated by round.
 * The rest of each sector is left in the buffer; the next load's Want Data reset clears it. Interrupts off, the CD's flags polled
 * psx-spx's way, every wait bounded (CLAUDE.md console rule 1). Only the ordinary command set (Init, Setmode, Setloc, ReadN, Pause).
 *
 * READ IT LIKE THIS. `L<len> r<round>: a/b` - a = cycles from the timer read before the CHCR store to the one after the nops (the
 * transfer's end), b = to Busy seen clear. Excess = a - (start + len x 24): flat in len -> a fixed cost; growing in len -> a per-word
 * cost; growing in steps with a spread between rounds -> something taking cycles now and then. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3len --disc --ntsc --frames=8000 --quiet=3000`.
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
#define NL 11
#define NROUND 8
static const uint16_t LENS[NL] = { 1, 2, 4, 8, 16, 32, 64, 128, 256, 384, 512 };
struct Row { uint16_t a, b; uint8_t ok; };
static Row rows[NL][NROUND];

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
    printf("\ncdrom/cd-dma3len\n");
    printf("One DMA3 out of the CD FIFO, alone, by length (1-512 words), 8 rounds; per row a = cycles to the timer read 4 nops after\n");
    printf("the CHCR store (the transfer's end), b = to Busy seen clear. Needs a data disc. No assertions - compare against your emulator.\n\n");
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
    uint32_t lba = 300, fails = 0;
    for (int r = 0; r < NROUND; r++)
        for (int j = 0; j < NL; j++) {
            const int k = (j + 3 * r) % NL;
            const uint32_t f = load(lba++);
            if (f) { fails++; printf("load %u failed at step %u\n", (unsigned)(lba - 1), (unsigned)f); rows[k][r].ok = 0; if (fails > 4) goto out; continue; }
            one(LENS[k], rows[k][r]);
        }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int k = 0; k < NL; k++) {
        printf("L%u:", (unsigned)LENS[k]);
        for (int r = 0; r < NROUND; r++) {
            const Row &o = rows[k][r];
            if (o.ok == 0) printf(" -"); else if (o.ok == 2) printf(" STUCK"); else printf(" %u/%u", (unsigned)o.a, (unsigned)o.b);
        }
        printf("\n");
    }
    printf("\ncdrom/cd-dma3len: Done.\n");
    for (;;) {}
}
