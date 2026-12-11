/*
 * cdrom/cd-dma3phase - does a chopped DMA3's piece length depend on WHEN it starts against a clock the DMA carries from row to row?
 * (2026-12-11, the CD session, main's go; the owner is AngryEmpath.)
 *
 * WHY. hwtests/cd-dma3edge read the window between DMA3's pieces one cycle at a time: the edges sit where the model puts them to a
 * cycle or two, but with holes and islands a few cycles wide that move from row to row and boot to boot while their span stays the
 * same on five consoles (STATUS "cd-dma3edge's ragged edges drawn", "The ragged DMA3 edge, fresh eyes"). DRAM refresh, a shorter
 * CPU window, and a shorter window for on-chip reads were each rejected by measurement. What is left is a hidden state carried from
 * one DMA to the next - a slower clock the CD port's words wait on, or the FIFO's own timing. This test makes that state visible:
 * every DMA starts a CHOSEN number of cycles after the previous one ended.
 *
 * WHAT IT DOES. cd-dma3edge's load (Setloc / ReadN / INT1 / Want Data / Pause / INT2: a sector waits in the FIFO, the drive paused),
 * then one sector's 16 rows of 32 words back to back in one routine (rows.s): MADR / BCR, a spacer of exactly k cycles, Timer 2
 * (s), the CHCR store, five Timer 2 reads in a row (the first gets in before the DMA takes the bus, then each takes the next CPU
 * window or the end; the last always waits for the end). Row 0 follows the load (its start is free); rows 1-15 start a fixed
 * time + k after the row before ended. Classes:
 *   U unchopped (CHCR 11000000h): d1 before the grab, d2 = the whole transfer
 *   A 16-word pieces, 4-cycle CPU window (11240100h): d1 before the grab, d2 = the first window, d3 = the end
 *   B 8-word pieces, 2-cycle CPU window (11130100h): d1 before the grab, d2-d4 the windows, d5 the end
 *   N no transfer (CHCR 0): the instrument's own times
 * and four spacer tables per class: K0 k = row (0-15), K1 k = 16 + row, K2 k = 0 every row, K3 k = 5 every row. Each (class, table)
 * gets four sectors, interleaved. Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1). Only the
 * drive's normal commands.
 *
 * READ IT LIKE THIS. "A K0 s3 r7 k7: 6 401 803 808 813" = class A, table K0, its 4th sector, row 7 with k 7: Timer 2 (system
 * clock) from s to each of the five reads. If the piece lengths are fixed, a class's numbers are the same in every row and every sector.
 * If they follow k (the same pattern in every K0 sector, K2 / K3 rows all alike), the DMA's words wait on a clock chained from
 * row to row - its period is where the pattern repeats. If K2 / K3 rows still differ row to row, the state is not a clock the
 * spacer moves. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3phase --disc --ntsc --frames=8000 --quiet=3000`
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
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
#define SPAD ((volatile uint16_t *)0x1F800000u)
extern "C" { void ph16(uint32_t, uint32_t, const uint8_t *, volatile uint16_t *); }

static uint8_t ktab[4][16];
static const char CLS[4] = { 'U', 'A', 'B', 'N' };
static const uint32_t CHCR[4] = { 0x11000000u, 0x11240100u, 0x11130100u, 0x00000000u };
struct Sec { uint8_t cls, kt, rep, ok; uint16_t d[16][5]; };
static Sec secs[52];
static int ns = 0;

static void run(int cls, int kt, int rep, uint32_t &lba, uint32_t &fails) {
    Sec &S = secs[ns++];
    S.cls = (uint8_t)cls; S.kt = (uint8_t)kt; S.rep = (uint8_t)rep; S.ok = 1;
    if (CHCR[cls]) { const uint32_t r = load(lba++); if (r) { fails++; S.ok = 0; printf("load %u failed at step %u\n", lba - 1, r); return; } }
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    ph16((uint32_t)buf & 0x1FFFFFFF, CHCR[cls], ktab[kt], SPAD);
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    if (n >= 100000) { *CHCR3 = 0; S.ok = 2; }
    for (int r = 0; r < 16; r++) {
        const uint16_t s = SPAD[r * 6];
        for (int j = 0; j < 5; j++) S.d[r][j] = (uint16_t)(SPAD[r * 6 + 1 + j] - s);
    }
}

int main() {
    printf("\ncdrom/cd-dma3phase\n");
    printf("16 DMA3 rows per sector back to back, each started k cycles after the last ended; Timer 2 at each CPU window (U A B N).\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    for (int r = 0; r < 16; r++) { ktab[0][r] = (uint8_t)r; ktab[1][r] = (uint8_t)(16 + r); ktab[2][r] = 0; ktab[3][r] = 5; }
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
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x, DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020), dpcr0);
    uint32_t lba = 700, fails = 0;
    for (int kt = 0; kt < 4; kt++) run(3, kt, 0, lba, fails);
    for (int rep = 0; rep < 4 && fails <= 3; rep++)
        for (int cls = 0; cls < 3 && fails <= 3; cls++)
            for (int kt = 0; kt < 4 && fails <= 3; kt++) run(cls, kt, rep, lba, fails);
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int i = 0; i < ns; i++) {
        const Sec &S = secs[i];
        if (!S.ok) continue;
        if (S.ok == 2) printf("%c K%u s%u: Busy never cleared\n", CLS[S.cls], S.kt, S.rep);
        for (int r = 0; r < 16; r++)
            printf("%c K%u s%u r%u k%u: %u %u %u %u %u\n", CLS[S.cls], S.kt, S.rep, r, ktab[S.kt][r], S.d[r][0], S.d[r][1], S.d[r][2], S.d[r][3], S.d[r][4]);
    }
    printf("\nDone.\n");
    for (;;) {}
}
