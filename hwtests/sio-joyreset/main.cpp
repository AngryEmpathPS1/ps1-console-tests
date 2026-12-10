/*
 * sio/joyreset - does a card's (or pad's) /ACK still raise IRQ7 when the port is reset (JOY_CTRL.6) while the /ACK is on its
 * way?
 *
 * WHY (KNOWN-OPEN at SIO.writeCtrl, an AI's deep audit D3, 2026-12-09): this core cancels the byte in flight on a reset and keeps
 * the device's /ACK; DuckStation and PCSX-Redux cancel both; none cites a measurement.
 *
 * IT CANNOT WRITE A CARD. The only bytes this program ever puts on the wire are 81h (a card's address byte) and 01h (a pad's).
 * No command byte follows either one, so no 57h, no read, nothing. The next select restarts the card.
 *
 * ONE TRIAL, interrupts off: port reset, deselected 20,000 cycles; JOY_CTRL = SEL (TX enable, /SEL low, /ACK IRQ on); the
 * address byte at Timer 2 = t0; JOY_CTRL = 0040h at the trial's reset point; I_STAT.7 cleared; JOY_CTRL = AFTER (1003h: /SEL low
 * again, or 1001h: /SEL high - IRQ enable on in both) with no byte sent; 2,400 cycles of lw only: JOY_STAT and I_STAT.
 *
 * ROWS. "none" no reset at all (what the device does). "w200 / w600 / w900" the reset that many cycles after the byte's write:
 * before the byte is in. "rx+N" the reset N cycles after JOY_STAT.1 (the byte is in; an official card /ACKs ~420 cycles after
 * the byte). 16 trials a row.
 *   in      trials where RX had the byte before the reset / after it (a byte that lands AFTER the reset: the port went on)
 *   ackpre  trials whose /ACK had already latched before the reset (I_STAT.7 read just before it): not a test of anything
 *   irq7    trials with I_STAT.7 raised AFTER the reset, of those not ackpre; t = cycles from the reset write
 *   stat9   trials with JOY_STAT.9 set in the poll
 *   low7    trials that saw JOY_STAT.7 (/ACK in) low; first..last cycle from the reset write
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define JOY_DATA 0x1F801040
#define JOY_STAT 0x1F801044
#define JOY_MODE 0x1F801048
#define JOY_CTRL 0x1F80104A
#define JOY_BAUD 0x1F80104E
#define I_STAT 0x1F801070
#define REPS 16

static inline uint16_t t2() { return read16(0x1F801120); }

static void wait(int cycles) {
    const uint16_t t0 = t2();
    while ((uint16_t)(t2() - t0) < cycles) { }
}

enum { NONE, AT_WRITE, AFTER_RX };
struct Point { const char* name; int mode; int n; };
static const Point POINTS[] = {
    { "none  ", NONE, 0 },       { "w200  ", AT_WRITE, 200 }, { "w600  ", AT_WRITE, 600 }, { "w900  ", AT_WRITE, 900 },
    { "rx+0  ", AFTER_RX, 0 },   { "rx+20 ", AFTER_RX, 20 },  { "rx+40 ", AFTER_RX, 40 },  { "rx+60 ", AFTER_RX, 60 },
    { "rx+80 ", AFTER_RX, 80 },  { "rx+100", AFTER_RX, 100 }, { "rx+130", AFTER_RX, 130 }, { "rx+160", AFTER_RX, 160 },
    { "rx+200", AFTER_RX, 200 }, { "rx+300", AFTER_RX, 300 }, { "rx+420", AFTER_RX, 420 },
};
#define NPOINTS ((int)(sizeof(POINTS) / sizeof(POINTS[0])))

struct Row {
    int inPre, inPost, ackPre, irq, irqMin, irqMax, stat9, low, lowMin, lowMax, rxByte;
};

static int loopMax = 0;   /* the longest pass of the poll: JOY_STAT.7's resolution */

static void trial(int port, uint8_t tx, uint16_t after, const Point* p, Row* r) {
    const uint16_t slot = (uint16_t)(port << 13);
    write16(JOY_CTRL, 0x0040);
    write16(JOY_MODE, 0x000D);
    write16(JOY_BAUD, 0x0088);
    write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x1003 | slot);
    wait(1500);
    while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
    write16(JOY_CTRL, 0x1013 | slot);                 /* clear an old IRQ flag */
    write32(I_STAT, ~0x80u);
    uint32_t pre = 0, irqPre = 0;
    const uint16_t t0 = t2();
    write8(JOY_DATA, tx);
    if (p->mode == AT_WRITE) {
        while ((uint16_t)(t2() - t0) < p->n) { }
    } else if (p->mode == AFTER_RX) {
        while (!(read32(JOY_STAT) & 2) && (uint16_t)(t2() - t0) < 4000) { }
        const uint16_t t1 = t2();
        while ((uint16_t)(t2() - t1) < p->n) { }
    }
    uint16_t tr = t0;
    if (p->mode != NONE) {
        pre = read32(JOY_STAT);
        irqPre = read32(I_STAT) & 0x80;
        tr = t2();
        write16(JOY_CTRL, 0x0040);
        write32(I_STAT, ~0x80u);
        write16(JOY_CTRL, after | slot);
    }
    int irqAt = -1, lowFirst = -1, lowLast = -1, dt = 0, passes = 0;
    uint32_t seen = 0;
    const uint16_t tp = t2();
    for (;;) {
        const uint32_t st = read32(JOY_STAT);
        const uint32_t is = read32(I_STAT);
        const uint16_t now = t2();
        dt = (uint16_t)(now - tr);
        seen |= st;
        passes++;
        if (irqAt < 0 && (is & 0x80)) irqAt = dt;
        if (st & 0x80) { if (lowFirst < 0) lowFirst = dt; lowLast = dt; }
        if ((uint16_t)(now - tp) > (p->mode == NONE ? 4000 : 2400)) break;
    }
    const int pass = (uint16_t)(t2() - tp) / (passes ? passes : 1);
    if (pass > loopMax) loopMax = pass;

    if (pre & 2) r->inPre++;
    else if (seen & 2) r->inPost++;
    if (irqPre) r->ackPre++;
    else if (irqAt >= 0) {
        r->irq++;
        if (r->irqMin < 0 || irqAt < r->irqMin) r->irqMin = irqAt;
        if (irqAt > r->irqMax) r->irqMax = irqAt;
    }
    if (seen & 0x200) r->stat9++;
    if (lowFirst >= 0) {
        r->low++;
        if (r->lowMin < 0 || lowFirst < r->lowMin) r->lowMin = lowFirst;
        if (lowLast > r->lowMax) r->lowMax = lowLast;
    }
    if (read32(JOY_STAT) & 2) r->rxByte = read8(JOY_DATA);
    write16(JOY_CTRL, 0x0000);
}

#define NSETS 5
struct Set { const char* name; int port; uint8_t tx; uint16_t after; };
static const Set SETS[NSETS] = {
    { "port 1 card (81h), after 1003h", 0, 0x81, 0x1003 },
    { "port 1 card (81h), after 1001h", 0, 0x81, 0x1001 },
    { "port 1 pad  (01h), after 1003h", 0, 0x01, 0x1003 },
    { "port 2 card (81h), after 1003h", 1, 0x81, 0x1003 },
    { "port 2 pad  (01h), after 1003h", 1, 0x01, 0x1003 },
};
static Row rows[NSETS][NPOINTS];

int main() {
    printf("\nsio/joyreset - an /ACK across a JOY_CTRL reset. Only 81h and 01h are ever sent: nothing is read or written.\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int s = 0; s < NSETS; s++)
        for (int p = 0; p < NPOINTS; p++) {
            rows[s][p] = { 0, 0, 0, 0, -1, -1, 0, 0, -1, -1, -1 };
            for (int i = 0; i < REPS; i++) trial(SETS[s].port, SETS[s].tx, SETS[s].after, &POINTS[p], &rows[s][p]);
        }
    write16(JOY_CTRL, 0x0040);
    write32(I_STAT, ~0x80u);
    ExitCriticalSection();
    restoreTimer(2, prevT2);

    for (int s = 0; s < NSETS; s++) {
        printf("\n%s   (16 trials a row)\n", SETS[s].name);
        printf("  row     in pre/post  ackpre  irq7  t from reset   stat9  low7  first..last   rx\n");
        for (int p = 0; p < NPOINTS; p++) {
            const Row& r = rows[s][p];
            printf("  %s    %2d / %2d       %2d     %2d   %5d..%5d    %2d    %2d   %5d..%5d   %3d\n", POINTS[p].name,
                   r.inPre, r.inPost, r.ackPre, r.irq, r.irqMin, r.irqMax, r.stat9, r.low, r.lowMin, r.lowMax, r.rxByte);
        }
    }
    printf("\nthe poll's pass: at most %d cycles. none: t is from the byte's write.\n", loopMax);
    printf("\nsio/joyreset: Done.\n");
    for (;;) VSync(0);
}
