/*
 * cdrom/cd-init-home2x - Init after a double-speed read Paused near the disc's start, the state a BIOS boot leaves for a game's first
 * Init (the CD session, 2026-12-17; the owner is AngryEmpath).
 *
 * WHY. Gap 2cb36236 (docs/gap-plan.json): the four games of experiments/cdreach/games4.txt each make one Init "at double speed, idle"
 * (init.2x.idle) - after the BIOS read SYSTEM.CNF and the boot file at double speed near the disc's start and left the drive Paused.
 * hwtests/cd-init times Init from eleven states and cd-init-idle after an Init; neither has this one: the speed change from double to
 * single inside Init, with the head a few hundred sectors from home and the disc still turning at double speed. The program's own Init
 * completes 1.9 ms after the Q of sector -3 (STATUS "cd-lateack's 22% is the held response's own draw"), so its INT2 is where the head
 * meets home on the single-speed spiral after the spin-down - the spin-down's time and the seek's, both modelled, neither measured in
 * this state.
 *
 * WHAT IT DOES. Init, Demute. Then 8 rounds of 5 idles (100, 300, 1000, 2000, 4000 ms after the Pause's INT2, the order rotated): Setloc
 * 00:02:16 + 8 x the round's index (sectors), Setmode 80h, ReadN, 16 INT1s acknowledged, Pause to its INT2, the idle, then Init: its
 * INT3 from the write and its INT2 from the INT3, then GetlocP at once (where the head is: the Q's relative and absolute MSF).
 * Interrupts off, the CD's flags polled psx-spx's way, every wait bounded (CLAUDE.md console rule 1). Only Init, Demute, Setloc,
 * Setmode, ReadN, Pause, GetlocP: no test command, no raw servo. About 70 s.
 *
 * READ IT LIKE THIS. One line a trial: the idle (ms), the round, Init's INT3 from its write and INT2 from the INT3 in system clock
 * cycles (1 ms = 33,869) with each one's first byte, then GetlocP's eight bytes. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-init-home2x --disc --settle=600 --frames=9000` (--disc=xfiles for the
 * SCPH-7001's disc; PSX_MODEL and PSX_CD_FIRMWARE the console's).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define MS(n) ((uint32_t)(n) * 33869u)

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;

static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t p) { idx(0); *CD2 = p; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static bool hasResp() { return (*CD0 & 0x20) != 0; }
static uint8_t resp() { idx(1); return *CD1; }
static void drain() { for (int n = 0; n < 32 && hasResp(); n++) resp(); }   /* rule 1: bounded (the FIFO holds 16) */

/* Wrap-safe: every loop that waits calls now(), far more often than once per 65,536 cycles. */
static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t cycles) { const uint32_t t0 = now(); while (now() - t0 < cycles) {} }

static int timeouts;
struct Got { uint8_t flag, stat; uint32_t t; uint8_t b[8]; uint8_t n; };
/* Wait for a flag (up to `limit` cycles), note when, read up to eight response bytes, drain, acknowledge. A first 1 or 4 is read
 * again (psx-spx "Unstable IRQ Flag polling", CLAUDE.md rule 1). */
static Got take(uint32_t limit = MS(3000)) {
    Got g = { 0, 0, 0, { 0 }, 0 };
    const uint32_t t0 = now();
    for (;;) {
        const uint32_t t = now();
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) f = irqFlag();
        if (f) { g.flag = f; g.t = t; break; }
        if (t - t0 > limit) { g.t = t; timeouts++; return g; }
    }
    while (g.n < 8 && hasResp()) g.b[g.n++] = resp();
    g.stat = g.b[0];
    drain();
    ackAll();
    return g;
}
/* Wait for one flag in particular; any other (an INT1 still arriving) is acknowledged and the wait goes on, bounded. */
static Got want(uint8_t f, uint32_t limit = MS(3000)) {
    const uint32_t t0 = now();
    for (;;) {
        Got g = take(limit);
        if (g.flag == f || g.flag == 5 || g.flag == 0) return g;
        if (now() - t0 > limit) { timeouts++; return g; }
    }
}
static void simple(uint8_t c) { ackAll(); command(c); want(3); }

static uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

struct Row { Got a, b, loc; uint32_t t0; uint8_t ok; };
#define NIDLE 5
#define NROUND 8
static const uint16_t IDLEMS[NIDLE] = { 100, 300, 1000, 2000, 4000 };
static Row row[NROUND][NIDLE];

static Row trial(int r, uint32_t idleMs) {
    Row x = {};
    const int s = 16 + 8 * r;                                   /* 00:02:16 + 8r */
    ackAll(); param(0x00); param(0x02); param(bcd(s)); command(0x02); want(3);   /* Setloc */
    ackAll(); param(0x80); command(0x0E); want(3);                               /* Setmode 80h: double speed */
    ackAll(); command(0x06);                                                     /* ReadN */
    if (want(3).flag != 3) return x;
    for (int k = 0; k < 16; k++) if (want(1).flag != 1) return x;
    ackAll(); command(0x09);                                                     /* Pause */
    if (want(3).flag != 3) return x;
    if (want(2, MS(4000)).flag != 2) return x;
    idle(MS(idleMs));
    ackAll();
    x.t0 = now();
    command(0x0A);                                                               /* Init */
    x.a = take();
    x.b = x.a.flag == 3 ? take(MS(6000)) : Got{};
    ackAll(); command(0x11);                                                     /* GetlocP */
    x.loc = take();
    x.ok = 1;
    return x;
}

int main() {
    printf("\ncdrom/cd-init-home2x\n");
    printf("Init after a double-speed read Paused near the disc's start, against the idle after the Pause (%d rounds). No assertions.\n\n", NROUND);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    ackAll(); command(0x0A); { Got g = take(); if (g.flag == 3) take(MS(6000)); }   /* Init */
    simple(0x0C);                                                                  /* Demute */
    for (int r = 0; r < NROUND; r++)
        for (int k = 0; k < NIDLE; k++) {
            const int i = (k + 2 * r) % NIDLE;
            row[r][i] = trial(r, IDLEMS[i]);
        }

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("Cycles at the system clock (1 ms = 33,869). INT3 from the Init's write, INT2 from the INT3; GetlocP's bytes after.\n");
    for (int i = 0; i < NIDLE; i++)
        for (int r = 0; r < NROUND; r++) {
            const Row &x = row[r][i];
            if (!x.ok) { printf("idle %4u r%d  the read or Pause before it failed\n", (unsigned)IDLEMS[i], r); continue; }
            printf("idle %4u r%d  INT%d %7u (%02x)", (unsigned)IDLEMS[i], r, x.a.flag, (unsigned)(x.a.t - x.t0), x.a.stat);
            if (x.b.flag) printf("   INT%d %9u (%02x)", x.b.flag, (unsigned)(x.b.t - x.a.t), x.b.stat);
            else printf("   no second response");
            printf("   loc INT%d", x.loc.flag);
            for (int k = 0; k < x.loc.n; k++) printf(" %02x", x.loc.b[k]);
            printf("\n");
        }
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-init-home2x: Done.\n");
    for (;;) VSync(0);
}
