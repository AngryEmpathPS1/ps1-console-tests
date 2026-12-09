/*
 * cdrom/cd-seekdrift - what restarts the 2N jump's outward drift, and what drives it: time, moves, a speed change or Init; and the
 * drive program's own RAM beside it (2026-12-08, the CD session; the owner is AngryEmpath; main's go the same evening).
 *
 * WHY. hwtests/cd-seekangle on the SCPH-7001 x3 (STATUS "cd-seekangle on the SCPH-7001"): after the test's start every cell's 2N
 * landing moves OUTWARD 1-12 tracks over ~4 minutes and levels; a 60 s Stop does not restart it, the next run does - and the runs
 * did not reboot the console (the runner is resident; boot.json's last cart boot was a day before), so what came between them was
 * the drive's Init (cd-discid's and the test's) and a speed change (each run ended at single speed, then Setmode 2x). The drive
 * program redoes balance and gain only with $4A.2 clear (docs/DRIVE-PROGRAM.md, state 8 / 9), not on an Init from a spinning disc.
 * Main (2026-12-08) also asks warm-up against recalibration: does the drift follow the time or the number of moves.
 *
 * WHAT IT DOES. Init, Demute, double speed; then segments, each a candidate and then rounds of moves (a round: cd-seekangle's three
 * cells 141 -> 530, 530 -> 141, 19 -> 979, each after a 600 ms hold at its origin, started at the j-th sector after the hold's
 * jump-back, j changing per round; GetlocP polled through the move):
 *   A  NA rounds at once (the rise as cd-seekangle saw it);
 *   B  a hold at LBA 19 for IDLE s with no command, then NB rounds: time without moves (a drift by time has moved on, one by moves
 *      has not);
 *   C  Setmode single, a hold of 20 s, Setmode double, then NC rounds: a speed change alone;
 *   D  Init, Setmode double, then ND rounds: Init (which also passes through single speed).
 * At the start and at each segment's end the drive program's RAM $40-$7F and $1C0-$1FF is read with Test 19h,60h (read-only, as
 * hwtests/cd-sled-edges; ~1.5 ms a byte). Interrupts off, the CD's flags polled psx-spx's way, every wait bounded (CLAUDE.md
 * console rule 1). Only the drive's normal commands: nothing moves the sled, lens or spindle outside its sequences.
 *
 * READ IT LIKE THIS. "SEG <name> s<ms since Init>" at each segment's start; trials as cd-seekangle's ("2x <origin>><target> r<round>
 * j<j> v<trigger sector less origin> e<edge, 0.01 ms> s<ms> : <INT2> : time(M):sector-less-target ..."); "RAM <tag> s<ms> <addr>:"
 * then 16 bytes hex a line (-- an unanswered peek). experiments/cd7/seekdrift.js reads it. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-seekdrift --disc=xfiles --frames=42000 --quiet=42000`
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
static const int32_t CELL[NCELL][2] = { { 141, 530 }, { 530, 141 }, { 19, 979 } };

#define NA 18
#define IDLE 150
#define NB 6
#define NC 9
#define ND 12

/* One drive RAM byte through Test 19h,60h (lo, hi&3); -1 if unanswered. */
static int peek(uint16_t a) {
    param(0x60); param((uint8_t)(a & 0xFF)); param((uint8_t)(a >> 8)); command(0x19);
    if (waitInt(3) != 3) { drain(); ackAll(); return -1; }
    const int v = hasResp() ? resp() : -1;
    drain(); ackAll();
    return v;
}
static void dump(const char *tag) {
    static const uint16_t BASE[2] = { 0x40, 0x1C0 };
    tick(); const unsigned ms = (unsigned)(clk8 / 4234u);
    for (int b = 0; b < 2; b++)
        for (int row = 0; row < 4; row++) {
            int v[16]; for (int i = 0; i < 16; i++) v[i] = peek((uint16_t)(BASE[b] + row * 16 + i));
            printf("RAM %s s%u %03x:", tag, ms, BASE[b] + row * 16);
            for (int i = 0; i < 16; i++) { if (v[i] < 0) printf(" --"); else printf(" %02x", v[i]); }
            printf("\n");
        }
}
static int roundNo;
static void rounds(int n) {
    const uint32_t half = 112896u;   /* half a sector at double speed */
    for (int k = 0; k < n; k++, roundNo++) {
        const int r = roundNo, j = ((r % 10) * 3 + (r / 10) * 7) % 10;
        for (int c = 0; c < NCELL; c++) {
            const uint32_t origin = (uint32_t)CELL[c][0], target = (uint32_t)CELL[c][1];
            seekTo(origin);
            { const uint32_t t0 = now(); while (now() - t0 < MS * HOLDMS) {} }
            setloc(target);
            uint32_t edge = 0; const int32_t v = trigger(j, &edge);
            const uint32_t t2 = seekPath(half / 2);
            tick(); const uint32_t ms = clk8 / 4234u;   /* sysclock/8 counts: 4,233.6 a ms; 2^32 of them is 17 minutes */
            printf("2x %u>%u r%d j%d v%d e%u s%u : %u.%02u :", (unsigned)origin, (unsigned)target, r, j,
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
static void seg(const char *name) { tick(); printf("SEG %s s%u\n", name, (unsigned)(clk8 / 4234u)); }
static void waitS(int s) { for (int i = 0; i < s; i++) { const uint32_t t1 = now(); while (now() - t1 < MS * 1000) {} } }
static void initDrive() { command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll(); }

int main() {
    printf("\ncdrom/cd-seekdrift\n");
    printf("The 2N jump's drift by segment - A moves at once, B %d s idle then moves, C a speed change then moves, D Init then moves - with the\n", IDLE);
    printf("drive program's RAM $40-$7F and $1C0-$1FF (Test 19h,60h) at each segment's end. Trials as cd-seekangle's. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;                               /* CD interrupts masked: polled */
    ackAll();
    uint16_t prev = initTimer(2, 2);                /* sysclock/8 */
    lastT = readTimer(2); clk8 = 0;
    initDrive();
    simple(0x0C);                                   /* Demute */
    setmode(0x80);
    dump("init");
    seg("A"); rounds(NA); dump("A");
    seg("B"); seekTo(19); waitS(IDLE); rounds(NB); dump("B");
    seg("C"); setmode(0x00); seekTo(19); waitS(20); setmode(0x80); rounds(NC); dump("C");
    seg("D"); initDrive(); setmode(0x80); rounds(ND); dump("D");
    setmode(0x00);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-seekdrift: Done.\n");
    for (;;) VSync(0);
}
