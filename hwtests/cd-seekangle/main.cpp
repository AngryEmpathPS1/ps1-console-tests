/*
 * cdrom/cd-seekangle - a 2N jump started at each sector of a turn, again and again: does its landing follow the disc's angle, or
 * scatter at one angle? (2026-12-08, the CD session; the owner is AngryEmpath)
 *
 * WHY. hwtests/cd-pauseslot2 on the SCPH-7001 (STATUS "cd-pauseslot2's one-slot offset" and its "(b) CHARACTERISED" paragraph): a
 * read's first long move lands over tens of sectors run to run on the console (L530 -62..+22 in 12 runs, L565 -14..+59), where this
 * core lands each at one place over its per-boot draws. The drive program starts a seek at the first accepted Q after the command
 * (docs/DRIVE-PROGRAM.md 6.2, S_1683), so the jump's start angle is a whole sector of the turn. Two readings: (E) the landing
 * follows the start angle (a disc's eccentricity moves the tracks under the lens once a turn, and the jump counts crossings), so
 * at one angle it repeats and over the turn it swings; (S) it scatters at one angle as much as over the turn - the jump / sled's
 * own variation. cd-seek-path3 on the 7001 already shows a spread of 2-4 tracks at a fixed wait after the origin's GetlocP, and a
 * mean that moves with the wait (19 +960: w0 -0.4, w8 -8.0 tracks against the core of its day), but its start sector was not held.
 * And a third, found while this was written: in cd-pauseslot2's and cd-pauseloc2's three runs each the rows start from one sector,
 * yet each run lands further OUT than the one before (both directions, ~1-2 tracks a run, more for longer moves) and a row's second
 * copy ~15 s later mostly further out than its first - (W) a drift with the time the drive has worked since the disc was at rest.
 * So the trials are interleaved (a round is one trial of each cell) and time-stamped, over about four minutes, with the disc stopped
 * for STOPS seconds halfway (Stop, an ordinary command; the next SeekL spins it up): a drift with the spin-up starts again there,
 * one with the mechanism's warmth carries on.
 *
 * WHAT IT DOES. Init, Demute, double speed (cd-pauseslot2's); NROUND rounds, each one trial of every cell with j = 0..9 in an order
 * that changes per ten rounds: SeekL to the origin, a hold of HOLDMS (the seek before washed out: cd-seek-path6's history, gone by
 * w150), Setloc(target), then GetlocP back to back until the hold jumps back (the sector falls), then j more sector changes, and
 * SeekL at once; from its INT3 GetlocP every quarter sector until the INT2. Cells: 141 -> 530 and 530 -> 141 (cd-pauseslot2's own
 * move, N about 20 - the MIRR count) and 19 -> 979 (N 49, cd-seek-path3's biggest w0 / w8 move). Interrupts off, the CD's flags
 * polled psx-spx's way (a first unexpected value read again), every wait bounded (CLAUDE.md console rule 1). Only the drive's
 * normal commands (Init, Demute, Setmode, Setloc, SeekL, GetlocP): nothing moves the sled, lens or spindle outside its sequences.
 *
 * READ IT LIKE THIS. Per trial: "<1x|2x> <origin>><target> r<round> j<j> v<the sector at the trigger, less the origin> e<the
 * trigger's edge, 0.01 ms between the last GetlocP with the old sector and the first with the new> s<ms since Init> : <INT2 M cycles> :" then
 * time(M):sector-less-target where GetlocP's sector changed (| at the INT2). experiments/cd7/seekangle.js reads it. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-seekangle --disc=xfiles --frames=36000 --quiet=36000`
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
 * width (cycles between the last answer with the old sector and the first with the new). -1 if the wait ran out (300 ms). */
static int32_t trigger(int j, uint32_t *edge) {
    const uint32_t t0 = now();
    int32_t last = getlocP(); uint32_t tl = now(); int seen = -1;
    while (now() - t0 < MS * 300) {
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
#define NCELL 3
#define NROUND 60
#define STOPS 60
static const int32_t CELL[NCELL][2] = { { 141, 530 }, { 530, 141 }, { 19, 979 } };

int main() {
    printf("\ncdrom/cd-seekangle\n");
    printf("A seek started at the j-th sector after the hold's jump-back, j = 0..9, six times each, the cells interleaved: per trial the sector at\n");
    printf("the trigger (less the origin), the edge's width (0.01 ms), ms since Init, the INT2 (M cycles), then time(M):sector-less-target where\n");
    printf("GetlocP changed. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;                               /* CD interrupts masked: polled */
    ackAll();
    uint16_t prev = initTimer(2, 2);                /* sysclock/8 */
    lastT = readTimer(2); clk8 = 0;
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                   /* Demute */
    {
        const int sp = 1;
        setmode(0x80);
        const uint32_t half = 112896u;   /* half a sector at double speed */
        for (int r = 0; r < NROUND; r++) {
            if (r == NROUND / 2) {
                command(0x08); const uint8_t a = waitInt(3); drain(); ackAll(); const uint8_t b = waitInt(2); drain(); ackAll();
                tick(); printf("STOP INT%u/INT%u at s%u\n", a, b, (unsigned)(clk8 / 4234u));
                { const uint32_t t0 = now(); for (int s = 0; s < STOPS; s++) { const uint32_t t1 = now(); while (now() - t1 < MS * 1000) {} } (void)t0; }
            }
            const int j = ((r % 10) * 3 + (r / 10) * 7) % 10;   /* every j once in ten rounds, the order changed per ten */
            for (int c = 0; c < NCELL; c++) {
                const uint32_t origin = (uint32_t)CELL[c][0], target = (uint32_t)CELL[c][1];
                {
                    seekTo(origin);
                    { const uint32_t t0 = now(); while (now() - t0 < MS * HOLDMS) {} }
                    setloc(target);
                    uint32_t edge = 0; const int32_t v = trigger(j, &edge);
                    const uint32_t t2 = seekPath(half / 2);
                    tick(); const uint32_t ms = clk8 / 4234u;   /* sysclock/8 counts: 4,233.6 a ms; 2^32 of them is 17 minutes */
                    printf("%s %u>%u r%d j%d v%d e%u s%u : %u.%02u :", sp ? "2x" : "1x", (unsigned)origin, (unsigned)target, r, j,
                           v < 0 ? -9999 : (int)(v - (int32_t)origin), (unsigned)(edge / 339u), (unsigned)ms,
                           (unsigned)(t2 / 1000000u), (unsigned)((t2 % 1000000u) / 10000u));
                    int marked = 0;
                    for (int i = 0; i < np; i++) {
                        if (!marked && t2 && pathT[i] > t2) { printf(" |"); marked = 1; }
                        if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
                        else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - (int32_t)target));
                    }
                    if (!marked) printf(" |");
                    printf("\n");
                }
            }
        }
    }
    setmode(0x00);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-seekangle: Done.\n");
    for (;;) VSync(0);
}
