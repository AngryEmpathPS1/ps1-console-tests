/*
 * cdrom/cd-sled-approach - how a long sled move closes on its target: the direction of the last jump (the CD session, 2026-12-22)
 *
 * WHY. hwtests/cd-jump-inner x6 on the SCPH-7001: an outward jump after a sled move of five minutes INWARD to O lands +12.9, +9.0, -11.5,
 * -23.8, -28.7, -9.3 tracks off the exact core at O = 00:02, 00:15, 00:45, 01:30, 03:00, 05:00, each within ~3 from run to run. After a jump
 * inward it is +6 to -5, after one outward -18 to -29. So at 01:30 and 03:00 the lens may lean the way of an OUTWARD last jump: the sled
 * overshoots and the program comes back out.
 *
 * PREDICTED. If so, at 01:30 and 03:00 the approach's last long step is outward (its sector-less-target goes from below 0 up), at 00:02 and
 * 00:15 inward. If every approach ends inward, the lean is the sled move's own (the lens trailing the sled), not a jump's.
 *
 * WHAT IT DOES. cd-jump-inner's framework and places; per place SeekL to O + 22,500, 100 ms, then the SeekL to O polled (GetlocP every
 * quarter sector for 0.75 s); then the same with 11,250 sectors. Four times. Single speed.
 * READ IT LIKE THIS. "<distance> <O's LBA> : <path>", time(M):sector-less-target, each step of more than two sectors. No assertions.
 * THE RULE: run it here first: `node hwtests/run.js cd-sled-approach --disc=xfiles --settle=600 --frames=20000 --quiet=6000`.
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
    printf("\ncdrom/cd-sled-approach\n");
    printf("A sled move inward to six places from 00:02 to 05:00, polled: time(M):sector-less-target. No assertions.\n\n");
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
    if (far < 50 * 60 * 75) { printf("disc too short for FAR (needs 51 minutes)\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\ncdrom/cd-sled-approach: Done.\n"); for (;;) VSync(0); }
    setmode(0x00);
    static const int32_t AT[6] = { 40, 975, 3225, 6600, 13350, 22350 }, FROM[2] = { 22500, 11250 };
    for (int rep = 0; rep < 4; rep++) for (int a = 0; a < 6; a++) for (int d = 0; d < 2; d++) {
        seekTo((uint32_t)(AT[a] + FROM[d])); waitCyc(100 * MS);
        shortPath((uint32_t)AT[a], 225792u / 2, 25400000u);
        printf("%d %d :", (int)FROM[d], (int)AT[a]);
        for (int i = 0; i < np; i++) {
            if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
            else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - AT[a]));
        }
        printf("\n");
    }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-sled-approach: Done.\n");
    for (;;) VSync(0);
}
