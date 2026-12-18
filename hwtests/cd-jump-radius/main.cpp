/*
 * cdrom/cd-jump-radius - where the drive program's 2N-track jumps land, by where on the disc they start: the same
 * 32-56 track jumps outward and inward from five places, 00:10 to 44:30 (2026-12-18)
 *
 * WHY. A 2N-track jump (the servo's auto sequence: kick, count N on MIRR, brake) lands short of 2N tracks on the other
 * consoles (cdservo.js JUMP_2N_SHORT, measured by cd-seek-path2 from 00:02), and the SCPH-7001 was set to land exact
 * (v0.377.422, from cd-seek-path3..9). cd-head-path (2026-12-18) shows the 7001 short too near the hub, 1-3 tracks at
 * N 16-25 outward - but its cd-seek-path5 rows land LONG outward at 13:20 and 3-9 tracks SHORT at 44:30. One N-only
 * shortfall cannot fit all three; this prints the same jumps from each place, both ways, so the shape (by radius, by
 * direction, by N) is read off one program instead of fitted across three.
 *
 * WHAT IT DOES. Interrupts off, the CD polled psx-spx's way, every wait bounded, Timer 2 at the system clock unwrapped.
 * Init; Setmode 20h (single speed); the sector time P from eight INT1s. Per trial (two rounds; five starts B; out and
 * in, their order alternating; four distances of about 32, 40, 48, 56 tracks at B - the disc's own sectors a turn):
 * Setloc B, ReadN, three INT1s at B; then at the next INT1, Setloc B +- d, ReadN at its INT3, and GetlocP every quarter
 * sector until the first INT1 at the target (or 800 ms), kept where its sector changes; Pause.
 * Only the drive's own commands (Setloc, ReadN, Pause, Setmode, Init) and GetlocP.
 *
 * READ IT LIKE THIS. "B mm:ss:ff out|in d rN: INT1 t=sector : t:off ..." - t in M cycles from the Setloc's write, off
 * the GetlocP sector less the target. The first point after the jump is where it landed; the console against the
 * emulator's exact 2N, divided by the sectors a turn at B, is the jump's shortfall in tracks.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-radius --disc --settle=600 --frames=18000 --quiet=6000`.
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
static void param(uint8_t v) { idx(0); *CD2 = v; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static uint8_t resp() { idx(1); return *CD1; }
static bool hasResp() { return (*CD0 & 0x20) != 0; }
static void drain() { for (int n = 0; n < 32 && hasResp(); n++) resp(); }   /* rule 1: bounded (the FIFO holds 16) */
static void want(bool on) { idx(0); *CD3 = on ? 0x80 : 0x00; }
static uint8_t data() { idx(0); return *CD2; }
static uint8_t bcd(uint32_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static uint32_t unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t cycles) { const uint32_t t0 = now(); while (now() - t0 < cycles) {} }
static int timeouts;

/* The next interrupt (cd-head's take): which, up to 8 response bytes, when; drained and acknowledged. For an INT1 with
 * `hdr`, the sector's header (BFRD, three bytes) in b[1..3]. A first read of 1 or 4 is read again (CONSOLE RULE 1). */
struct Got { uint8_t flag, n, b[8]; uint32_t t; };
static Got take(uint32_t limit = MS(3000), bool hdr = false) {
    Got g; g.flag = 0; g.n = 0; g.t = 0;
    const uint32_t t0 = now();
    for (;;) {
        const uint32_t t = now();
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) { const uint8_t f2 = irqFlag(); if (f2) f = f2; }
        if (f) { g.flag = f; g.t = t; break; }
        if (t - t0 > limit) { g.t = t; timeouts++; return g; }
    }
    while (hasResp() && g.n < 8) g.b[g.n++] = resp();
    drain();
    if (g.flag == 1 && hdr) { want(true); g.b[1] = data(); g.b[2] = data(); g.b[3] = data(); want(false); }
    ackAll();
    return g;
}
static Got takeKind(uint8_t k, uint32_t limit = MS(3000), bool hdr = false) {
    for (int i = 0; i < 64; i++) { const Got g = take(limit, hdr); if (!g.flag || g.flag == k || g.flag == 5) return g; }
    Got z; z.flag = 0; z.n = 0; z.t = 0; return z;
}
static void setloc(uint32_t lba) {
    const uint32_t a = lba + 150;
    ackAll(); param(bcd(a / 4500)); param(bcd((a / 75) % 60)); param(bcd(a % 75)); command(0x02); takeKind(3);
}
static void setmode(uint8_t m) { ackAll(); param(m); command(0x0E); takeKind(3); }
static void pauseAll() { ackAll(); command(0x09); for (int i = 0; i < 24; i++) { const Got g = take(MS(2000)); if (!g.flag || g.flag == 2) break; } idle(MS(1)); ackAll(); drain(); }
static void initDrive() { ackAll(); command(0x0A); take(); takeKind(2, MS(5000)); }
static int lbaOf(uint8_t m, uint8_t s, uint8_t f) { return (int)((unbcd(m) * 60 + unbcd(s)) * 75 + unbcd(f)) - 150; }
static void msf(int lba) { const int a = lba + 150; printf("%02d:%02d:%02d", a / 4500, (a / 75) % 60, a % 75); }

/* The five starts and, at each, about 32 / 40 / 48 / 56 tracks in sectors: The X-Files' turn (r0 24.8 mm, pitch 1.6 um,
 * 1.24 m/s - cdservo.js GEOMETRY, within 0.1% on nine consoles) gives 9.5, 11.2, 12.7, 15.3 and 18.2 sectors a turn. */
#define NB 5
#define ND 4
static const int BASE[NB] = { 600, 30000, 60000, 120000, 200000 };
static const int DIST[NB][ND] = { { 303, 379, 455, 530 }, { 358, 448, 538, 627 }, { 407, 509, 611, 713 },
                                  { 490, 613, 736, 858 }, { 583, 729, 875, 1021 } };

#define NT (2 * NB * 2 * ND)
#define NP 20
struct Trial { int B, tgt, s1; int16_t d; uint8_t f1, np; uint32_t t1; uint32_t pt[NP]; int16_t ps[NP]; };
static Trial tr[NT]; static int ntr;

static bool nearL(const Got &g, int l0) { const int l = lbaOf(g.b[1], g.b[2], g.b[3]); return l > l0 - 60 && l < l0 + 60; }

/* Reading at B: Setloc B, ReadN, INT1s until three come from near B (or the bound). */
static void readAt(int B) {
    setloc((uint32_t)B); ackAll(); command(0x06); takeKind(3);
    for (int i = 0, k = 0; i < 40 && k < 3; i++) { const Got g = takeKind(1, MS(1500), true); if (g.flag != 1) break; if (nearL(g, B)) k++; }
}

/* One trial: at the next INT1, Setloc tgt; ReadN at its INT3; GetlocP every quarter sector until the first INT1 at the
 * target (or 800 ms). */
static void trial(uint32_t P, int B, int d) {
    Trial &r = tr[ntr++]; r.B = B; r.d = (int16_t)d; r.tgt = B + d; r.np = 0; r.f1 = 0; r.t1 = 0; r.s1 = -1;
    const int tgt = r.tgt;
    takeKind(1);
    const uint32_t a = (uint32_t)tgt + 150;
    ackAll(); param(bcd(a / 4500)); param(bcd((a / 75) % 60)); param(bcd(a % 75));
    const uint32_t tw = now();
    command(0x02);                                              /* Setloc; ReadN at its INT3 (an old sector's INT1 may come first) */
    for (int i = 0; i < 8; i++) { const Got g = take(MS(400), true); if (!g.flag || g.flag == 3 || g.flag == 5) break; }
    ackAll(); command(0x06);
    for (int i = 0; i < 8; i++) {
        const Got g = take(MS(400), true);
        if (!g.flag || g.flag == 5) { r.f1 = g.flag; return; }
        if (g.flag == 3) break;
        if (g.flag == 1 && nearL(g, tgt)) { r.f1 = 1; r.t1 = g.t - tw; r.s1 = lbaOf(g.b[1], g.b[2], g.b[3]); return; }
    }
    int16_t last = -32000;
    while (now() - tw < MS(800)) {
        const uint32_t due = now() + P / 4;
        Got g; g.flag = 0;
        while ((int32_t)(now() - due) < 0) { const uint8_t f = irqFlag(); if (f) { g = take(MS(50), true); break; } }
        if (g.flag == 1 && nearL(g, tgt)) { r.f1 = 1; r.t1 = g.t - tw; r.s1 = lbaOf(g.b[1], g.b[2], g.b[3]); return; }
        if (g.flag == 5) { r.f1 = 5; return; }
        ackAll(); command(0x11);                                /* GetlocP; an INT1 may come before its INT3 */
        for (int i = 0; i < 4; i++) {
            const Got q = take(MS(50), true);
            if (!q.flag) break;
            if (q.flag == 1 && !r.f1 && nearL(q, tgt)) { r.f1 = 1; r.t1 = q.t - tw; r.s1 = lbaOf(q.b[1], q.b[2], q.b[3]); continue; }
            if (q.flag == 3 && q.n >= 8) {
                const int16_t o = (int16_t)(lbaOf(q.b[5], q.b[6], q.b[7]) - tgt);
                if (o != last && r.np < NP) { r.pt[r.np] = q.t - tw; r.ps[r.np] = o; r.np++; last = o; }
                break;
            }
            if (q.flag == 3 || q.flag == 5) break;
        }
        if (r.f1) return;
    }
}

int main() {
    printf("\ncdrom/cd-jump-radius\n");
    printf("2N-track jumps of 32-56 tracks, out and in, from five places on the disc: where each lands. About three minutes.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    initDrive();
    setmode(0x20);
    setloc(BASE[0]); ackAll(); command(0x06); take();
    uint32_t t1 = takeKind(1).t, tl = t1;
    for (int i = 0; i < 8; i++) tl = takeKind(1).t;
    const uint32_t P = (tl - t1) / 8;
    pauseAll();
    for (int round = 0; round < 2; round++)
        for (int b = 0; b < NB; b++)
            for (int k = 0; k < 2; k++) {
                const int sgn = ((k + round + b) & 1) ? -1 : 1;
                for (int j = 0; j < ND; j++) {
                    readAt(BASE[b]);
                    trial(P, BASE[b], sgn * DIST[b][j]);
                    pauseAll();
                }
            }

    printf("sector time P %u cycles. Per trial: start B, out / in and d sectors, the first INT1 (M cycles from the Setloc's\n", (unsigned)P);
    printf("write) = its sector, then time:sector-less-target where GetlocP's sector changed:\n");
    for (int i = 0; i < ntr; i++) {
        const Trial &r = tr[i];
        printf("B "); msf(r.B); printf(" %s %4d r%d: ", r.d > 0 ? "out" : "in ", r.d > 0 ? r.d : -r.d, i / (NT / 2));
        if (r.f1 == 1) { printf("INT1 %u.%02u=", (unsigned)(r.t1 / 1000000u), (unsigned)((r.t1 % 1000000u) / 10000u)); msf(r.s1); }
        else printf("INT%d", r.f1);
        printf(" :"); for (int j = 0; j < r.np; j++) printf(" %u.%02u:%d", (unsigned)(r.pt[j] / 1000000u), (unsigned)((r.pt[j] % 1000000u) / 10000u), (int)r.ps[j]);
        printf("\n");
    }
    printf("waits that ran out: %d\n", timeouts);

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncdrom/cd-jump-radius: Done.\n");
    for (;;) VSync(0);
}
