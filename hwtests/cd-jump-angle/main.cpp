/*
 * cdrom/cd-jump-angle - where a 40-track jump lands by the disc's angle when it starts: the same jump out and in from
 * three places, started at twelve points spread over one turn (2026-12-18)
 *
 * WHY. cd-jump-radius (2026-12-18, the SCPH-7001 x2) found the program's 2N-track jumps landing 2-9 tracks off the
 * emulator's exact 2N - but not as a shortfall by N: at 26:42 and 44:30 the console lands toward the hub both OUT and
 * IN, at 06:42 away from it both ways, and at 00:10 the sign changes between two rounds of one run. A disc on the
 * spindle is off-centre (eccentricity), so its tracks sweep under a still lens once a turn; a jump that counts tracks
 * against a moving pattern, or ends by time, lands by the angle it started at. This starts the same jump at twelve
 * angles a turn apart and prints each start, so a landing that follows the angle (a sinusoid over one turn, the same
 * in both directions) is told from one that does not.
 *
 * WHAT IT DOES. Interrupts off, the CD polled psx-spx's way, every wait bounded, Timer 2 at the system clock unwrapped.
 * Init; Setmode 20h (single speed); the sector time P from eight INT1s. Per trial (one round; three starts B; out and
 * in; twelve start points j = 0..11, a twelfth of B's turn apart - The X-Files' sectors a turn at B, cdservo.js
 * GEOMETRY): Setloc B, ReadN; at the INT1 of sector B + 8 + q, wait f sectors (j / 12 of a turn = q + f sectors), Setloc
 * B +- 40 tracks, ReadN at its INT3, GetlocP every quarter sector until the first INT1 at the target (or 800 ms); Pause.
 * Only the drive's own commands (Setloc, ReadN, Pause, Setmode, Init) and GetlocP.
 *
 * READ IT LIKE THIS. "B mm:ss:ff out|in j: from s+f INT1 t=sector : t:off ..." - s the sector whose INT1 started the
 * wait, f its added fraction (hundredths of a sector), then as cd-jump-radius: the first point after the start is the
 * landing.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-angle --disc --settle=600 --frames=18000 --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

/* JA_MODE: Setmode's byte - 20h single speed; hwtests/cd-jump-angle2x builds this source with A0h (double speed). */
#ifndef JA_MODE
#define JA_MODE 0x20
#define JA_NAME "cd-jump-angle"
#endif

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

/* The three starts, 40 tracks at each in sectors, and the twelve start points in hundredths of a sector (j / 12 of
 * The X-Files' turn at B: 9.47, 12.73 and 18.23 sectors - r0 24.8 mm, pitch 1.6 um, 1.24 m/s, cdservo.js GEOMETRY). */
#ifndef JA_CUSTOM
#define NB 3
#define NJ 12
static const int BASE[NB] = { 600, 60000, 200000 };
static const int DIST[NB] = { 379, 509, 729 };
static const int PH[NB][NJ] = { { 0, 79, 158, 237, 316, 395, 474, 553, 632, 710, 789, 868 },
                                { 0, 106, 212, 318, 424, 530, 636, 742, 848, 955, 1061, 1167 },
                                { 0, 152, 304, 456, 608, 759, 911, 1063, 1215, 1367, 1519, 1671 } };
#endif

#define NT (NB * 2 * NJ)
#define NP 16
struct Trial { int B, tgt, s1, from; int16_t d; uint8_t j, f1, np; uint16_t fr; uint32_t t1; uint32_t pt[NP]; int16_t ps[NP]; };
static Trial tr[NT]; static int ntr;

static bool nearL(const Got &g, int l0) { const int l = lbaOf(g.b[1], g.b[2], g.b[3]); return l > l0 - 60 && l < l0 + 60; }

/* One trial: reading at B, the INT1 of sector B + 8 + q, f hundredths of P more, then Setloc tgt; ReadN at its INT3;
 * GetlocP every quarter sector until the first INT1 at the target (or 800 ms). */
static void trial(uint32_t P, int B, int d, int j, int ph) {
    Trial &r = tr[ntr++]; r.B = B; r.d = (int16_t)d; r.tgt = B + d; r.j = (uint8_t)j; r.np = 0; r.f1 = 0; r.t1 = 0; r.s1 = -1; r.from = -1;
    const int tgt = r.tgt, q = ph / 100; r.fr = (uint16_t)(ph % 100);
    setloc((uint32_t)B); ackAll(); command(0x06); takeKind(3);
    Got s; s.flag = 0; s.t = 0;
    for (int i = 0; i < 40; i++) {                              /* the INT1 of sector B + 8 + q (or the first past it) */
        const Got g = takeKind(1, MS(1500), true);
        if (g.flag != 1) { r.f1 = g.flag; return; }
        const int l = lbaOf(g.b[1], g.b[2], g.b[3]);
        if (l >= B + 8 + q && l < B + 60) { s = g; r.from = l; break; }
    }
    if (r.from < 0) { r.f1 = 9; return; }
    const uint32_t due = s.t + P * r.fr / 100u;   /* P ~451,000 x 99 fits 32 bits */
    while ((int32_t)(now() - due) < 0) {}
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
        const uint32_t due2 = now() + P / 4;
        Got g; g.flag = 0;
        while ((int32_t)(now() - due2) < 0) { const uint8_t f = irqFlag(); if (f) { g = take(MS(50), true); break; } }
        if (g.flag == 1 && nearL(g, tgt)) { r.f1 = 1; r.t1 = g.t - tw; r.s1 = lbaOf(g.b[1], g.b[2], g.b[3]); return; }
        if (g.flag == 5) { r.f1 = 5; return; }
        ackAll(); command(0x11);                                /* GetlocP; an INT1 may come before its INT3 */
        for (int i = 0; i < 4; i++) {
            const Got qq = take(MS(50), true);
            if (!qq.flag) break;
            if (qq.flag == 1 && !r.f1 && nearL(qq, tgt)) { r.f1 = 1; r.t1 = qq.t - tw; r.s1 = lbaOf(qq.b[1], qq.b[2], qq.b[3]); continue; }
            if (qq.flag == 3 && qq.n >= 8) {
                const int16_t o = (int16_t)(lbaOf(qq.b[5], qq.b[6], qq.b[7]) - tgt);
                if (o != last && r.np < NP) { r.pt[r.np] = qq.t - tw; r.ps[r.np] = o; r.np++; last = o; }
                break;
            }
            if (qq.flag == 3 || qq.flag == 5) break;
        }
        if (r.f1) return;
    }
}

int main() {
    printf("\ncdrom/%s (Setmode %02Xh)\n", JA_NAME, JA_MODE);
#ifdef JA_CUSTOM
    printf("Jumps of several sizes out and in, each started at twelve points over one turn: where each lands. About six minutes.\n\n");
#else
    printf("A 40-track jump out and in from three places, started at twelve points over one turn: where each lands. About three minutes.\n\n");
#endif
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    initDrive();
    setmode(JA_MODE);
    setloc(BASE[0]); ackAll(); command(0x06); take();
    uint32_t t1 = takeKind(1).t, tl = t1;
    for (int i = 0; i < 8; i++) tl = takeKind(1).t;
    const uint32_t P = (tl - t1) / 8;
    pauseAll();
    for (int b = 0; b < NB; b++)
        for (int k = 0; k < 2; k++)
            for (int j = 0; j < NJ; j++) {
                const int sgn = ((k + b) & 1) ? -1 : 1;
                trial(P, BASE[b], sgn * DIST[b], j, PH[b][j]);
                pauseAll();
            }

    printf("sector time P %u cycles. Per trial: start B, out / in, start point j, the sector whose INT1 began the wait +\n", (unsigned)P);
    printf("hundredths of a sector, the first INT1 (M cycles from the Setloc's write) = its sector, then time:sector-less-target\n");
    printf("where GetlocP's sector changed:\n");
    for (int i = 0; i < ntr; i++) {
        const Trial &r = tr[i];
        printf("B "); msf(r.B); printf(" %s %2d: ", r.d > 0 ? "out" : "in ", (int)r.j);
#ifdef JA_CUSTOM
        printf("d=%d ", r.d > 0 ? (int)r.d : -(int)r.d);   /* JA_CUSTOM: several distances at one start */
#endif
        printf("from %d+%02u ", r.from, (unsigned)r.fr);
        if (r.f1 == 1) { printf("INT1 %u.%02u=", (unsigned)(r.t1 / 1000000u), (unsigned)((r.t1 % 1000000u) / 10000u)); msf(r.s1); }
        else printf("INT%d", r.f1);
        printf(" :"); for (int jj = 0; jj < r.np; jj++) printf(" %u.%02u:%d", (unsigned)(r.pt[jj] / 1000000u), (unsigned)((r.pt[jj] % 1000000u) / 10000u), (int)r.ps[jj]);
        printf("\n");
    }
    printf("waits that ran out: %d\n", timeouts);

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncdrom/%s: Done.\n", JA_NAME);
    for (;;) VSync(0);
}
