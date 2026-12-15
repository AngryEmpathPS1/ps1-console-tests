/*
 * cdrom/cd-dma3pad - whether a read beats a fresh DMA3 out of the CD to the bus depends on where the CHCR store sits in its cache line
 * (2026-12-14, the CD session; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3free and cd-dma3start on the SCPH-7001 x3: a read 3 nops after a DMA3's CHCR store beats the transfer, 4 nops after
 * waits for it, in both - while an emulator counting cycles from the store gets one test's edge right and the other's one step late. The
 * two rows' code sits at different word offsets in their 16-byte lines; the CPU fetches a line at a time. This test pads the same row by
 * 0-3 words before the store and moves nothing else.
 *
 * WHAT IT DOES. The fuzz host's load (hwtests/fuzz-all main.cpp cdLoad), so a sector waits in the data FIFO, the drive paused. Then rows,
 * each run once with CHCR 0 first (its code into the cache), in a function aligned to a line: PAD nops, Timer 2 read, CHCR stored, N nops,
 * ONE read P, Timer 2 read; CHCR polled until Busy clears (bounded), the time read again (MADR and BCR 32 stored before).
 *   CHCR 11000000h (unchopped), 11000100h (1-word pieces / 1-cycle windows); PAD 0, 1, 2, 3; N 2, 3, 4, 5, 6
 *   P: T Timer 2 (the second read itself), D DMA3 BCR (lw 1F8010B4h)
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<chcr> P<p> PAD<k>: N2 N3 N4 N5 N6" each t/end - cycles from before the CHCR store to after the second timer read,
 * to Busy seen clear. If the beat / wait edge moves with PAD, the line the store sits in decides it. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3pad --disc --ntsc --settle=600 --frames=9000 --quiet=6000`.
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
static volatile uint32_t ramword;
struct Row { uint16_t t, end; };
#define T2 0x1F801120u

#define DEFROW(P, PRB) template <int PAD, int N> static void __attribute__((noinline, aligned(16))) row##P(uint32_t ch, uint32_t ad, Row *r) { \
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF; \
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 32); \
    uint32_t s, e; \
    __asm__ volatile(".set noreorder\n .balign 16\n.rept %5\n nop\n.endr\n lui $t8, 0x1F80\n move $t9, %3\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n" \
                     ".rept %4\n nop\n.endr\n" PRB " lhu %1, 0x1120($t8)\n nop\n .set reorder\n" \
                     : "=&r"(s), "=&r"(e) : "r"(ch), "r"(ad), "i"(N), "i"(PAD) : "t1", "t8", "t9", "memory"); \
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { } \
    const uint16_t f = *(volatile uint16_t *)T2; \
    r->t = (uint16_t)(e - s); r->end = (uint16_t)(f - s); }
DEFROW(T, "")
DEFROW(D, "lw $t1, 0x10B4($t8)\n")
typedef void (*RowFn)(uint32_t, uint32_t, Row *);
#define FIVE(P, K) { row##P<K, 2>, row##P<K, 3>, row##P<K, 4>, row##P<K, 5>, row##P<K, 6> }
static const RowFn FN[2][4][5] = { { FIVE(T, 0), FIVE(T, 1), FIVE(T, 2), FIVE(T, 3) }, { FIVE(D, 0), FIVE(D, 1), FIVE(D, 2), FIVE(D, 3) } };
static const char PN[2] = { 'T', 'D' };
static const uint32_t CHCRS[2] = { 0x11000000u, 0x11000100u };
static const uint32_t NS[5] = { 2, 3, 4, 5, 6 };
static Row rows[2][2][4][5];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

int main() {
    printf("\ncdrom/cd-dma3pad\n");
    printf("A 32-word DMA3 out of the CD FIFO; N nops after its CHCR store, PAD words before the store, ONE read, then Timer 2.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x SPU_DELAY %08x DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801014), read32(0x1F8010F0));
    Row scratch;
    for (int c = 0; c < 2; c++)
        for (int p = 0; p < 2; p++)
            for (int k = 0; k < 4; k++)
                for (int n = 0; n < 5; n++) {
                    if (!need()) goto out;
                    FN[p][k][n](0, 0, &scratch);   /* no transfer: the row's code into the cache */
                    FN[p][k][n](CHCRS[c], 0, &rows[c][p][k][n]);
                }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int c = 0; c < 2; c++)
        for (int p = 0; p < 2; p++)
            for (int k = 0; k < 4; k++) {
                printf("%08x P%c PAD%d:", CHCRS[c], PN[p], k);
                for (int n = 0; n < 5; n++) { const Row &r = rows[c][p][k][n]; printf(" N%u:%u/%u", NS[n], r.t, r.end); }
                printf("\n");
            }
    printf("\nDone.\n");
    for (;;) {}
}
