/*
 * cdrom/cd-lean-home - where a 65-track jump lands after a far seek and a hold, near the hub and away from it (2026-12-24)
 *
 * WHY. At LBA 19 the SCPH-7001's first jump after a far seek lands in one of two places ~12 tracks apart (cd-seek-path6, 20 runs): the
 * long one always when the jump comes at once, either when the head was held for one second or two. If the lens rests against one or
 * the other edge of the band inside which the sled does not follow it, the two are one distance apart wherever both are seen, and
 * the pair moves inward near the hub.
 *
 * WHAT IT DOES. SeekL to 200,000; SeekL to 19 / 975 / 3,225 / 22,350 (00:02, 00:15, 00:45, 05:00); a hold of 0, 0.3, 1 or 2 s from its
 * INT2; then SeekL 65 tracks out with GetlocP every quarter sector for 0.6 s and 0.3 s more to finish in. Sixteen cells, six
 * rounds, every other one backwards. Single speed; ordinary SeekLs only.
 *
 * READ IT: per line the round, the place, the jump in sectors, the hold (ms), "S" and the jump's path, time(M):sector-less-target
 * where GetlocP's sector changed by more than 3 or fell. No assertions. experiments/jr/leanhome.js reduces it.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-lean-home --disc=xfiles --frames=90000 --quiet=90000`.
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
static const int32_t TGT[4][2] = { { 19, 618 }, { 975, 622 }, { 3225, 631 }, { 22350, 704 } };
static const uint32_t HOLD[4] = { 0, 300, 1000, 2000 };   /* ms */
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
    printf("\ncdrom/cd-lean-home\n");
    printf("A far seek, a hold, one 65-track jump: place, the jump (sectors), the hold (ms), S its path: time(M):sector-less-target.\n");
    printf("No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;                               /* CD interrupts masked: polled */
    ackAll();
    uint16_t prev = initTimer(2, 2);                /* sysclock/8 */
    lastT = readTimer(2); clk8 = 0;
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                   /* Demute */
    setmode(0x00);
    for (int r = 0; r < 6; r++) for (int k = 0; k < 16; k++) {
        const int c = (r & 1) ? 15 - k : k; const uint32_t origin = (uint32_t)TGT[c & 3][0], target = origin + (uint32_t)TGT[c & 3][1], ms = HOLD[c >> 2];
        seekTo(FAR); getlocP();
        seekTo(origin);
        for (uint32_t i = 0; i < ms; i++) { const uint32_t tw = now(); while (now() - tw < 33868u) {} }
        printf("r%d at %5d +%d hold %4d :", r + 1, (int)origin, (int)TGT[c & 3][1], (int)ms);
        watch(target, 225792u / 2, 20321280u, 10160640u); show('S', target);
        printf("\n");
    }
    setmode(0x00);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-lean-home: Done.\n");
    for (;;) VSync(0);
}
