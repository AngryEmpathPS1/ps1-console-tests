/*
 * cdrom/cd-dma3len5 - where does a DMA3's extra ~3 cycles every ~8 words step, and does it count words, RAM address or the
 * transfer? (2026-12-11, the CD session; the owner is AngryEmpath. An outside review's three noninvasive
 * tests, built as one program.)
 *
 * WHY. cd-dma3len / len2: a DMA3 costs ~start + w x L plus ~0.37 a word, in steps; len3: not fixed in the sector; len4: the count
 * restarts with every DMA. The CXD1199AQ datasheet (host interface p.11-12, pins p.15): the decoder has no wait / ready output to
 * the host (HDRQ only, and psxrev traces it unconnected on the PS1), so it cannot stall a DMA: the cost is on the CPU side - the
 * DMA sequencer (a group of words, then a re-entry cost) or the RAM write side (a page or staging boundary). experiments/cd7/
 * mk_dma3x.js fits 3 cycles every 8 words past 8; these rows say where each step falls and what it follows.
 *
 * WHAT IT DOES. A sector loaded (cd-dma3len's load, 512 words in mode 80h), then as many timed DMA3s out of it as fit (len3 / len4:
 * neither the sector position nor a DMA just before moves the cost); a new sector when the next item does not fit. Items, 4 rounds,
 * the order rotated each round:
 *  A - the dense staircase: L 1-40, 60-68, 124-132, 252-260, 504-512, at the BIOS's CD_DELAY (24 a word) and at 00020943h (40).
 *  S - the split: 32 words as a + b, a 1-15, the second DMA started as soon as the first's Busy clears; each DMA's own a and the
 *      whole (first store to second end). BIOS CD_DELAY.
 *  O - the destination shifted: L 9, 17, 33 at byte offsets 0, 4 ... 60 into a 4 KB-aligned buffer (the step moves with the
 *      address = RAM side; stays put = a count from CHCR).
 *  X - a 1 KB boundary crossed: L 17 starting k words (k 1-16) below the buffer's 1 KB mark.
 * Each DMA timed as cd-dma3len: Timer 2 before the CHCR store and 4 nops after it (the CPU waits out the DMA). Interrupts off, every
 * wait bounded (console rule 1), CD_DELAY restored; the ordinary command set only. Not done here: an AI's DMA5 control (needs an
 * expansion target that is safe on every console) and strobe capture (needs probes on the board).
 *
 * READ IT LIKE THIS. `A<w> L<len> o0: a a a a`, `O L<len> o<bytes>: ...`, `X L17 k<k>: ...`, `S <a>+<b>: a1/a2/t ...`. Raw
 * T(L+1) - T(L) on A tells whether a step lands before word 9 (a continuation cost, an AI's G8: 3 x floor((L-1)/8)) or after word 8
 * (a cost at a group's end). No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3len5 --disc --ntsc --frames=20000 --quiet=3000`.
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

static uint32_t buf[1024] __attribute__((aligned(4096)));
#define T2 ((volatile uint16_t *)0x1F801120u)
#define MADR3 ((volatile uint32_t *)0x1F8010B0u)
#define BCR3 ((volatile uint32_t *)0x1F8010B4u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
#define CD_DELAY 0x1F801018u
#define NROUND 4
#define MAXI 240

enum { KA = 0, KS, KO, KX };
struct Item { uint8_t kind, w40; uint16_t len, off, len2; };
struct Res { uint16_t a, b, t; uint8_t ok; };
static Item items[MAXI];
static Res res[MAXI][NROUND];
static int ni;

static void add(uint8_t kind, uint8_t w40, uint16_t len, uint16_t off, uint16_t len2) {
    if (ni < MAXI) { items[ni].kind = kind; items[ni].w40 = w40; items[ni].len = len; items[ni].off = off; items[ni].len2 = len2; ni++; }
}

// One DMA3 of len words to physical address m; a = cycles from before the CHCR store to 4 nops after it. 0 if Busy never clears.
static uint8_t __attribute__((noinline)) one(uint32_t m, uint32_t len, uint16_t &s, uint16_t &a) {
    *MADR3 = m; *BCR3 = len;
    s = *T2;
    *CHCR3 = 0x11000000u;
    __asm__ volatile(".set noreorder\nnop\nnop\nnop\nnop\n.set reorder" : : : "memory");
    const uint16_t e = *T2;
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    if (n >= 100000) { *CHCR3 = 0; return 0; }
    a = (uint16_t)(e - s);
    return 1;
}

int main() {
    printf("\ncdrom/cd-dma3len5\n");
    printf("DMA3s out of a loaded sector, timed one by one: A the staircase (L 1-40, 60-68, 124-132, 252-260, 504-512 at 24 and 40 a\n");
    printf("word), S 32 words split a+b, O the destination shifted 0-60 bytes (L 9/17/33), X a 1 KB mark crossed (L 17). 4 rounds.\n");
    printf("Needs a data disc. No assertions.\n\n");
    for (int w = 0; w < 2; w++) {
        for (int l = 1; l <= 40; l++) add(KA, w, l, 0, 0);
        for (int l = 60; l <= 68; l++) add(KA, w, l, 0, 0);
        for (int l = 124; l <= 132; l++) add(KA, w, l, 0, 0);
        for (int l = 252; l <= 260; l++) add(KA, w, l, 0, 0);
        for (int l = 504; l <= 512; l++) add(KA, w, l, 0, 0);
    }
    for (int a = 1; a <= 15; a++) add(KS, 0, a, 0, 32 - a);
    static const uint16_t OL[3] = { 9, 17, 33 };
    for (int k = 0; k < 3; k++) for (int o = 0; o < 64; o += 4) add(KO, 0, OL[k], o, 0);
    for (int k = 1; k <= 16; k++) add(KX, 0, 17, 1024 - 4 * k, 0);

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
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x, %d items, buffer %08x\n", i3, i2, sm, (unsigned)d0,
           (unsigned)read32(0x1F801020), ni, (unsigned)(uint32_t)buf);
    uint32_t lba = 300, fails = 0, loads = 0;
    const uint32_t base = (uint32_t)buf & 0x1FFFFFFF;
    for (int r = 0; r < NROUND; r++) {
        uint32_t rem = 0;
        for (int j = 0; j < ni; j++) {
            const int q = (j * 13 + 37 * r) % ni;
            const Item &it = items[q];
            Res &o = res[q][r];
            const uint32_t need = it.len + it.len2;
            if (need > rem) {
                write32(CD_DELAY, d0);
                const uint32_t f = load(lba++); loads++;
                if (f) { fails++; printf("load %u failed at step %u\n", (unsigned)(lba - 1), (unsigned)f); o.ok = 0; rem = 0; if (fails > 4) goto out; continue; }
                rem = 512;
            }
            rem -= need;
            write32(CD_DELAY, it.w40 ? 0x00020943u : d0);
            uint16_t s1, s2;
            if (it.kind == KS) {
                if (!one(base, it.len, s1, o.a)) { o.ok = 2; rem = 0; continue; }
                if (!one(base + 4 * it.len, it.len2, s2, o.b)) { o.ok = 2; rem = 0; continue; }
                o.t = (uint16_t)(s2 + o.b - s1);
            } else if (!one(base + it.off, it.len, s1, o.a)) { o.ok = 2; rem = 0; continue; }
            o.ok = 1;
        }
    }
out:
    write32(CD_DELAY, d0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("%u sectors loaded\n", (unsigned)loads);
    for (int i = 0; i < ni; i++) {
        const Item &it = items[i];
        if (it.kind == KA) printf("A%u L%u o0:", it.w40 ? 40u : 24u, (unsigned)it.len);
        else if (it.kind == KO) printf("O L%u o%u:", (unsigned)it.len, (unsigned)it.off);
        else if (it.kind == KX) printf("X L%u k%u:", (unsigned)it.len, (unsigned)((1024 - it.off) / 4));
        else printf("S %u+%u:", (unsigned)it.len, (unsigned)it.len2);
        for (int r = 0; r < NROUND; r++) {
            const Res &o = res[i][r];
            if (o.ok == 0) printf(" -"); else if (o.ok == 2) printf(" STUCK");
            else if (it.kind == KS) printf(" %u/%u/%u", (unsigned)o.a, (unsigned)o.b, (unsigned)o.t);
            else printf(" %u", (unsigned)o.a);
        }
        printf("\n");
    }
    printf("\ncdrom/cd-dma3len5: Done.\n");
    for (;;) {}
}
