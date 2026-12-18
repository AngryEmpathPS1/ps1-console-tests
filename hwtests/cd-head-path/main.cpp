/*
 * cdrom/cd-head-path - the head's path through cd-head's NEW READ seeks: where a 300-540 sector jump from 00:02 lands
 * near the hub, and whether the first sector comes on that pass or a turn later (2026-12-18)
 *
 * WHY. cd-head's NEW READ rows (a single-speed read of 00:02:16, then Setloc 00:06:16 + 20n and ReadN D cycles before a
 * sector is due) are the largest part of its error on the SCPH-7001: the first INT1 at the target comes 3.7-13.3M cycles
 * after the Setloc, by whole turns, and the console's two runs of 2026-12-17 agree row by row - while the emulator under
 * the drive's own program is a turn early or late on most rows. On the emulator (a trace of the program's Q frames) the
 * jump lands 0-7 sectors before the target: 4 or more before and the read takes it on that pass (3.9-6.4M); 0-2 before
 * and the program lets it pass, jumps back and takes it a turn later (10-12M). cd-seek-coast shows the program's short
 * jumps landing as the consoles' at 00:15 and 29:00, but no console path exists this near the hub (about 9 sectors a
 * turn). This prints it: GetlocP answers mid-seek from the drive's latest Q (cd-seek-path).
 *
 * WHAT IT DOES. Interrupts off, the CD polled psx-spx's way, every wait bounded, Timer 2 at the system clock unwrapped.
 * Init; Setmode 20h; ReadN 00:02:16 and the sector time P measured over eight INT1s, as cd-head. Per trial (two rounds,
 * n = 0..11, D = 10,000 n): at the next INT1's due time less D, Setloc 00:06:16 + 20 n, ReadN at its INT3; then
 *   CONTROL  nothing until the first INT1 (cd-head's own row, here for the polling's effect);
 *   POLLED   GetlocP every quarter sector from the ReadN's INT3 to the first INT1, kept where the sector changes.
 * Each with the first INT1's time from the Setloc's write and its header's sector; then Pause and ReadN 00:02:16 again.
 * Only the drive's own commands (Setloc, ReadN, Pause, Setmode, Init) and GetlocP.
 *
 * READ IT LIKE THIS. "D n ctl" and "D n pol" rows: INT1 time (M cycles) = its sector; then for pol, time:sector-less-
 * target where GetlocP's sector changed. The last point before the INT1 says where the head was when it took the target;
 * a fall of about a track after passing the target is the jump back. A pol row far from its ctl row: the polling moved it.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-head-path --disc --settle=600 --frames=12000 --quiet=6000`.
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

#define NT 48
#define NP 48
struct Trial { uint32_t D, t1; int tgt, s1; uint8_t pol, f1; uint8_t np; uint32_t pt[NP]; int16_t ps[NP]; };
static Trial tr[NT]; static int ntr;

/* An INT1's sector near the target: an old read's sector can come before the ReadN's INT3 (cd-head) and is passed over. */
static bool nearT(const Got &g, int tgt) { const int l = lbaOf(g.b[1], g.b[2], g.b[3]); return l > tgt - 60 && l < tgt + 60; }

/* One trial: at the next INT1's due time less D, Setloc tgt; ReadN at its INT3; then (pol) GetlocP every quarter sector
 * until the first INT1 (or 600 ms). The first INT1's time from the Setloc's write and its sector. */
static void trial(uint32_t P, uint32_t D, int tgt, bool pol) {
    Trial &r = tr[ntr++]; r.D = D; r.tgt = tgt; r.pol = pol; r.np = 0; r.f1 = 0; r.t1 = 0; r.s1 = -1;
    const Got s = takeKind(1);
    while ((int32_t)(now() - (s.t + P - D)) < 0) {}
    const uint32_t a = (uint32_t)tgt + 150;
    ackAll(); param(bcd(a / 4500)); param(bcd((a / 75) % 60)); param(bcd(a % 75));
    const uint32_t tw = now();
    command(0x02);                                              /* Setloc; ReadN at its INT3 (an old sector's INT1 may come first) */
    for (int i = 0; i < 8; i++) { const Got g = take(MS(400), true); if (!g.flag || g.flag == 3 || g.flag == 5) break; }
    ackAll(); command(0x06);
    for (int i = 0; i < 8; i++) {                               /* the ReadN's INT3 (no old sector comes after it: cd-head) */
        const Got g = take(MS(400), true);
        if (!g.flag || g.flag == 5) { r.f1 = g.flag; return; }
        if (g.flag == 3) break;
        if (g.flag == 1 && nearT(g, tgt)) { r.f1 = 1; r.t1 = g.t - tw; r.s1 = lbaOf(g.b[1], g.b[2], g.b[3]); return; }
    }
    int16_t last = -32000;
    while (now() - tw < MS(600)) {
        if (pol) {
            const uint32_t due = now() + P / 4;
            Got g; g.flag = 0;
            while ((int32_t)(now() - due) < 0) { const uint8_t f = irqFlag(); if (f) { g = take(MS(50), true); break; } }
            if (g.flag == 1 && nearT(g, tgt)) { r.f1 = 1; r.t1 = g.t - tw; r.s1 = lbaOf(g.b[1], g.b[2], g.b[3]); return; }
            if (g.flag == 5) { r.f1 = 5; return; }
            ackAll(); command(0x11);                            /* GetlocP; an INT1 may come before its INT3 */
            for (int i = 0; i < 4; i++) {
                const Got q = take(MS(50), true);
                if (!q.flag) break;
                if (q.flag == 1 && !r.f1 && nearT(q, tgt)) { r.f1 = 1; r.t1 = q.t - tw; r.s1 = lbaOf(q.b[1], q.b[2], q.b[3]); continue; }
                if (q.flag == 3 && q.n >= 8) {
                    const int16_t d = (int16_t)(lbaOf(q.b[5], q.b[6], q.b[7]) - tgt);
                    if (d != last && r.np < NP) { r.pt[r.np] = q.t - tw; r.ps[r.np] = d; r.np++; last = d; }
                    break;
                }
                if (q.flag == 3 || q.flag == 5) break;
            }
            if (r.f1) return;
        } else {
            const Got g = take(MS(600), true);
            if (g.flag == 1 && !nearT(g, tgt)) continue;
            if (g.flag == 1) { r.f1 = 1; r.t1 = g.t - tw; r.s1 = lbaOf(g.b[1], g.b[2], g.b[3]); }
            else r.f1 = g.flag;
            return;
        }
    }
}

int main() {
    printf("\ncdrom/cd-head-path\n");
    printf("cd-head's NEW READ seeks with and without GetlocP every quarter sector: where the jump lands. About a minute.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    initDrive();
    setmode(0x20);
    setloc(16); ackAll(); command(0x06); take();
    uint32_t t1 = takeKind(1).t, tl = t1;
    for (int i = 0; i < 8; i++) tl = takeKind(1).t;
    const uint32_t P = (tl - t1) / 8;
    for (int round = 0; round < 2; round++)
        for (int nn = 0; nn < 12; nn++)
            for (int k = 0; k < 2; k++) {
                trial(P, 10000u * (uint32_t)nn, 316 + 20 * nn, ((k + round) & 1) != 0);
                pauseAll();                                     /* back to a read of 00:02:16 for the next trial */
                setloc(16); ackAll(); command(0x06); takeKind(3);
                takeKind(1); takeKind(1);
            }
    pauseAll();

    printf("sector time P %u cycles. Per trial: D, ctl / pol, the first INT1 (M cycles from the Setloc's write) = its sector,\n", (unsigned)P);
    printf("then (pol) time:sector-less-target where GetlocP's sector changed:\n");
    for (int i = 0; i < ntr; i++) {
        const Trial &r = tr[i];
        printf("D %6u ", (unsigned)r.D); msf(r.tgt); printf(" %s r%d: ", r.pol ? "pol" : "ctl", i / 24);
        if (r.f1 == 1) { printf("INT1 %u.%02u=", (unsigned)(r.t1 / 1000000u), (unsigned)((r.t1 % 1000000u) / 10000u)); msf(r.s1); }
        else printf("INT%d", r.f1);
        if (r.pol) { printf(" :"); for (int j = 0; j < r.np; j++) printf(" %u.%02u:%d", (unsigned)(r.pt[j] / 1000000u), (unsigned)((r.pt[j] % 1000000u) / 10000u), (int)r.ps[j]); }
        printf("\n");
    }
    printf("waits that ran out: %d\n", timeouts);

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncdrom/cd-head-path: Done.\n");
    for (;;) VSync(0);
}
