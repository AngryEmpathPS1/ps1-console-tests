/*
 * cdrom/cd-dma3fill2 - does a line fill get in between the pieces of a chopped DMA3, by piece size and CPU window (2026-12-09, the CD
 * session, for the SCPH-7001 scoreboard; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3fill measured two chop settings on the 7001: 16-word pieces with a 4-cycle CPU window hold a read + fill pair back
 * (~840), 1-word pieces with an 8-cycle window let the fill in (~380). The emulator drew the line at the window's length
 * (experiments/land_cdfillwin.js, a fill needs 10 cycles; v0.377.424). The fuzz scoreboard then disagreed: r4's 900015-304 shrunk to
 * 8 ops runs lone fills under 1-word pieces with a 4-cycle window, and the 7001 lets them in (1617 cycles, against 1994 if they wait);
 * r3's 900012-300 polls a CHCR five times cold on the console where waiting fills give two, under 8-word pieces and a 2-cycle window.
 * So is it the piece size, the window, or both? This test sweeps both.
 *
 * WHAT IT DOES. The fuzz host's own load (Setloc, ReadN, INT1, acknowledge, Want Data off then on, Pause, INT2), then rows of a 64-word
 * DMA3 from the FIFO into RAM: MADR, BCR and the CHCR stored, the CHCR store at the last word of its cache line, then six lines of
 * straight nops and a Timer 2 read (system clock), then CHCR polled until Busy clears (bounded) and the timer read again. The CHCRs:
 * chopped at 2^d words a piece and 2^c cycles a CPU window, d and c 0-4 (25), and not chopped. Each row twice back to back: C (FlushCache
 * first: the six lines are fetched while the transfer runs) and W (warm). Interrupts off, the CD's flags polled, every wait bounded.
 *
 * READ IT LIKE THIS. `d<d> c<c> C: a <a> f <f>/<polls>`: a = cycles from the first timer read to the one after the nops; f = to Busy seen
 * clear. A fill that waits for the transfer's end puts a near f; fills that get in leave a well below f (W rows: the nops' own time).
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3fill2 --disc --ntsc --frames=8000 --quiet=3000`.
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

static uint32_t buf[96];
#define T2 ((volatile uint16_t *)0x1F801120u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
struct Row { uint16_t a, f, polls; uint8_t moved; };
#define NCH 26
static Row rows[NCH][2];   /* [CHCR][cold, warm] */
static uint32_t chcrOf(int k) { return k == 25 ? 0x11000000u : (0x11000100u | ((uint32_t)(k % 5) << 20) | ((uint32_t)(k / 5) << 16)); }   /* k = 5 d + c */

static uint8_t moved() { uint8_t n = 0; for (int i = 0; i < 64; i++) if (((volatile uint32_t *)buf)[i] != 0x5A5A5A5Au) n++; return n; }
extern "C" { uint32_t fs(uint32_t, uint32_t); void am_flush(); }
__asm__(".set push\n.set noreorder\n.global am_flush\nam_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache (as at-memctrl4)
static void __attribute__((noinline)) row(int k, int how, Row &r) {
    for (int i = 0; i < 96; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF, ch = chcrOf(k);
    if (how == 0) am_flush();
    const uint16_t s = *T2;
    const uint16_t e = (uint16_t)fs(m, ch);
    r.a = (uint16_t)(e - s);
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    r.f = (uint16_t)(*T2 - s); r.polls = (uint16_t)n; r.moved = moved();
}

int main() {
    printf("\ncdrom/cd-dma3fill2\n");
    printf("A 64-word DMA3 out of the CD FIFO chopped at 2^d words / 2^c cycles (d, c 0-4; then not chopped); six lines of nops behind the CHCR store; C cold, W warm.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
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
    uint32_t lba = 700, used = 8, fails = 0;
    for (int rep = 0; rep < 2; rep++)
        for (int k = 0; k < NCH; k++)
            for (int how = 0; how < 2; how++) {
                if (used == 8) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                Row t; row(k, how, t); used++;
                if (rep) rows[k][how] = t;   /* the first pass warms the host's own code; the second is printed */
            }
out:
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int k = 0; k < NCH; k++)
        for (int how = 0; how < 2; how++) {
            const Row &r = rows[k][how];
            if (k < 25) printf("d%d c%d %c %08x: a %u f %u/%u moved %u\n", k / 5, k % 5, "CW"[how], chcrOf(k), r.a, r.f, r.polls, r.moved);
            else printf("nochop %c %08x: a %u f %u/%u moved %u\n", "CW"[how], chcrOf(k), r.a, r.f, r.polls, r.moved);
        }
    printf("\nDone.\n");
    for (;;) {}
}
