/*
 * cdrom/cd-jump-inner - one N 40h jump from the same leans at six places, 00:02 to 05:00: the sled's inner stop, the radius, or what
 * came before? (the CD session, 2026-12-22; main's design)
 *
 * WHY. experiments/land_lensstick.js (the lens's carried offset, a band the sled sticks in) fits every direct jump test at 05:00 and near
 * the rim and loses cd-seek-path6 / 8 to v0.377.535's rule on the SCPH-7001 (discriminate: console inside 928 against 2,035, 1,482
 * against 1,931). Those seeks start at 00:02, where the console's outward N 64 jumps land exact to long (128-136 tracks for 128).
 *
 * WHAT IT DOES. cd-jump-seat's framework and short polling. At O = 00:02, 00:15, 00:45, 01:30, 03:00, 05:00, D = 142 tracks (the program
 * sends N 40h, 128, then a small one), the measured seek at four waits a quarter of the disc's turn apart (the swing averages out):
 *   N  to O + D, to O (one jump inward), then O -> O + D       F  to O + 5 minutes, to O (a sled move inward), then O -> O + D
 *   S  to O, to O + D (one jump outward), then on to O + 2D    R  the same, then back to O
 *   I  (00:02 alone) Init, to O, then O -> O + D
 * 100 ms after each seek, 300 ms at O. Twice.
 *
 * PREDICTED, before any run. THE STOP: at 00:02 alone (gone by 00:45) the sled cannot follow the lens in, so N and F go long and S is much
 * less short. THE RADIUS: the same change, smooth over the six. WHAT CAME BEFORE: I and F part, N reads as further out. At 05:00 S must
 * read ~20 tracks short of the exact core, as on every seating (STATUS "The 2N jump's once-a-turn swing is how the disc SITS").
 *
 * READ IT LIKE THIS. "<cell> <O's LBA> w<ms> <target LBA> : <path>", time(M):sector-less-target; experiments/jr/innerhops.js. No
 * assertions.  THE RULE: run it here first: `node hwtests/run.js cd-jump-inner --disc=xfiles --settle=600 --frames=40000 --quiet=6000`.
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
    printf("\ncdrom/cd-jump-inner\n");
    printf("One N 40h jump at six places from 00:02 to 05:00: outward after a jump in (N), after a sled move in (F), after an Init (I);\n");
    printf("after a jump out, on (S) or back (R). The measured seek's first 0.15 s, time(M):sector-less-target. No assertions.\n\n");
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
    if (far < 50 * 60 * 75) { printf("disc too short for FAR (needs 51 minutes)\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\ncdrom/cd-jump-inner: Done.\n"); for (;;) VSync(0); }
    setmode(0x00);
    static const int32_t AT[6] = { 40, 975, 3225, 6600, 13350, 22350 };   /* 00:02 (and 40 sectors: the head rests ~7 before its target, and an address under 0 reads as an error) 00:15 00:45 01:30 03:00 05:00 */
    static const char CELLS[] = "NFSRI";
    for (int rep = 0; rep < 2; rep++) for (int a = 0; a < 6; a++) {
        const int32_t O = AT[a], D = (int32_t)(142u * (radius(O) * 377u / 10000u) / 100u);
        const uint32_t turn = radius(O + D) * 5027u / 1000000u;
        for (int q = 0; q < 4; q++) for (int c = 0; c < (a ? 4 : 5); c++) {
            const char k = CELLS[c]; int32_t to = O + D;
            if (k == 'N') { seekTo((uint32_t)(O + D)); waitCyc(100 * MS); }
            if (k == 'F') { seekTo((uint32_t)(O + 22500)); waitCyc(100 * MS); }
            if (k == 'I') { command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll(); setmode(0x00); }
            seekTo((uint32_t)O); waitCyc(300 * MS);
            if (k == 'S' || k == 'R') { seekTo((uint32_t)(O + D)); waitCyc(100 * MS); to = k == 'S' ? O + 2 * D : O; }
            const uint32_t w = turn * q / 4;
            waitCyc(w * MS);
            shortPath((uint32_t)to, 225792u / 2, 5000000u);
            printf("%c %d w%u %d :", k, (int)O, (unsigned)w, (int)to);
            for (int i = 0; i < np; i++) {
                if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
                else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - to));
            }
            printf("\n");
        }
    }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-jump-inner: Done.\n");
    for (;;) VSync(0);
}
