/*
 * cdrom/cd-jump-seat - the once-a-turn swing of a 2N jump, in ~3 minutes, to be run once per SEATING of the disc (the CD session,
 * 2026-12-22)
 *
 * WHY. hwtests/cd-jump-pair2 (13 minutes) on two consoles and two discs, swapped: the swing's size read as the console's (x1.35) and the
 * disc's (x1.17) - until the same disc re-seated in the same console read x1.34 itself, its phase turned by 0.38. So the seat has to be
 * drawn several times on each console, and the test has to be short.
 *
 * WHAT IT DOES. cd-jump-pair2's cells (SeekL to the origin, 300 ms, SeekL D outward, w ms, then the measured SeekL, D on, S, or back, R;
 * single speed, IN = 05:00 and OUT = FAR less 9,000), at 16 waits a sixteenth of the disc's turn apart, twice. The measured seek is polled only
 * for its first ~0.15 s (its first jump is over by then), then left 0.1 s to finish: a polled SeekL never gets its INT2.
 *
 * READ IT LIKE THIS. As cd-jump-pair2: "IN|OUT S|R w<ms> : <seek 1's INT2> : || <0.00> : <path>"; experiments/jr/swingfit.js <disc>
 * <log> --turn gives the swing's size and phase. The phase says whether the disc was turned (runs on one seat repeat within ~0.08 turn).
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-seat --disc=<a long disc> --settle=600 --frames=30000 --quiet=10000`.
 */
#define CDSEEKFAR_NO_MAIN
#include "../cd-jump-ctx/main.cpp"

static void waitCyc(uint32_t cyc) { const uint32_t t0 = now(); while (now() - t0 < cyc) {} }
static uint32_t isqrt(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static uint32_t radius(int32_t lba) { return isqrt(630000000u + 636600u * (uint32_t)((lba + 150) / 75)); }   /* um; cd-jump-lean's */
static const uint32_t MS = 33869u;
/* SeekL with GetlocP every `gap` cycles for `span` cycles from its command, every answer kept; then 0.1 s to finish in. */
static void shortPath(uint32_t lba, uint32_t gap, uint32_t span) {
    setloc(lba); np = 0;
    const uint32_t t0 = now();
    command(0x15);
    if (waitInt(3) != 3) { drain(); ackAll(); return; }
    drain(); ackAll();
    uint32_t t2 = 0; int32_t last = -99999;
    while (!t2 && now() - t0 < span) {
        const uint32_t tw = now();
        while (now() - tw < gap) {}
        command(0x11);
        int kind = 0; const int32_t sec = answer(&kind, t0, &t2);
        if (!kind) break;
        if ((last == -99999 || sec < 0 || sec - last > 2 || last - sec > 2) && np < NP) { pathT[np] = now() - t0; pathS[np] = sec; np++; }
        if (sec >= 0) last = sec;
    }
    waitCyc(100 * MS); drain(); ackAll();   /* no INT2 comes, polling stopped or not (64 of 64 on the virtual console): the seek is over by now */
}
int main() {
    printf("\ncdrom/cd-jump-seat\n");
    printf("The once-a-turn swing of a 2N jump, for one seating of the disc: cd-jump-pair2's cells at 16 waits a sixteenth of a turn\n");
    printf("apart, the measured seek's first 0.15 s, time(M):sector-less-target. Single speed. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    uint16_t prev = initTimer(2, 2);
    lastT = readTimer(2); clk8 = 0;
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                   /* Demute */
    param(0); command(0x14);
    int32_t leadout = 0;
    if (waitInt(3) == 3) { uint8_t r[4]; int n = 0; while (hasResp() && n < 4) r[n++] = resp(); if (n >= 3) leadout = (unbcd(r[1]) * 60 + unbcd(r[2])) * 75 - 150; }
    drain(); ackAll();
    const int32_t far = leadout - 40 * 75;
    printf("lead-out %d (GetTD), FAR %d\n", (int)leadout, (int)far);
    if (far < 50 * 60 * 75) { printf("disc too short for FAR (needs 51 minutes)\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\ncdrom/cd-jump-seat: Done.\n"); for (;;) VSync(0); }
    setmode(0x00);
    for (int rep = 0; rep < 2; rep++) for (int r = 0; r < 2; r++) {
        const int32_t O = r ? far - 9000 : 5 * 60 * 75 - 150, D = r ? 2700 : 1400;
        const uint32_t turn = radius(O + D) * 5027u / 1000000u;   /* ms */
        for (int w16 = 0; w16 < 16; w16++) for (int dir = 1; dir >= -1; dir -= 2) {
            const uint32_t w = turn * w16 / 16; const int32_t B = O + (1 + dir) * D;
            seekTo((uint32_t)O); waitCyc(300 * MS);
            const uint32_t t1 = seekTo((uint32_t)(O + D));
            waitCyc(w * MS);
            shortPath((uint32_t)B, 225792u / 2, 5000000u);
            printf("%s %s w%u : %u.%02u : || 0.00 :", r ? "OUT" : "IN", dir > 0 ? "S" : "R", (unsigned)w, (unsigned)(t1 / 1000000u), (unsigned)((t1 % 1000000u) / 10000u));
            for (int i = 0; i < np; i++) {
                if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
                else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - B));
            }
            printf("\n");
        }
    }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-jump-seat: Done.\n");
    for (;;) VSync(0);
}
