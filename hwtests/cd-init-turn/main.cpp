/*
 * cdrom/cd-init-turn - how long the idle head's turn at home is after an Init, and for how long after it, against after a read
 * and a Pause (2026-12-18, the CD session; the owner is AngryEmpath).
 *
 * WHY. The idle head holds one track: GetlocP climbs a sector per sector time and jumps back a track, so the sectors of time a
 * turn takes (fitted from GetlocP every 20 ms) is the spiral's turn at single speed - whatever the jump costs, since the hold
 * jumps when the address comes round. hwtests/cd-head on the SCPH-7001 x9: after Init 9.485 +- 0.007 sectors a turn at home,
 * after a read and a Pause 9.445; this core's drive program 9.429 after either, the CLV in CLVA (E6) for both and the same
 * commands each turn - so the console's disc seems to turn ~0.4% slower after an Init, and the program's Init (which stops and
 * restarts the spindle) finishes 959k cycles where the 7001's takes 1,033k (hwtests/cd-init-getid, ~25k a turn). Whether it is
 * the spindle settling after the restart (the excess dies away with time) or a state held until a read (it does not) - each
 * predicts something else for how long it lasts - is unmeasured: this measures it.
 *
 * WHAT IT DOES. Interrupts off, the CD's flags polled psx-spx's way, every wait bounded (CLAUDE.md console rule 1); Timer 2 at the
 * system clock unwrapped in software. NROUND rounds of two parts:
 *   I: Init; then GetlocP every 20 ms for 2.4 s from 0, 3, 6 and 12 s after the Init's INT2 (no command between the windows).
 *   R: Init; read 00:02:16..00:02:31 (ReadN, single speed) and Pause; the same four windows from the Pause's INT2.
 * Commands: Init 0Ah, Setloc 02h, ReadN 06h, Pause 09h, Setmode 0Eh, GetlocP 11h only - no test command, no raw servo. ~2 minutes.
 *
 * READ IT LIKE THIS. cd-head's IDLE format (experiments/head7001/idlehalves.js / scratch_idleperiod.js fit it): each window's
 * GetlocP absolute sector as runs of climbing sectors with their counts; the label names the part, the window's start and the round.
 * No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-init-turn --disc=xfiles --settle=600 --frames=12000 --quiet=12000`
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define MS(n) ((uint32_t)(n) * 33869u)
#define NROUND 3

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static uint8_t resp() { idx(1); return *CD1; }
static bool hasResp() { return (*CD0 & 0x20) != 0; }
static void drain() { for (int n = 0; n < 32 && hasResp(); n++) resp(); }   /* rule 1: bounded (the FIFO holds 16) */
static uint8_t bcd(uint32_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static uint32_t unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t cycles) { const uint32_t t0 = now(); while (now() - t0 < cycles) {} }

struct Got { uint8_t flag, n, b[8]; uint32_t t; };
static Got take(uint32_t limit = MS(3000)) {
    Got g; g.flag = 0; g.n = 0; g.t = 0;
    const uint32_t t0 = now();
    for (;;) {
        const uint32_t t = now();
        uint8_t f = irqFlag();
        /* An old board's flag can read 1 before 3, or 4 before 5 (psx-spx "Unstable IRQ Flag polling"): read it again. */
        if (f == 1 || f == 4) { const uint8_t f2 = irqFlag(); if (f2) f = f2; }
        if (f) { g.flag = f; g.t = t; break; }
        if (t - t0 > limit) { g.t = t; return g; }
    }
    while (hasResp() && g.n < 8) g.b[g.n++] = resp();
    drain();
    ackAll();
    return g;
}
static Got takeKind(uint8_t k, uint32_t limit = MS(3000)) {
    for (;;) { const Got g = take(limit); if (!g.flag || g.flag == k || g.flag == 5) return g; }
}
static void setloc(uint32_t lba) {
    const uint32_t a = lba + 150;
    ackAll(); param(bcd(a / 4500)); param(bcd((a / 75) % 60)); param(bcd(a % 75)); command(0x02); takeKind(3);
}
static void setmode(uint8_t m) { ackAll(); param(m); command(0x0E); takeKind(3); }
static uint32_t pauseAll() {
    ackAll(); command(0x09); uint32_t t = now();
    for (int i = 0; i < 24; i++) { const Got g = take(MS(2000)); t = g.t; if (!g.flag || g.flag == 2) break; }
    ackAll(); drain(); return t;
}
static uint32_t initDrive() { ackAll(); command(0x0A); take(); return takeKind(2, MS(5000)).t; }
static uint32_t readThenPause(uint32_t lba, int count) {
    setloc(lba); ackAll(); command(0x06); take();
    for (int i = 0; i < count; i++) takeKind(1);
    return pauseAll();
}
static int lbaOf(uint8_t m, uint8_t s, uint8_t f) { return (int)((unbcd(m) * 60 + unbcd(s)) * 75 + unbcd(f)) - 150; }

#define NIDLE 120
#define NOPOS (-100000)
static int idlePos[NIDLE]; static int idleN;
static void pollIdle() {
    const uint32_t t0 = now();
    idleN = 0;
    while (idleN < NIDLE) {
        const uint32_t due = t0 + MS(20) * (uint32_t)idleN;
        while ((int32_t)(now() - due) < 0) {}
        ackAll(); command(0x11);
        const Got g = take();
        idlePos[idleN++] = (g.flag == 3 && g.n >= 8) ? lbaOf(g.b[5], g.b[6], g.b[7]) : NOPOS - g.flag;
    }
}
static void msf(int lba) {
    if (lba <= NOPOS) { printf("INT%d", NOPOS - lba); return; }
    const int a = lba + 150;
    printf("%02d:%02d:%02d", a / 4500, (a / 75) % 60, a % 75);
}
static void showIdle(const char* part, int from, int round) {
    printf("  after %s, from %d s, round %d\n   ", part, from, round);
    int i = 0, col = 0;
    while (i < idleN) {
        int j = i + 1;
        while (j < idleN && idlePos[i] > NOPOS && idlePos[j] >= idlePos[j - 1] && idlePos[j] - idlePos[j - 1] <= 3) j++;
        printf(" "); msf(idlePos[i]);
        if (j - i > 1) { printf(".."); msf(idlePos[j - 1]); }
        printf("(%d)", j - i);
        if (++col % 5 == 0 && j < idleN) printf("\n   ");
        i = j;
    }
    printf("\n");
}
static const int FROM_S[] = { 0, 3, 6, 12 };
static void windows(const char* part, uint32_t t0, int round) {
    for (int w = 0; w < 4; w++) {
        const uint32_t due = t0 + MS(1000) * (uint32_t)FROM_S[w];
        while ((int32_t)(now() - due) < 0) {}
        pollIdle(); showIdle(part, FROM_S[w], round);
    }
}

int main() {
    printf("\ncdrom/cd-init-turn\n");
    printf("The idle head's turn at home after an Init, over 14 s, against after a read and a Pause. Needs a data disc.\n");
    printf("About two minutes; nothing prints until each part is done.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    printf("IDLE: GetlocP's absolute sector every 20 ms for 2.4 s, as runs of climbing sectors (count):\n");
    for (int r = 0; r < NROUND; r++) {
        windows("Init", initDrive(), r);
        initDrive(); setmode(0x00);
        windows("reading 00:02:16..00:02:31 and a Pause", readThenPause(16, 16), r);
    }
    printf("RESUME\n");

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncdrom/cd-init-turn: Done.\n");
    for (;;) VSync(0);
}
