/*
 * cdrom/cd-locl-arm - when does the drive answer GetlocL DURING a SeekL? (2026-12-25; main's question, for the public findings, 29)
 *
 * WHY. After Stop, 1 s, Init a GetlocL sent into a SeekL is answered in 456 of 460 tries on ten consoles; in other runs never. Between the two
 * lie reads, and no test sent a SeekL after a read. psx-spx has GetlocL fail in the seek phase. Asked here: is it a read that turns the answers
 * off, does it have to land, and do an Init, a Pause, a SeekP or a change of speed matter?
 *
 * WHAT THE CONSOLES ANSWERED (2026-12-25, x3 on the SCPH-7001, a second 5501, a second 7501, the 101 and the 9001): each row is all 3 or all 5.
 * After a read that landed (ReadN or ReadS, a Pause or an Init behind it or not) 300 of 300 rows are refused. On the 101 and 9001 every other case
 * is answered, a read cut off before it lands too. On the other three one Stop + Init from 15:00, where the last seek of each case leaves the head,
 * did not turn the answers on: hwtests/cd-locl-arm2 and -arm3 ask by the place of the Stop.
 *
 * WHAT IT DOES. Fourteen cases, each begun by Stop (its INT2), 1 s, Init, Demute, Setmode; then the case's own commands; then twice a SeekL to 04:00
 * and from there a SeekL of 1 minute and one of 11 (all inside any disc's first track of 16 minutes), with GetlocL eight times 0.15M cycles
 * apart from the seek's INT3; then 0.9 s for the drive to finish in (a command in a seek takes its INT2 away). At 1x, then at 2x. Twice.
 * Interrupts off, flags polled psx-spx's way, every wait bounded. Ordinary commands only.
 *
 * READ IT. "<round> <speed> <case> : <1 min> <11 min> <1 min> <11 min>", each eight digits: 3 answered, 5 refused, 0 nothing came; then the first
 * answer's header or the first refusal's two bytes. No assertions. experiments/jr/loclarm.js counts.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-locl-arm --disc=xfiles --frames=60000 --quiet=10000`.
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
    static const char *const NAME[14] = { "init", "stop+init", "init again", "readn", "readn x2", "readn pause init", "seekp", "setmode 2x 1x", "readn cut", "readn cut x2", "reads", "readn stop+init", "readn pause", "seekl x3" };
    printf("\ncdrom/cd-locl-arm\n");
    printf("GetlocL eight times into a SeekL (3 answered, 5 refused), after Stop, 1 s, Init and then the case: seeks of 1 and 11 minutes from 04:00, twice.\n");
    printf("No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0; ackAll();
    uint16_t prev = initTimer(2, 2);
    lastT = readTimer(2); clk8 = 0;
    init();
    for (int round = 0; round < 2; round++) for (int sp = 0; sp < 2; sp++) for (int c = 0; c < 14; c++) {
        const uint8_t mode = sp ? 0x80 : 0x00;
        stop(); init(); simple(0x0C); setmode(mode);
        bool ok = true;
        switch (c) {
            case 1: stop(); init(); setmode(mode); break;
            case 2: init(); setmode(mode); break;
            case 3: ok = readAt(0x06, 18750, false); break;
            case 4: ok = readAt(0x06, 18750, false) && readAt(0x06, 20250, false); break;
            case 5: ok = readAt(0x06, 18750, true); init(); setmode(mode); break;
            case 6: setloc(18750); command(0x16); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll(); break;
            case 7: setmode(mode ^ 0x80); seekTo(18750); setmode(mode); seekTo(20250); break;
            case 8: cutRead(); break;
            case 9: cutRead(); setloc(45000); command(0x06); waitInt(3); drain(); ackAll(); idle(300000u); break;
            case 10: ok = readAt(0x1B, 18750, false); break;
            case 11: ok = readAt(0x06, 18750, false); stop(); init(); setmode(mode); break;
            case 12: ok = readAt(0x06, 18750, true); break;
            case 13: seekTo(18750); seekTo(20250); seekTo(18750); break;
        }
        printf("r%d %dx %-17s%s:", round + 1, sp + 1, NAME[c], ok ? "" : "(no INT1) ");
        for (int k = 0; k < 2; k++) { seekTo(17850); probe(22350); seekTo(17850); probe(67350); }
        printf(" |"); for (int i = 0; i < bn; i++) printf(" %02x", b0[i]);
        printf("\n");
    }
    setmode(0x00);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-locl-arm: Done.\n");
    for (;;) VSync(0);
}
