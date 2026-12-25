/*
 * cdrom/cd-jump-border - how far out from the hub does the 2N jump's inward shift reach, and does it end at an edge or fade? (2026-12-24)
 *
 * WHY. hwtests/cd-jump-inner x6 on seven consoles: at 00:02 and 00:15 the jumps out land 3-7 tracks further and those in fall short by as much on
 * the SCPH-7001, 5501, 7501 and 9001 (nothing on the 7502, 101, 1001); at 00:45 it is gone. The border lies somewhere between.
 *
 * WHAT IT DOES. cd-jump-inner's cells at O = 00:02, 00:07, 00:15, 00:20, 00:25, 00:30, 00:37, 00:45, D = 142 tracks, the measured seek at four waits a
 * quarter of the disc's turn apart:   N  to O + D, to O, then O -> O + D     S  to O, to O + D, then on to O + 2D     R  the same, then back to O
 * 100 ms after each seek, 300 ms at O. Twice. Single speed, ordinary SeekLs only.
 *
 * READ IT. "<cell> <O's LBA> w<ms> <target LBA> : <path>", time(M):sector-less-target; experiments/jr/jumpborder.js. No assertions.
 * THE RULE: run it here first: `node hwtests/run.js cd-jump-border --disc=xfiles --settle=600 --frames=40000 --quiet=6000`.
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
    printf("\ncdrom/cd-jump-border\n");
    printf("One N 40h jump at eight places from 00:02 to 00:45: outward after a jump in (N);\n");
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
    if (far < 50 * 60 * 75) { printf("disc too short for FAR (needs 51 minutes)\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\ncdrom/cd-jump-border: Done.\n"); for (;;) VSync(0); }
    setmode(0x00);
    static const int32_t AT[8] = { 40, 375, 975, 1350, 1725, 2100, 2625, 3225 };   /* 00:02 (and 40 sectors), 00:07, 00:15, 00:20, 00:25, 00:30, 00:37, 00:45 (LBAs, less the lead-in's two seconds) */
    static const char CELLS[] = "NSR";
    for (int rep = 0; rep < 2; rep++) for (int a = 0; a < 8; a++) {
        const int32_t O = AT[a], D = (int32_t)(142u * (radius(O) * 377u / 10000u) / 100u);
        const uint32_t turn = radius(O + D) * 5027u / 1000000u;
        for (int q = 0; q < 4; q++) for (int c = 0; c < 3; c++) {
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
    printf("\ncdrom/cd-jump-border: Done.\n");
    for (;;) VSync(0);
}
