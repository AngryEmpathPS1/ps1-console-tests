/*
 * cdrom/cd-seek-lean - does the lens's lean from BEFORE a long seek still act after it, or only where the sled parked? (2026-12-24)
 *
 * WHY. cd-seek-path8: a short 2N jump at LBA 19 lands 5-9 tracks differently by what came two seeks earlier, on two consoles; but
 * the long seek between had two lengths there, so the sled parked in two places. Here the long seek is ONE seek, start and end.
 *
 * WHAT IT DOES. Per cell: SeekL far away (200,000), SeekL beside the start P (100,000) - 60 or 30 tracks inside it, or as far
 * outside, or on it - then a SeekL to P (a 2N jump out, or in, or none), which leaves the lens leaning one way or the other over
 * a sled that did not move. Then the one long seek P -> target (19, or 30,000), and from there a short seek (+400, or +740) with
 * GetlocP every quarter sector: where its 2N jump lands is the measurement. The five ways to P in turn, both targets, three
 * times, every other round backwards. Single speed; ordinary SeekLs only. The approach's and the long seek's times are printed.
 *
 * READ IT: per line the way (tracks from P, - = from inside), the times (M cycles) of the seek onto P and of the long one, then
 * cd-seek-path's path of the short seek, time(M):sector-less-target where GetlocP's sector changed, | at the INT2.
 * No assertions. experiments/jr/seeklean.js reduces it.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-seek-lean --disc=xfiles --frames=60000 --quiet=60000`.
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
/* GetlocP's absolute sector, or -1. */
static int32_t getlocP() {
    command(0x11);
    if (waitInt(3) != 3) { drain(); ackAll(); return -1; }
    uint8_t b[8]; int n = 0;
    while (hasResp() && n < 8) b[n++] = resp();
    drain(); ackAll();
    if (n < 8) return -1;
    return (int32_t)((unbcd(b[5]) * 60 + unbcd(b[6])) * 75 + unbcd(b[7])) - 150;
}

#define START 100000u
#define FAR 200000u
/* 14.51 sectors a turn at 100,000 on the measured spirals: 441 sectors 30.4 tracks, 882 sectors 60.8. */
static const int32_t WAY[5] = { -882, 882, -441, 441, 0 };
static const int32_t TGT[2][2] = { { 19, 400 }, { 30000, 740 } };
#define NP 120
static uint32_t pathT[NP]; static int32_t pathS[NP]; static int np; static uint32_t polledT;

/* One GetlocP's answer: 3 and the sector, 5 (an error) and -1; 2 if the seek's INT2 came first (taken, *t2 set). */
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
/* SeekL to lba with GetlocP every `gap` cycles from its INT3 to its INT2; the path kept where the sector changes. */
static uint32_t seekPath(uint32_t lba, uint32_t gap) {
    setloc(lba);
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

int main() {
    printf("\ncdrom/cd-seek-lean\n");
    printf("A short 2N jump after ONE long seek, by how the head came to that seek's start: way (sectors from the start), target,\n");
    printf("seek onto the start and long seek (M cycles), the short seek's time, then time(M):sector-less-target. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;                               /* CD interrupts masked: polled */
    ackAll();
    uint16_t prev = initTimer(2, 2);                /* sysclock/8 */
    lastT = readTimer(2); clk8 = 0;
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                   /* Demute */
    setmode(0x00);
    for (int r = 0; r < 3; r++) for (int k = 0; k < 10; k++) {
        const int c = (r & 1) ? 9 - k : k; const int32_t way = WAY[c % 5]; const uint32_t origin = (uint32_t)TGT[c / 5][0], target = origin + (uint32_t)TGT[c / 5][1];
        seekTo(FAR); getlocP();
        seekTo((uint32_t)((int32_t)START + way)); getlocP();
        const uint32_t ta = way ? seekTo(START) : 0; getlocP();
        const uint32_t tl = seekTo(origin); const int32_t at = getlocP();
        polledT = seekPath(target, 225792u / 2);
        printf("r%d way %4d to %5d +%d : %u.%02u %u.%02u at %d : %u.%02u :", r + 1, (int)way, (int)origin, (int)TGT[c / 5][1], (unsigned)(ta / 1000000u), (unsigned)((ta % 1000000u) / 10000u),
               (unsigned)(tl / 1000000u), (unsigned)((tl % 1000000u) / 10000u), (int)(at - (int32_t)origin), (unsigned)(polledT / 1000000u), (unsigned)((polledT % 1000000u) / 10000u));
        int marked = 0;
        for (int i = 0; i < np; i++) {
            if (!marked && polledT && pathT[i] > polledT) { printf(" |"); marked = 1; }
            if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
            else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - (int32_t)target));
        }
        if (!marked) printf(" |");
        printf("\n");
    }
    setmode(0x00);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-seek-lean: Done.\n");
    for (;;) VSync(0);
}
