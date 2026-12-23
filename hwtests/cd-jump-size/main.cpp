/*
 * cdrom/cd-jump-size - a 2N jump's error by its SIZE, the lens's LEAN and the PLACE, each varied alone (the CD session, 2026-12-23)
 *
 * WHY. On the SCPH-7001 a jump of ~110 tracks loses 2-6 outward from an inward lean and ~20-25 from an outward one (hwtests/cd-jump-lean,
 * cd-jump-inner), cd-seek-path8's 60-track jumps at 06:42 lose none, and cd-jump-anglen's 64-track ones at 44:28 lose 7: size, place and
 * lean were never varied apart. experiments/land_lensstick.js takes the loss as proportional to the size and the same everywhere.
 *
 * WHAT IT DOES. cd-jump-inner's framework and short polling. At O = 03:00, 06:42, 20:00, 44:28: the lean is set by a jump of 110 tracks that
 * ends on O (from outside, i, or from inside, o), 100 ms; then the measured SeekL of 20, 40, 64, 96 or 142 tracks outward (O) or inward (I),
 * at four waits a quarter of the disc's turn apart (the swing averages out). Single speed.
 *
 * PREDICTED by land_lensstick, tracks off the exact core for a jump of n, at every place: iO -0.04 n, oO -0.17 n, iI -0.07 n, oI +0.06 n.
 * If the SIZE matters otherwise the loss per track changes along a row; if the PLACE does, between places.
 *
 * READ IT LIKE THIS. "<lean><way> <tracks> <O's LBA> w<ms> <target LBA> : <path>", time(M):sector-less-target; experiments/jr/sizehops.js.
 * No assertions. THE RULE: run it here first: `node hwtests/run.js cd-jump-size --disc=xfiles --settle=600 --frames=50000 --quiet=6000`.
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
    printf("\ncdrom/cd-jump-size\n");
    printf("A 2N jump by size, lean (i / o: the jump before came from outside / inside) and place: outward (O) and inward (I). The\n");
    printf("measured seek's first 0.15 s, time(M):sector-less-target. Single speed. No assertions.\n\n");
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
    if (far < 50 * 60 * 75) { printf("disc too short for FAR (needs 51 minutes)\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\ncdrom/cd-jump-size: Done.\n"); for (;;) VSync(0); }
    setmode(0x00);
    static const int32_t AT[4] = { 13350, 30000, 89850, 199950 };   /* 03:00 06:42 20:00 44:28 */
    static const int32_t SIZE[5] = { 20, 40, 64, 96, 142 };
    for (int a = 0; a < 4; a++) {
        const int32_t O = AT[a]; const uint32_t spt = radius(O) * 377u / 10000u, turn = radius(O) * 5027u / 1000000u;
        const int32_t L = (int32_t)(110u * spt / 100u);
        for (int q = 0; q < 4; q++) for (int z = 0; z < 5; z++) for (int c = 0; c < 4; c++) {
            const int leanIn = !(c & 1), out = c < 2; const int32_t D = (int32_t)((uint32_t)SIZE[z] * spt / 100u), to = out ? O + D : O - D;
            const uint32_t w = 100 + turn * q / 4;
            seekTo((uint32_t)(leanIn ? O + L : O - L)); waitCyc(100 * MS);
            seekTo((uint32_t)O); waitCyc(w * MS);
            shortPath((uint32_t)to, 225792u / 2, 4000000u);
            printf("%c%c %d %d w%u %d :", leanIn ? 'i' : 'o', out ? 'O' : 'I', (int)SIZE[z], (int)O, (unsigned)w, (int)to);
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
    printf("\ncdrom/cd-jump-size: Done.\n");
    for (;;) VSync(0);
}
