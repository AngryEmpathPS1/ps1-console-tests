/*
 * cdrom/cd-dma3otc - an OTC (DMA6) started while a chopped DMA3 out of the CD runs: whom it delays, the CPU or the DMA3 (2026-12-14, the CD
 * session; the owner is AngryEmpath).
 *
 * WHY. A fuzz case on the SCPH-7001 (r3 900014-307) starts a 62-word OTC two pieces before a chopped DMA3's end (8-word pieces, 16-cycle CPU
 * windows), then writes a polyline to GP0. Deleting ops on the console: the OTC costs +87 there with the GP0 stores after it, an emulator that
 * runs the OTC's bus time beside the DMA3's piece +18; without the GP0 stores, or without the DMA3, both read alike. So on the console the
 * OTC's time lands on the CPU's next access - but not, it seems, on the DMA3's end. Which one waits for which is what this test places.
 *
 * WHAT IT DOES. The fuzz host's load (hwtests/fuzz-all main.cpp cdLoad), so a sector waits in the data FIFO, the drive paused. Then rows: the
 * row run once with nothing started (its own code into the cache), then DMA3's MADR, BCR 32 and CHCR 11430100h stored (8-word pieces,
 * 16-cycle windows), K turns of a register loop, DMA6's CHCR 11000002h stored (an OTC of N words, its MADR and BCR stored before the row;
 * N 0: no OTC), then the probe P, DMA3's BCR read, Timer 2 (system clock) read; then both CHCRs polled until Busy clears (bounded), the time
 * read as each clears.
 *   P0 nothing (the BCR and timer reads are the first accesses), P1 one uncached RAM read, P2 five GP0(00h) stores (a polyline's count)
 *   N 0, 16, 62, 128 words; K 0, 10, 40, 100 turns
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "N<n> P<p>: K0 K10 K40 K100" each left/t/end3/end6 - DMA3's words still to go at the probe, cycles from before the DMA3
 * CHCR store to after the reads, to DMA3's Busy seen clear, to DMA6's (0 when N is 0). t(N) - t(0) is what the OTC cost the CPU at that point,
 * end3(N) - end3(0) what it cost the DMA3. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3otc --disc --ntsc --settle=600 --frames=9000 --quiet=6000`.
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
static uint32_t ot[128];
static volatile uint32_t ramword;
struct Row { uint8_t left; uint16_t t, end3, end6; };
#define T2 0x1F801120u

static __attribute__((noinline, aligned(16))) void row(uint32_t ch3, uint32_t K, uint32_t ch6, uint32_t p, Row *r) {
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF;
    const uint32_t un = ((uint32_t)&ramword & 0x1FFFFFFF) | 0xA0000000;
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 32);
    uint32_t s, e, bcr, k = K, tmp;
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lhu %0, 0x1120($t8)\n sw %5, 0x10B8($t8)\n"
                     " beqz %3, 2f\n nop\n1: bnez %3, 1b\n addiu %3, %3, -1\n2:\n"
                     " beqz %6, 3f\n nop\n sw %6, 0x10E8($t8)\n3:\n"
                     " beqz %7, 5f\n addiu %4, %7, -1\n bnez %4, 4f\n nop\n lw %4, 0(%8)\n b 5f\n nop\n"
                     "4: sw $zero, 0x1810($t8)\n sw $zero, 0x1810($t8)\n sw $zero, 0x1810($t8)\n sw $zero, 0x1810($t8)\n sw $zero, 0x1810($t8)\n"
                     "5: lw %2, 0x10B4($t8)\n lhu %1, 0x1120($t8)\n nop\n .set reorder\n"
                     : "=&r"(s), "=&r"(e), "=&r"(bcr), "+r"(k), "=&r"(tmp) : "r"(ch3), "r"(ch6), "r"(p), "r"(un) : "t8", "memory");
    uint16_t f3 = 0, f6 = 0; bool b3 = true, b6 = ch6 != 0;
    for (uint32_t n = 0; (b3 || b6) && n < 100000; n++) {
        if (b3 && !(read32(0x1F8010B8) & 0x01000000)) { b3 = false; f3 = *(volatile uint16_t *)T2; }
        if (b6 && !(read32(0x1F8010E8) & 0x01000000)) { b6 = false; f6 = *(volatile uint16_t *)T2; }
    }
    r->left = (uint8_t)(bcr & 0xFF);
    r->t = (uint16_t)(e - s); r->end3 = (uint16_t)(f3 - s); r->end6 = ch6 ? (uint16_t)(f6 - s) : 0;
}

static const uint32_t NS[4] = { 0, 16, 62, 128 };
static const uint32_t KS[4] = { 0, 10, 40, 100 };
static Row rows[4][3][4];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

int main() {
    printf("\ncdrom/cd-dma3otc\n");
    printf("A 32-word chopped DMA3 out of the CD FIFO (8-word pieces, 16-cycle windows); K warm loop turns, an OTC of N words, then a probe.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x08008000);   /* DMA3 and DMA6 enabled */
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020), read32(0x1F8010F0));
    Row scratch;
    for (int n = 0; n < 4; n++)
        for (int p = 0; p < 3; p++)
            for (int k = 0; k < 4; k++) {
                if (!need()) goto out;
                if (NS[n]) { write32(0x1F8010E0, ((uint32_t)&ot[NS[n] - 1]) & 0x1FFFFFFF); write32(0x1F8010E4, NS[n]); }
                row(0, KS[k], 0, p, &scratch);   /* nothing started: the row's own code into the cache */
                row(0x11430100u, KS[k], NS[n] ? 0x11000002u : 0, p, &rows[n][p][k]);
            }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int n = 0; n < 4; n++)
        for (int p = 0; p < 3; p++) {
            printf("N%u P%u:", NS[n], p);
            for (int k = 0; k < 4; k++) { const Row &r = rows[n][p][k]; printf(" K%u:%u/%u/%u/%u", KS[k], r.left, r.t, r.end3, r.end6); }
            printf("\n");
        }
    printf("\nDone.\n");
    for (;;) {}
}
