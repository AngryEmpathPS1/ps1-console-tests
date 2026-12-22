/*
 * cdrom/cd-jump-pair2x - cd-jump-pair2 at DOUBLE speed, W every 5 ms from 0 to 150 (the CD session, 2026-12-22: the 9001's 1x swing
 * follows the disc turn; at 2x the turn rate doubles, and the actuator's resonance (5.4 Hz or 15 Hz) decides whether it grows
 * or shrinks). Then: cd-jump-pair with W every 10 ms from 0 to 300, twice (the CD session, 2026-12-22: the SCPH-9001 x6 rang -
 * same-direction jumps shortest at W 50-100, reversed at 0-20 and 300, ~7 tracks either side of a common ~11 short; seven
 * waits cannot give the period). The rest is cd-jump-pair's: how long the state a 2N jump leaves lasts: two SeekLs that each need one N 40h jump, a timed wait between
 * them (the CD session, 2026-12-20; main asked for the decay measured, not fitted)
 *
 * WHY. hwtests/cd-jump-ctx x2 on the SCPH-7001 (experiments/jr/jumpctx-hops.txt; the CD session's notes): the FIRST 2N jump of a
 * seek moves ~2N (2.3 tracks short, n 96, after a long sled move and from rest alike); every later one of the same seek is
 * ~0.62 N short up to ~25 tracks, the same at 1x and 2x. So a jump leaves a state the next one pays for (candidate: the lens
 * left off-centre over the sled, its spring against the next kick and brake). Inside one seek the drive program spaces the
 * jumps itself (~25-33 ms); a host cannot. What a host CAN set is the time from one seek's end to the next one's start.
 *
 * WHAT IT DOES. cd-seek-far's framework (interrupts off, the CD polled psx-spx's way, every wait bounded, Timer 2 at
 * sysclock/8 unwrapped). Per cell (radius, second direction, wait W): SeekL to the origin O and 300 ms still (the lens centred);
 * SeekL O -> O+D (one N 40h jump and a step: D ~135 tracks, 1,400 sectors at 05:00, 2,700 at OUT = FAR less 9,000), NOT
 * polled (a polled SeekL never gets its INT2: GetlocP holds the drive 7 sectors short, cd-seek-far's paths, consoles and core
 * alike); from its INT2 W ms, then the second SeekL, polled (GetlocP every quarter sector from its INT3 for 2 s, the path kept
 * where the sector jumps; its first point is seek 1's landing): to O+2D (SAME direction) or back to O (REVERSE).
 * W = 0, 5, 10, 20, 50, 100, 300 ms. Single speed. Three times. Needs a disc of 51 minutes or more (FAR as cd-seek-far's).
 *
 * READ IT LIKE THIS. Per cell: "IN|OUT S|R w<W> : <seek 1's INT2> : || <seek 2's INT2, 0: none> : <seek 2's path>", times M
 * cycles, the path time(M):sector-less-target. A jump is a path step of 100 sectors or more toward the target
 * (experiments/jr/pairhops.js). JUDGE IT AGAINST THE CORE, not against 2N: the program's N is not half the tracks to go (on
 * the exact core the 05:00 jump reads 17.8 "short" by that rule, the console's 17.7). The prediction (the lens candidate):
 * seek 2's jump shorter than the core's in S at small W, as the core's by some W (the decay); in R longer. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-pair --disc=<a long disc> --settle=600 --frames=30000 --quiet=10000`.
 */
#define CDSEEKFAR_NO_MAIN
#include "../cd-jump-ctx/main.cpp"

static const int NW = 31;
static uint32_t WMS[NW];   /* 0, 10, ... 300 ms: filled in main */
static uint32_t p1T[NP]; static int32_t p1S[NP]; static int n1; static uint32_t t1;
static void waitCyc(uint32_t cyc) { const uint32_t t0 = now(); while (now() - t0 < cyc) {} }
static void printPath(const uint32_t *T, const int32_t *S, int n, uint32_t tInt, int32_t target) {
    printf(" %u.%02u :", (unsigned)(tInt / 1000000u), (unsigned)((tInt % 1000000u) / 10000u));
    for (int i = 0; i < n; i++) {
        if (S[i] < 0) printf(" %u.%02u:E", (unsigned)(T[i] / 1000000u), (unsigned)((T[i] % 1000000u) / 10000u));
        else printf(" %u.%02u:%d", (unsigned)(T[i] / 1000000u), (unsigned)((T[i] % 1000000u) / 10000u), (int)(S[i] - target));
    }
}
int main() {
    printf("\ncdrom/cd-jump-pair2x\n");
    printf("Two SeekLs of one N 40h jump each, W ms between the first's INT2 and the second: per cell (radius, S same direction / R\n");
    printf("back, W) each seek's INT2 (M cycles) and its path, time(M):sector-less-target. Double speed. No assertions.\n\n");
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
    printf("lead-out %d (GetTD), FAR %d\n", leadout, far);
    if (far < 50 * 60 * 75) { printf("disc too short for FAR (needs 51 minutes)\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\ncdrom/cd-jump-pair2x: Done.\n"); for (;;) VSync(0); }
    setmode(0x80);   /* double speed */
    const uint32_t ms = 33869u;                 /* cycles a millisecond */
    const uint32_t quarter = 112896u / 2;       /* a quarter sector at double speed */
    for (int i = 0; i < NW; i++) WMS[i] = 5u * i;
    for (int rep = 0; rep < 2; rep++) {
        for (int r = 0; r < 2; r++) for (int dir = 0; dir < 2; dir++) for (int w = 0; w < NW; w++) {
            const int32_t O = r ? far - 9000 : 5 * 60 * 75 - 150, D = r ? 2700 : 1400;
            const int32_t A = O + D, B = dir ? O : O + 2 * D;
            seekTo((uint32_t)O); getlocP(); waitCyc(300u * ms);
            /* seek 1 NOT polled: a polled SeekL never gets its INT2 (GetlocP holds the drive 7 sectors short; cd-seek-far, on the
             * consoles and here), so W would start 2 s late. Its landing is seek 2's first path point. */
            t1 = seekTo((uint32_t)A);
            n1 = 0;
            waitCyc(WMS[w] * ms);
            const uint32_t t2 = seekPath((uint32_t)B, quarter);
            printf("%s %s w%u :", r ? "OUT" : "IN", dir ? "R" : "S", (unsigned)WMS[w]);
            printPath(p1T, p1S, n1, t1, A);
            printf(" ||");
            printPath(pathT, pathS, np, t2, B);
            printf("\n");
        }
    }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-jump-pair2x: Done.\n");
    for (;;) VSync(0);
}
