/*
 * cdrom/cd-init-circ2x - Init while the head circles home at double speed: where it circles, and whether the wait after Setmode 80h
 * decides the Init's answer (the CD session, 2026-12-17; the owner is AngryEmpath).
 *
 * WHY. Gap 2cb36236 (docs/gap-plan.json). cd-boot-steps' "INIT WHILE CIRCLING AT 2X" (Init, half a second, Setmode 80h, a second,
 * Init) answers its INT2 in 0.11-0.25M cycles on 8 of 21 rows of the SCPH-9001 and 2 of 9 of a borrowed 9001 - and never on the
 * SCPH-7001 (0 of 18), 7501 (0 of ~30) or 1001 (0 of 21), whose rows take 13-25M. The drive programs, run alone, all answer at once
 * on 3-4 rows of 8 (scratch/initcirc/ic.js, experiments/initcirc/): the program answers when no Q past home reaches it before the
 * INT2 goes out. So what the older drives do differently is in the body: either (A) the spindle is not yet at double speed a second
 * after Setmode 80h, or (B) the head circles somewhere else at 2X (cd-boot-steps' 1X hold after Init: the 7001 00:01:67-00:02:00,
 * the emulator 00:01:65-00:01:73), so a Q past home always comes first. A's shape: the answer moves with the wait; B's: it does not.
 *
 * WHAT IT DOES. Init, Demute. Then 4 rounds of 4 waits x 2 (with and without polling), the order rotated: Init to its INT2, 500 ms,
 * Setmode 80h, the wait (600, 1000, 2000 or 4000 ms) - in a POLL trial GetlocP every 10 ms for the first 1200 ms of it and for 200 ms
 * ending 100 ms before the Init (absolute sectors kept), none in the last 100 ms - then Init: its INT3 from the write and its INT2
 * from the INT3, then GetlocP. Interrupts off, the CD's flags polled psx-spx's way, every wait bounded (CLAUDE.md console rule 1).
 * Only Init, Demute, Setmode, GetlocP: no test command, no raw servo. About 2 minutes.
 *
 * READ IT LIKE THIS. One line a trial: the wait (ms), poll or not, the round, Init's INT3 and INT2 (system clock cycles, 1 ms =
 * 33,869), GetlocP's absolute MSF after. A poll trial then prints its polls as runs of climbing sectors, lo..hi(count): the first
 * 1200 ms after Setmode 80h (the speed change), then the 200 ms before the Init. "--" a poll answered with no INT3. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-init-circ2x --disc --settle=600 --frames=12000` (--disc=xfiles for the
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
static void idleUntil(uint32_t t) { while ((int32_t)(now() - t) < 0) {} }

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
/* Wait for one flag in particular; any other is acknowledged and the wait goes on, bounded. */
static Got want(uint8_t f, uint32_t limit = MS(3000)) {
    const uint32_t t0 = now();
    for (;;) {
        Got g = take(limit);
        if (g.flag == f || g.flag == 5 || g.flag == 0) return g;
        if (now() - t0 > limit) { timeouts++; return g; }
    }
}
static void simple(uint8_t c) { ackAll(); command(c); want(3); }

static int unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
#define NOQ (-32768)
/* GetlocP: the absolute sector (LBA, 00:02:00 = 0), or NOQ */
static int16_t locp(Got *out = 0) {
    ackAll(); command(0x11);
    Got g = take(MS(100));
    if (out) *out = g;
    if (g.flag != 3 || g.n < 8) return NOQ;
    return (int16_t)((unbcd(g.b[5]) * 60 + unbcd(g.b[6])) * 75 + unbcd(g.b[7]) - 150);
}

#define NPA 120   /* polls in the first 1200 ms */
#define NPB 20    /* polls in the 200 ms ending 100 ms before the Init */
struct Row { Got a, b, loc; uint32_t t0; uint8_t ok; int16_t pa[NPA], pb[NPB]; uint8_t na, nb; };
#define NW 4
#define NROUND 4
static const uint16_t WAITMS[NW] = { 600, 1000, 2000, 4000 };
static Row row[NROUND][NW][2];

static void init(Got *a, Got *b) {
    ackAll(); command(0x0A);
    *a = take();
    if (a->flag == 3) *b = take(MS(6000)); else *b = Got{};
}

static void trial(Row &x, uint32_t waitMs, int poll) {
    Got a0, b0;
    init(&a0, &b0);
    if (b0.flag != 2) return;
    idleUntil(now() + MS(500));
    ackAll(); param(0x80); command(0x0E); if (want(3).flag != 3) return;     /* Setmode 80h */
    const uint32_t ts = now(), tInit = ts + MS(waitMs);
    if (poll) {
        for (int k = 0; k < NPA && k * 10 + 10 <= (int)waitMs - 100; k++) { idleUntil(ts + MS(10 * k)); x.pa[x.na++] = locp(); }
        const uint32_t tb = tInit - MS(300);
        for (int k = 0; k < NPB; k++) {
            const uint32_t tk = tb + MS(10 * k);
            if ((int32_t)(tk - ts) < (int32_t)MS(1200)) continue;   /* inside the first window already */
            idleUntil(tk); x.pb[x.nb++] = locp();
        }
    }
    idleUntil(tInit);
    ackAll();
    x.t0 = now();
    init(&x.a, &x.b);
    locp(&x.loc);
    x.ok = 1;
}

static void runs(const int16_t *p, int n) {
    int i = 0, shown = 0;
    while (i < n && shown < 24) {
        if (p[i] == NOQ) { int j = i; while (j < n && p[j] == NOQ) j++; printf(" --(%d)", j - i); i = j; shown++; continue; }
        int j = i + 1;
        while (j < n && p[j] != NOQ && p[j] >= p[j - 1]) j++;
        printf(" %d..%d(%d)", p[i], p[j - 1], j - i);
        i = j; shown++;
    }
    if (i < n) printf(" ...");
}

int main() {
    printf("\ncdrom/cd-init-circ2x\n");
    printf("Init while the head circles home at double speed, against the wait after Setmode 80h, with and without GetlocP polls (%d rounds). No assertions.\n\n", NROUND);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    { Got a, b; init(&a, &b); }
    simple(0x0C);                                                                  /* Demute */
    for (int r = 0; r < NROUND; r++)
        for (int k = 0; k < 2 * NW; k++) {
            const int i = (k + 3 * r) % (2 * NW);
            row[r][i >> 1][i & 1] = Row{};
            trial(row[r][i >> 1][i & 1], WAITMS[i >> 1], i & 1);
        }

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("Cycles at the system clock (1 ms = 33,869). INT3 from the Init's write, INT2 from the INT3; GetlocP's absolute MSF after.\n");
    printf("Polls: absolute sectors (00:02:00 = 0) as runs of climbing sectors lo..hi(count).\n");
    for (int w = 0; w < NW; w++)
        for (int p = 0; p < 2; p++)
            for (int r = 0; r < NROUND; r++) {
                const Row &x = row[r][w][p];
                printf("wait %4u %s r%d", (unsigned)WAITMS[w], p ? "poll" : "none", r);
                if (!x.ok) { printf("  the Init or Setmode before it failed\n"); continue; }
                printf("  INT%d %7u", x.a.flag, (unsigned)(x.a.t - x.t0));
                if (x.b.flag) printf("   INT%d %9u", x.b.flag, (unsigned)(x.b.t - x.a.t));
                else printf("   no second response");
                if (x.loc.flag == 3 && x.loc.n >= 8) printf("   loc %02x:%02x:%02x\n", x.loc.b[5], x.loc.b[6], x.loc.b[7]);
                else printf("   loc INT%d\n", x.loc.flag);
                if (p) {
                    printf("    first:"); runs(x.pa, x.na); printf("\n");
                    if (x.nb) { printf("    before:"); runs(x.pb, x.nb); printf("\n"); }
                }
            }
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-init-circ2x: Done.\n");
    for (;;) VSync(0);
}
