/*
 * cdrom/cd-dma3bcr - how far a CHOPPED DMA3 out of the CD's data FIFO has got, read from its own BCR while it runs (2026-12-13, the CD
 * session; the owner is AngryEmpath).
 *
 * WHY. The fuzz scoreboard's r3 900014-308 on the SCPH-7001: a 22-word DMA3 chopped into 1-word pieces with 1-cycle CPU windows (CHCR
 * 11000100h), and a BCR read 364 cycles after the CHCR store (cold) reads 13 words still to go, 167 after it (warm) 18; an emulator that
 * paces the pieces at 24 + 5 + 1 cycles reads 10 and 17. Either the console's pieces run slower at small windows than at the windows
 * hwtests/cd-dma3chop measured (16-cycle windows at 1 word, 4 at 4, 32 at 8, 1 at 16), or the CPU's own bus accesses meanwhile (line
 * fills, CD register reads) push the pieces back. The fuzzer picks the piece size and the window each from 1-128 (tools/fuzzall.js
 * opCd), 64 pairs, and cd-dma3chop covers four.
 *
 * WHAT IT DOES. The fuzz host's own load (hwtests/fuzz-all main.cpp cdLoad; as cd-dma3chop), so a sector waits in the data FIFO with
 * the drive paused. Then rows: a 32-word DMA3 from the FIFO into RAM (MADR, BCR 32, CHCR 11000100h | piece 2^D << 16 | window 2^W << 20),
 * a wait of K turns of a loop, BCR and MADR read, Timer 2 read; then CHCR polled until Busy clears (bounded) and the time read again.
 *   D  0-5 (pieces of 1-32 words), W 0-7 (CPU windows of 1-128 cycles)
 *   A  the loop: 0 registers only (from the cache after the first pass), 1 an uncached RAM lw a turn (A0010000h), 2 a CD status lbu a turn
 *   K  0, 8, 24, 64, 160 turns
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1). Two passes over every row (the first fetches its
 * code from RAM).
 *
 * READ IT LIKE THIS. A line "P<pass> D<d> W<w> A<a>: left/moved/t ... | end" has, per K, the words BCR says are still to go, the words
 * MADR says moved, and t = cycles from before the CHCR store to after the reads; end = to Busy seen clear (the K 0 row's). A pace that
 * runs at one rate reads its words in proportion to t whatever A is; one the CPU's accesses push back reads fewer under A 1 / 2 at the
 * same t. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3bcr --disc --ntsc --frames=9000 --quiet=6000`.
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
#define ND 6
#define NW 8
#define NA 3
#define NK 5
static const uint32_t KS[NK] = { 0, 8, 24, 64, 160 };
struct Row { uint8_t left, moved; uint16_t t, end; };
static Row rows[2][ND][NW][NA][NK];

#define T2 0x1F801120u
static inline uint16_t t2() { return *(volatile uint16_t *)T2; }
static inline void spinR(uint32_t k) {
    if (!k) return;
    __asm__ volatile(".set noreorder\n1: bnez %0, 1b\n addiu %0, %0, -1\n.set reorder\n" : "+r"(k));
}
static inline uint32_t spinM(uint32_t k) {   /* one uncached RAM lw a turn */
    uint32_t v = 0;
    if (!k) return 0;
    __asm__ volatile(".set noreorder\n1: lw $t0, 0(%2)\n addiu %0, %0, -1\n bnez %0, 1b\n addu %1, %1, $t0\n.set reorder\n" : "+r"(k), "+r"(v) : "r"(0xA0010000u) : "t0");
    return v;
}
static inline uint32_t spinC(uint32_t k) {   /* one CD status lbu a turn */
    uint32_t v = 0;
    if (!k) return 0;
    __asm__ volatile(".set noreorder\n1: lbu $t0, 0(%2)\n addiu %0, %0, -1\n bnez %0, 1b\n addu %1, %1, $t0\n.set reorder\n" : "+r"(k), "+r"(v) : "r"(0x1F801800u) : "t0");
    return v;
}
static void one(int pass, int d, int w, int a, int k) {
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF;
    write32(0x1F8010B0, dst);
    write32(0x1F8010B4, 32);
    const uint32_t ch = 0x11000100u | ((uint32_t)d << 16) | ((uint32_t)w << 20), K = KS[k];
    uint32_t v = 0;
    const uint16_t s = t2();
    write32(0x1F8010B8, ch);
    if (a == 0) spinR(K); else if (a == 1) v = spinM(K); else v = spinC(K);
    const uint32_t bcr = *(volatile uint32_t *)0x1F8010B4u;
    const uint32_t madr = *(volatile uint32_t *)0x1F8010B0u;
    const uint16_t e = t2();
    sinkv = v;
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { }
    const uint16_t f = t2();
    Row &r = rows[pass][d][w][a][k];
    r.left = (uint8_t)(bcr & 0xFF);
    r.moved = (uint8_t)(((madr & 0xFFFFFF) - dst) >> 2);
    r.t = (uint16_t)(e - s);
    r.end = (uint16_t)(f - s);
}

int main() {
    printf("\ncdrom/cd-dma3bcr\n");
    printf("A 32-word chopped DMA3 out of the CD FIFO; BCR and MADR read after K loop turns; Timer 2 at the system clock.\n");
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
        for (int d = 0; d < ND; d++)
            for (int w = 0; w < NW; w++)
                for (int a = 0; a < NA; a++)
                    for (int k = 0; k < NK; k++) {
                        if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                        one(pass, d, w, a, k); used++;
                    }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int pass = 0; pass < 2; pass++)
        for (int d = 0; d < ND; d++)
            for (int w = 0; w < NW; w++)
                for (int a = 0; a < NA; a++) {
                    printf("P%u D%u W%u A%u:", pass, d, w, a);
                    for (int k = 0; k < NK; k++) { const Row &r = rows[pass][d][w][a][k]; printf(" %u/%u/%u", r.left, r.moved, r.t); }
                    printf(" | %u\n", rows[pass][d][w][a][0].end);
                }
    printf("\nDone.\n");
    for (;;) {}
}
