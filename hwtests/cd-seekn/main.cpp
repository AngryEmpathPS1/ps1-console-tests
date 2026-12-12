/*
 * cdrom/cd-seekn - 2N jumps of N 12-20 in steps of one, at double AND single speed: is there a step at N 16 (where the CXD2510Q stops
 * counting tracks on CNIN and counts MIRR), and do the landings cluster on a frame time (136 us at 1x, 68 at 2x)? (2026-12-09, the CD
 * session, main's go from an AI's reading of the CXD2545Q / CXD2510Q datasheets; the owner is AngryEmpath)
 *
 * WHY. hwtests/cd-seekshort on the SCPH-7001 (STATUS "cd-seekshort on the SCPH-7001"): short jumps land where 428 lands, with a
 * repeatable start-angle pattern, and the long ones (N 16+, cd-seekangle) carry a constant ~3.7 tracks outward 428 lacks. The
 * datasheets' 2N jump is kick, blind count to N (COUT below 16, MIRR from 16), brake, tracking on - no separate one-track step after it.
 * If the extra tracks are the count's (MIRR against COUT) they step at N 16; if they are recapture / frame-sync they scale with the
 * speed (a frame is 136 us at 1x, 68 us at 2x). Readings: (S) a step in the landing between N 15 and 16 at both speeds; (F) landings
 * that differ 1x against 2x by a time, not by tracks; (N) neither - smooth in N, the same at both speeds.
 *
 * WHAT IT DOES. cd-seekshort's method and output: Init, Demute; NROUND rounds, each one trial of every cell at double speed, then (Setmode
 * 00h, a 2 s settle) every cell at single speed, then Setmode 80h and a 2 s settle; j = 0..9 rotated. A trial: SeekL to the origin, a
 * hold of HOLDMS, Setloc(target), GetlocP until the hold jumps back, j more sector changes, SeekL at once, GetlocP every quarter
 * sector to its INT2. Cells: from 700 in and from 200 out by 21 N sectors (cd-seekshort's 340 sectors = N 16), N 12-20. Interrupts off,
 * the CD's flags polled psx-spx's way, every wait bounded (CLAUDE.md console rule 1). Only the drive's normal commands (Init, Demute,
 * Setmode, Setloc, SeekL, GetlocP): no raw servo.
 *
 * READ IT LIKE THIS. As cd-seekshort (experiments/cd7/seekangle.js reads it; the first word is the speed). No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-seekn --disc=xfiles --settle=600 --frames=70000 --quiet=40000`
 * (70,000 frames, 2026-12-12: the test takes ~1,100 s on the console - its last trial 1,088 s after Init on the SCPH-7001 - and
 * 1,106 s under the drive program; 40,000 x 1.25 gave the reference runner 1,100 s and every drive-program run timed out.)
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

static uint32_t clk8, msAcc, msRem;   /* cd-seekn: msAcc counts ms apart from clk8 - the test runs past the 17 minutes a 32-bit sysclock/8 count holds */
static uint16_t lastT;
static inline void tick() { uint16_t t = readTimer(2); const uint16_t d = (uint16_t)(t - lastT); clk8 += d; lastT = t; msRem += d; while (msRem >= 4234u) { msRem -= 4234u; msAcc++; } }
static inline uint32_t now() { tick(); return clk8 * 8; }

static const uint32_t LIMIT = 67737600u;   /* 2 seconds */
static const uint32_t MS = 33869u;
static int timeouts;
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
static int32_t getlocP() {
    command(0x11);
    if (waitInt(3) != 3) { drain(); ackAll(); return -1; }
    uint8_t b[8]; int n = 0;
    while (hasResp() && n < 8) b[n++] = resp();
    drain(); ackAll();
    if (n < 8) return -1;
    return (int32_t)((unbcd(b[5]) * 60 + unbcd(b[6])) * 75 + unbcd(b[7])) - 150;
}

#define NP 120
static uint32_t pathT[NP]; static int32_t pathS[NP]; static int np;
static int32_t answer(int *kind, uint32_t t0, uint32_t *t2) {
    const uint32_t tw = now();
    for (;;) {
        if (now() - tw > LIMIT) { timeouts++; *kind = 0; return -1; }
        uint8_t f = irqFlag() & 7;
        if (!f) continue;
        if (f != 2 && f != 3 && f != 5) { f = irqFlag() & 7; if (f != 2 && f != 3 && f != 5) { drain(); ackAll(); continue; } }
        if (f == 2) { if (!*t2) *t2 = now() - t0; drain(); ackAll(); continue; }
        if (f == 5) { drain(); ackAll(); *kind = 5; return -1; }
        uint8_t r[8]; int n = 0;
        while (hasResp() && n < 8) r[n++] = resp();
        drain(); ackAll();
        *kind = 3;
        if (n < 8) return -1;
        return (int32_t)((unbcd(r[5]) * 60 + unbcd(r[6])) * 75 + unbcd(r[7])) - 150;
    }
}
/* SeekL (Setloc already given) with GetlocP every `gap` cycles from its INT3 to its INT2; the path kept where the sector changes. */
static uint32_t seekPath(uint32_t gap) {
    const uint32_t t0 = now();
    command(0x15);
    if (waitInt(3) != 3) { drain(); ackAll(); return 0; }
    drain(); ackAll();
    uint32_t t2 = 0; int32_t last = -99999; np = 0;
    while (!t2 && now() - t0 < LIMIT) {
        const uint32_t tw = now();
        while (now() - tw < gap) {
            uint8_t f = irqFlag() & 7;
            if (!f) continue;
            if (f != 2 && f != 5) { f = irqFlag() & 7; }
            if (f == 2 || f == 5) { t2 = now() - t0; drain(); ackAll(); break; }
            drain(); ackAll();
        }
        if (t2) break;
        command(0x11);
        int kind = 0; const int32_t sec = answer(&kind, t0, &t2);
        if (!kind) break;
        if (sec != last && np < NP) { pathT[np] = now() - t0; pathS[np] = sec; np++; last = sec; }
    }
    return t2;
}

/* GetlocP back to back until the hold jumps back (the sector falls), then j more changes of sector; the sector then and the edge's
 * width (cycles between the last answer with the old sector and the first with the new). -1 if the wait ran out (300 ms at double speed, 600 at single: trigWait). */
static uint32_t trigWait = 300;   /* ms; cd-seekn: 600 at single speed (the first forecast ran out at j 6-9 there) */
static int32_t trigger(int j, uint32_t *edge) {
    const uint32_t t0 = now();
    int32_t last = getlocP(); uint32_t tl = now(); int seen = -1;
    while (now() - t0 < MS * trigWait) {
        const int32_t s = getlocP(); const uint32_t t = now();
        if (s < 0) { tl = t; continue; }
        if (last >= 0 && s != last) {
            if (seen < 0) { if (s < last) seen = 0; }
            else seen++;
            if (seen == j) { *edge = t - tl; return s; }
        }
        last = s; tl = t;
    }
    return -1;
}

#define HOLDMS 600
#define NCELL 18
#define NROUND 10
/* from 700 in and 200 out by 21 N sectors, N 12..20, interleaved in and out (cd-seekshort: 340 sectors = N 16) */
static const int32_t CELL[NCELL][2] = { { 700, 448 }, { 200, 452 }, { 700, 427 }, { 200, 473 }, { 700, 406 }, { 200, 494 },
                                           { 700, 385 }, { 200, 515 }, { 700, 364 }, { 200, 536 }, { 700, 343 }, { 200, 557 },
                                           { 700, 322 }, { 200, 578 }, { 700, 301 }, { 200, 599 }, { 700, 280 }, { 200, 620 } };
static void settle2s() { const uint32_t t0 = now(); while (now() - t0 < MS * 2000u) {} }

int main() {
    printf("\ncdrom/cd-seekn\n");
    printf("2N jumps of N 12-20 at double then single speed, from 700 in and 200 out, j = 0..9 rotated: per trial the sector at\n");
    printf("the trigger (less the origin), the edge's width (0.01 ms), ms since Init, the INT2 (M cycles), then time(M):sector-less-target where\n");
    printf("GetlocP changed. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;                               /* CD interrupts masked: polled */
    ackAll();
    uint16_t prev = initTimer(2, 2);                /* sysclock/8 */
    lastT = readTimer(2); clk8 = 0; msAcc = 0; msRem = 0;
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                   /* Demute */
    {
        setmode(0x80); settle2s();
        for (int r = 0; r < NROUND; r++) {
          const int j = ((r % 10) * 3 + (r / 10) * 7) % 10;   /* every j once in ten rounds, the order changed per ten */
          for (int sp = 1; sp >= 0; sp--) {
            if (!sp) { setmode(0x00); settle2s(); }
            const uint32_t half = sp ? 112896u : 225792u;   /* half a sector at double / single speed */
            trigWait = sp ? 300u : 600u;
            for (int c = 0; c < NCELL; c++) {
                const uint32_t origin = (uint32_t)CELL[c][0], target = (uint32_t)CELL[c][1];
                {
                    seekTo(origin);
                    { const uint32_t t0 = now(); while (now() - t0 < MS * HOLDMS) {} }
                    setloc(target);
                    uint32_t edge = 0; const int32_t v = trigger(j, &edge);
                    const uint32_t t2 = seekPath(half / 2);
                    tick(); const uint32_t ms = msAcc;   /* sysclock/8 counts: 4,233.6 a ms (4,234 taken) */
                    printf("%s %u>%u r%d j%d v%d e%u s%u : %u.%02u :", sp ? "2x" : "1x", (unsigned)origin, (unsigned)target, r, j,
                           v < 0 ? -9999 : (int)(v - (int32_t)origin), (unsigned)(edge / 339u), (unsigned)ms,
                           (unsigned)(t2 / 1000000u), (unsigned)((t2 % 1000000u) / 10000u));
                    int marked = 0;
                    for (int i = 0; i < np && i < 24; i++) {   /* the first 24 changes: the landing and two holds (the runner keeps 256 KB) */
                        if (!marked && t2 && pathT[i] > t2) { printf(" |"); marked = 1; }
                        if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
                        else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - (int32_t)target));
                    }
                    if (!marked) printf(" |");
                    printf("\n");
                }
            }
          }
          setmode(0x80); settle2s();
        }
    }
    setmode(0x00);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-seekn: Done.\n");
    for (;;) VSync(0);
}
