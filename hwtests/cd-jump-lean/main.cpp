/*
 * cdrom/cd-jump-lean - what the lens's lean after a 2N jump remembers, and how far it goes (the CD session, 2026-12-22; main asked for
 * a prediction the fitted points do not hold)
 *
 * WHY. hwtests/cd-jump-pair: on the SCPH-7001 a 2N jump after one the same way lands ~20 tracks short, after one the other way ~8 long,
 * and it does not decay. v0.377.535 let the lens's offset over the sled ADD UP (clip 200 tracks); experiments/land_lensstick.js has the
 * sled follow until theta (~58, fitted) tracks are left and STICK, so at rest only the LAST jump counts. This tells them apart and
 * measures theta itself.
 *
 * WHAT IT DOES. cd-seek-far's framework (interrupts off, the CD polled psx-spx's way, every wait bounded). Single speed, at IN (05:00)
 * and OUT (FAR less 15,000 since 2026-12-23: from 9,000 less, k4 S aimed 1,500 sectors PAST the lead-out and k3 S 1,200 short of it - the
 * 7001's x5 of 2026-12-22, whose k3 and k4 cells at OUT scatter; FAR is 40 s short of the lead-out), D = one N 40h jump and a step (1,400 / 2,700 sectors, ~110 tracks).
 *   A  "k<K> S|R": SeekL to the origin, 300 ms; K SeekLs of D outward, 100 ms after each; then the measured SeekL, D on (S) or back (R).
 *   B  "n<tracks> S": SeekL to origin + D, then to the origin (one jump INWARD: the lens leans in), 100 ms; a SeekL n tracks outward
 *      (none for n 0), 100 ms; then the measured SeekL, D outward.
 * The measured seek starts w ms after that, w = 0, 1/4, 1/2, 3/4 of the disc's turn there, so the swing once a turn (STATUS "The
 * SCPH-9001's 2N jumps swing with the disc's turn") averages out over the four. It is polled (GetlocP every quarter sector, 2 s); the
 * others are not (a polled SeekL never gets its INT2).
 *
 * READ IT LIKE THIS. "IN|OUT <cell> S|R w<ms> <target LBA> : <path>", time(M):sector-less-target; experiments/jr/leanhops.js takes the
 * first jump's tracks and averages the four waits. A: STICK says k 1..4 read alike, S and R; ADDING UP says R grows from k 1 to k 2.
 * B: the jump's loss rises in a line with n and goes flat at n = 2 theta: the knee IS the threshold. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-lean --disc=<a long disc> --settle=600 --frames=60000 --quiet=10000`.
 */
#define CDSEEKFAR_NO_MAIN
#include "../cd-jump-ctx/main.cpp"

static void waitCyc(uint32_t cyc) { const uint32_t t0 = now(); while (now() - t0 < cyc) {} }
static uint32_t isqrt(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
/* the head's radius in um at a sector: r0 25.1 mm, pitch 1.6 um, 1.25 m/s (The X-Files' measured spiral, v0.377.505; FF7's within 1%) */
static uint32_t radius(int32_t lba) { return isqrt(630000000u + 636600u * (uint32_t)((lba + 150) / 75)); }
static const uint32_t MS = 33869u;
static void measure(int out, const char *cell, int val, int dir, uint32_t w, int32_t target) {
    waitCyc(w * MS);
    seekPath((uint32_t)target, 225792u / 2);
    printf("%s %s%d %s w%u %d :", out ? "OUT" : "IN", cell, val, dir > 0 ? "S" : "R", (unsigned)w, (int)target);
    for (int i = 0; i < np && i < 24; i++) {
        if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
        else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - target));
    }
    printf("\n");
}
int main() {
    printf("\ncdrom/cd-jump-lean\n");
    printf("What the lens's lean after a 2N jump remembers (k: 1-4 jumps outward, then one on, S, or back, R) and how far it goes (n:\n");
    printf("leaned inward, moved n tracks outward, then one jump outward). The measured seek's path, time(M):sector-less-target, at four\n");
    printf("waits a quarter of the disc's turn apart. Single speed. No assertions.\n\n");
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
    printf("lead-out %d (GetTD), FAR %d, OUT %d\n", (int)leadout, (int)far, (int)(far - 15000));
    if (far < 50 * 60 * 75) { printf("disc too short for FAR (needs 51 minutes)\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\ncdrom/cd-jump-lean: Done.\n"); for (;;) VSync(0); }
    setmode(0x00);
    for (int r = 0; r < 2; r++) {
        const int32_t O = r ? far - 15000 : 5 * 60 * 75 - 150, D = r ? 2700 : 1400;
        const uint32_t rad = radius(O), turn = rad * 5027u / 1000000u, spt100 = rad * 377u / 10000u;   /* ms a turn; sectors a turn x 100 */
        for (int q = 0; q < 4; q++) {
            const uint32_t w = turn * q / 4;
            for (int k = 1; k <= 4; k++) for (int dir = 1; dir >= -1; dir -= 2) {
                seekTo((uint32_t)O); waitCyc(300 * MS);
                for (int i = 1; i <= k; i++) { seekTo((uint32_t)(O + i * D)); waitCyc(100 * MS); }
                measure(r, "k", k, dir, w, O + (k + dir) * D);
            }
            for (int n = 0; n <= 130; n += 10) {
                const int32_t to = O + (int32_t)((uint32_t)n * spt100 / 100);
                seekTo((uint32_t)(O + D)); waitCyc(100 * MS);
                seekTo((uint32_t)O); waitCyc(100 * MS);
                if (n) { seekTo((uint32_t)to); waitCyc(100 * MS); }
                measure(r, "n", n, 1, w, to + D);
            }
        }
    }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-jump-lean: Done.\n");
    for (;;) VSync(0);
}
