/*
 * cdrom/cd-dma3bcr3 - WHEN a cache line fill gets in beside a chopped DMA3 out of the CD, placed by time (2026-12-13, the CD session; the
 * owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3bcr2 on the SCPH-7001 x3: a row whose code comes from RAM (after the BIOS FlushCache) reads its timer 143 cycles later
 * than the same row from the cache under 1-word pieces with 1-cycle CPU windows, 432 later under 4-word pieces with 4-cycle windows, 7
 * later under 16-cycle windows - while an emulator that admits a fill in any window of 5 cycles or more reads them alike; and each further
 * fill under 1 / 1 costs ~36 cycles and lets one word through. Those rows cannot say WHERE the fills fell. This one runs its own code from
 * the cache and calls ONE cold routine of N lines K loop turns after the CHCR store.
 *
 * WHAT IT DOES. The fuzz host's load (hwtests/fuzz-all main.cpp cdLoad), so a sector waits in the data FIFO, the drive paused. Then rows:
 * the BIOS FlushCache, the row run once with CHCR 0 (no transfer: its own code into the cache), then MADR, BCR 32, CHCR stored, K turns of a
 * register loop, a call of a routine of N cache lines (nops) that nothing has run since the flush (N 0: a one-line routine the warm-up ran), BCR and MADR read, Timer 2
 * (system clock) read; CHCR polled until Busy clears (bounded), the time read again.
 *   CHCR 11000100h (1-word pieces / 1-cycle windows), 11100100h (1 / 2), 11300100h (1 / 8), 11400100h (1 / 16), 11220100h (4 / 4)
 *   K 0, 10, 40, 100 turns; N 0, 1, 2, 4 lines
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<chcr> K<k>: N0 N1 N2 N4" each left/moved/t/end - BCR's words still to go, MADR's words moved, cycles from before the
 * CHCR store to after the reads, to Busy seen clear. t(N) - t(0) is what N fills cost at that point of the transfer. No assertions -
 * compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3bcr3 --disc --ntsc --settle=600 --frames=6000 --quiet=4000`.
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

extern "C" void bc_flush(void);
__asm__(".set push\n.set noreorder\n.global bc_flush\nbc_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache

/* the cold routines: N lines exactly, each aligned to a line (nops, then jr ra and its delay slot in the last line) */
#define NOP2 "nop\n nop\n"
#define LINE "nop\n nop\n nop\n nop\n"
extern "C" void warm0(void); extern "C" void cold1(void); extern "C" void cold2(void); extern "C" void cold4(void);
__asm__(".set push\n.set noreorder\n.balign 16\n.global warm0\nwarm0:\n jr $ra\n nop\n nop\n nop\n"
        ".balign 16\n.global cold1\ncold1:\n " NOP2 " jr $ra\n nop\n"
        ".balign 16\n.global cold2\ncold2:\n " LINE NOP2 " jr $ra\n nop\n"
        ".balign 16\n.global cold4\ncold4:\n " LINE LINE LINE NOP2 " jr $ra\n nop\n.set pop\n");

static uint32_t buf[64];
struct Row { uint8_t left, moved; uint16_t t, end; };
#define T2 0x1F801120u

static __attribute__((noinline, aligned(16))) void row(uint32_t ch, uint32_t K, uint32_t fn, Row *r) {
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF;
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 32);
    uint32_t s, e, bcr, madr, k = K;
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lhu %0, 0x1120($t8)\n sw %5, 0x10B8($t8)\n"
                     " beqz %4, 2f\n nop\n1: bnez %4, 1b\n addiu %4, %4, -1\n2:\n"
                     " beqz %6, 3f\n nop\n jalr %6\n nop\n3:\n"
                     " lw %2, 0x10B4($t8)\n lw %3, 0x10B0($t8)\n lhu %1, 0x1120($t8)\n nop\n .set reorder\n"
                     : "=&r"(s), "=&r"(e), "=&r"(bcr), "=&r"(madr), "+r"(k) : "r"(ch), "r"(fn) : "t8", "ra", "memory");
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { }
    const uint16_t f = *(volatile uint16_t *)T2;
    r->left = (uint8_t)(bcr & 0xFF); r->moved = (uint8_t)(((madr & 0xFFFFFF) - dst) >> 2);
    r->t = (uint16_t)(e - s); r->end = (uint16_t)(f - s);
}

static const uint32_t CHCRS[5] = { 0x11000100u, 0x11100100u, 0x11300100u, 0x11400100u, 0x11220100u };
static const uint32_t KS[4] = { 0, 10, 40, 100 };
static const uint32_t NS[4] = { 0, 1, 2, 4 };
static Row rows[5][4][4];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

int main() {
    printf("\ncdrom/cd-dma3bcr3\n");
    printf("A 32-word chopped DMA3 out of the CD FIFO; K warm loop turns, then ONE cold routine of N lines; BCR and MADR read after.\n");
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
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020));
    const uint32_t FNS[4] = { (uint32_t)warm0, (uint32_t)cold1, (uint32_t)cold2, (uint32_t)cold4 };   /* N 0 calls the warm routine: the call costs alike */
    Row scratch;
    for (int c = 0; c < 5; c++)
        for (int k = 0; k < 4; k++)
            for (int n = 0; n < 4; n++) {
                if (!need()) goto out;
                bc_flush();
                row(0, KS[k], (uint32_t)warm0, &scratch);   /* no transfer: the row's own code and warm0 into the cache */
                row(CHCRS[c], KS[k], FNS[n], &rows[c][k][n]);
            }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int c = 0; c < 5; c++)
        for (int k = 0; k < 4; k++) {
            printf("%08x K%u:", CHCRS[c], KS[k]);
            for (int n = 0; n < 4; n++) { const Row &r = rows[c][k][n]; printf(" N%u:%u/%u/%u/%u", NS[n], r.left, r.moved, r.t, r.end); }
            printf("\n");
        }
    printf("\nDone.\n");
    for (;;) {}
}
