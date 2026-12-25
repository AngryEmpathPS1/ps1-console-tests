/*
 * cdrom/cd-locl-arm2 - what turns GetlocL's answers during a SeekL on, and does a read cut off before it lands turn them off? (2026-12-25)
 *
 * WHY. hwtests/cd-locl-arm x3 on five consoles: it is a state, on or off for a whole row of 32 tries. A read that LANDED turns it off, 300 of 300.
 * On the SCPH-101 and 9001 any spin-up turns it on and a read cut off leaves it on, 48 of 48; on the 7001, 5501 and 7501 a spin-up from 15:00 did
 * not turn it on, so the cut read was not tried there. It looked to go with where the head stands.
 *
 * WHAT IT DOES. ARM rows: a read at 04:12 that lands and a Pause (off); a SeekL to P (00:02:10, 01:00, 04:00, 08:00, 15:00); then Stop, 1 s, Init (S)
 * or Init alone (I); then a probe: SeekL to 04:00, and GetlocL eight times into a SeekL to 15:00. KEEP rows: Stop, 1 s, Init, Init, a probe that
 * should answer, the case (nothing; a ReadN to 20:02 cut off 0.3M cycles in by the next SeekL; two of them; a SeekP; Setmode there and back; three
 * SeekLs; a ReadN that lands), and a second probe. 1x and 2x, twice. Interrupts off, every wait bounded. Ordinary commands only.
 *
 * READ IT. "ARM r<round> <speed> <S|I> <P> : <probe>" and "KEEP r<round> <speed> <case> : <before> <after>", eight digits a probe: 3 answered,
 * 5 refused. No assertions. experiments/jr/loclarm2.js counts.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-locl-arm2 --disc=xfiles --frames=60000 --quiet=10000`.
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
static uint8_t irqFlag() { idx(1); return *CD3 & 0x1F; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static uint8_t resp() { idx(1); return *CD1; }
static bool hasResp() { return (*CD0 & 0x20) != 0; }
static void drain() { for (int n = 0; n < 32 && hasResp(); n++) resp(); }   /* rule 1: bounded (the FIFO holds 16) */
static uint8_t bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }
static uint8_t unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

static uint32_t clk8;
static uint16_t lastT;
static inline void tick() { uint16_t t = readTimer(2); clk8 += (uint16_t)(t - lastT); lastT = t; }
static inline uint32_t now() { tick(); return clk8 * 8; }

static const uint32_t LIMIT = 169344000u;   /* 5 seconds: a spin-up takes 2.0 on the SCPH-7001 */
static int timeouts;
/* The interrupt wanted (or 5), 0 if none came within LIMIT. A first read that is neither is read again before it is
 * taken for another interrupt (psx-spx "Unstable IRQ Flag polling"; CONSOLE RULE 1). */
static uint8_t waitInt(uint8_t want) {
    const uint32_t t0 = now();
    for (;;) {
        if (now() - t0 > LIMIT) { timeouts++; return 0; }
        uint8_t f = irqFlag() & 7;
        if (!f) continue;
        if (f == want || f == 5) return f;
        { const uint8_t g = irqFlag() & 7; if (g == want || g == 5) return g; }
        drain(); ackAll();
    }
}
static void simple(uint8_t cmd) { command(cmd); waitInt(3); drain(); ackAll(); }
static void setmode(uint8_t m) { param(m); simple(0x0E); }
static void setloc(uint32_t lba) {
    uint32_t a = lba + 150;
    param(bcd(a / 4500)); param(bcd((a / 75) % 60)); param(bcd(a % 75));
    simple(0x02);
}
/* SeekL to lba and wait for it to finish; command write -> INT2 in cycles, 0 on an error or a wait that ran out. */
static uint32_t seekTo(uint32_t lba) {
    setloc(lba);
    const uint32_t t0 = now();
    command(0x15);
    const uint8_t a = waitInt(3);
    if (a != 3) { drain(); ackAll(); return 0; }
    drain(); ackAll();
    const uint8_t r = waitInt(2); const uint32_t t = now() - t0; drain(); ackAll();
    return r == 2 ? t : 0;
}
static uint8_t b0[8]; static int bn;
/* A read: ReadN (or ReadS) at lba, its first INT1 taken; then Pause and its INT2 if `pause`. 0 if no INT1 came. */
static bool readAt(uint8_t cmd, uint32_t lba, bool pause) {
    setloc(lba); command(cmd); const uint8_t a = waitInt(3); drain(); ackAll(); if (a != 3) return false;
    const uint8_t r = waitInt(1); drain(); ackAll();
    if (pause) { command(0x09); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll(); }
    return r == 1;
}
static void init() { command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll(); }
static void stop() { command(0x08); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll(); const uint32_t tw = now(); while (now() - tw < 33868800u) {} }
static void idle(uint32_t cyc) { const uint32_t tw = now(); while (now() - tw < cyc) {} }
/* A ReadN cut off by nothing but time: 0.3M cycles after its INT3, long before it lands 20 minutes away. */
static void cutRead() { setloc(90000); command(0x06); waitInt(3); drain(); ackAll(); idle(300000u); }
/* SeekL to lba, GetlocL eight times into it. */
static void probe(uint32_t lba) {
    setloc(lba); command(0x15); const uint8_t a = waitInt(3); drain(); ackAll();
    char o[9]; bn = 0;
    for (int i = 0; i < 8; i++) {
        idle(150000u); command(0x10); const uint8_t f = a == 3 ? waitInt(3) : 0; o[i] = '0' + f;
        if (bn == 0) while (hasResp() && bn < 8) b0[bn++] = resp();
        drain(); ackAll();
    }
    o[8] = 0; printf(" %s", o);
    { const uint32_t tw = now(); while (now() - tw < 30481920u) { if (irqFlag() & 7) { drain(); ackAll(); } } }
}

int main() {
    static const uint32_t P[5] = { 10, 4350, 17850, 35850, 67350 }; static const char *const PN[5] = { "00:02", "01:00", "04:00", "08:00", "15:00" };
    static const char *const NAME[7] = { "nothing", "readn cut", "readn cut x2", "seekp", "setmode", "seekl x3", "readn lands" };
    printf("\ncdrom/cd-locl-arm2\n");
    printf("GetlocL into a SeekL (3 answered, 5 refused): ARM, after a read that turned it off, Stop + Init (S) or Init (I) begun at a place; KEEP, before and after a case.\n");
    printf("No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0; ackAll();
    uint16_t prev = initTimer(2, 2);
    lastT = readTimer(2); clk8 = 0;
    init(); simple(0x0C);
    for (int round = 0; round < 2; round++) for (int sp = 0; sp < 2; sp++) {
        const uint8_t mode = sp ? 0x80 : 0x00;
        for (int k = 0; k < 10; k++) {
            setmode(mode); const bool ok = readAt(0x06, 18750, true); seekTo(P[k % 5]);
            if (k < 5) stop();
            init(); setmode(mode); seekTo(17850);
            printf("ARM  r%d %dx %c %s%s :", round + 1, sp + 1, k < 5 ? 'S' : 'I', PN[k % 5], ok ? "" : " (no INT1)"); probe(67350); printf("\n");
        }
        for (int c = 0; c < 7; c++) {
            stop(); init(); init(); setmode(mode); seekTo(17850);
            printf("KEEP r%d %dx %-13s:", round + 1, sp + 1, NAME[c]); probe(67350);
            switch (c) {
                case 1: cutRead(); break;
                case 2: cutRead(); setloc(45000); command(0x06); waitInt(3); drain(); ackAll(); idle(300000u); break;
                case 3: setloc(18750); command(0x16); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll(); break;
                case 4: setmode(mode ^ 0x80); seekTo(18750); setmode(mode); break;
                case 5: seekTo(18750); seekTo(20250); seekTo(18750); break;
                case 6: readAt(0x06, 18750, false); break;
            }
            seekTo(17850); probe(67350); printf("\n");
        }
    }
    setmode(0x00);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-locl-arm2: Done.\n");
    for (;;) VSync(0);
}
