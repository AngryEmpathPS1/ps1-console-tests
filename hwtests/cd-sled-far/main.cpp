/*
 * cdrom/cd-sled-far - where does the SLED stop on the longest seeks? (2026-12-25)
 *
 * WHY. cd-sled-arrive read it for seeks of 1,400 to 3,200 tracks. cd-seek-path6, 7 and 8 measure short jumps after seeks of 2,800 to 14,500, and a jump
 * leans by where the sled stopped before it: so their results need these stops.
 *
 * WHAT IT DOES. The fifteen long seeks those three tests make between their rows, each as a SeekL to where it begins, then the SeekL to its end with
 * GetlocP every quarter sector for 1.2 s and 0.3 s more to finish in. Six rounds, every other one backwards. Single speed but for one, as there. Ordinary
 * SeekLs only, none past 44:34.
 *
 * READ IT. "r<round> <speed>x <from> to <place> :S <path>", time(M):sector-less-target where GetlocP's sector changed by more than 3 or fell. No assertions.
 * experiments/jr/sledfar.js reduces it.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-sled-far --disc=xfiles --frames=90000 --quiet=12000`.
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
#define NM 15
static const int32_t MOVE[NM][3] = { { 0, 200400, 19 }, { 0, 199600, 1319 }, { 0, 200400, 30000 }, { 0, 199600, 30000 }, { 0, 90400, 19 }, { 0, 45400, 19 }, { 0, 30760, 19 }, { 0, 29240, 19 }, { 0, 419, 30000 }, { 0, 659, 45000 }, { 1, 39, 60000 }, { 0, 659, 90000 }, { 0, 30760, 200000 }, { 0, 679, 200000 }, { 0, 659, 200000 } };   /* double speed, from, to */
#define NP 120
static uint32_t pathT[NP]; static int32_t pathS[NP]; static int np; 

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
/* SeekL to lba with GetlocP every `gap` cycles for `span` cycles from its command, every answer that is not the next few sectors on kept with the one before it; then `rest` cycles to finish in. */
static void watch(uint32_t lba, uint32_t gap, uint32_t span, uint32_t rest) {
    setloc(lba); np = 0;
    const uint32_t t0 = now();
    command(0x15);
    if (waitInt(3) != 3) { drain(); ackAll(); return; }
    drain(); ackAll();
    uint32_t t2 = 0, lastT8 = 0; int32_t last = -99999; int kept = 1;
    while (now() - t0 < span) {
        const uint32_t tw = now(); while (now() - tw < gap) {}
        command(0x11);
        int kind = 0; const int32_t sec = answer(&kind, t0, &t2);
        if (!kind) break;
        const uint32_t t = now() - t0;
        if (sec < last || sec > last + 3) {
            if (!kept && np < NP) { pathT[np] = lastT8; pathS[np] = last; np++; }
            if (np < NP) { pathT[np] = t; pathS[np] = sec; np++; }
            kept = 1;
        } else if (sec != last) kept = 0;
        if (sec != last) { lastT8 = t; last = sec; }
    }
    { const uint32_t tw = now(); while (now() - tw < rest) { if (irqFlag() & 7) { drain(); ackAll(); } } }
}
static void show(char tag, uint32_t target) {
    printf(" %c", tag);
    for (int i = 0; i < np; i++) {
        if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
        else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - (int32_t)target));
    }
}

int main() {
    printf("\ncdrom/cd-sled-far\n");
    printf("Fifteen long seeks: the speed, where from, where to, S its path: time(M):sector-less-target.\n");
    printf("No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;                               /* CD interrupts masked: polled */
    ackAll();
    uint16_t prev = initTimer(2, 2);                /* sysclock/8 */
    lastT = readTimer(2); clk8 = 0;
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                   /* Demute */
    setmode(0x00);
    int speedNow = 0;
    for (int r = 0; r < 6; r++) for (int k = 0; k < NM; k++) {
        const int32_t *m = MOVE[(r & 1) ? NM - 1 - k : k];
        if (m[0] != speedNow) { setmode(m[0] ? 0x80 : 0x00); speedNow = m[0]; }
        seekTo((uint32_t)m[1]); getlocP();
        printf("r%d %dx %6d to %6d :", r + 1, (int)m[0] + 1, (int)m[1], (int)m[2]);
        watch((uint32_t)m[2], m[0] ? 56448u : 112896u, 40642560u, 10160640u); show('S', (uint32_t)m[2]);
        printf("\n");
    }
    setmode(0x00);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-sled-far: Done.\n");
    for (;;) VSync(0);
}
