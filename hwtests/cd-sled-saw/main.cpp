/*
 * cdrom/cd-sled-saw - where a sled move lands, by its DISTANCE and by the PLACE, each varied alone (the CD session, 2026-12-23)
 *
 * WHY. hwtests/cd-sled-approach x3 on the SCPH-7001: the core's sled (v0.377.495) lands 124 tracks rms off over twelve moves of 1,000-2,200
 * tracks inward, and no setting of its top speed, time constant, counter floor, friction and a steady push gets under 100
 * (experiments/sled7001/fit2.js, 324 sets). Those moves vary distance and place together. The drive program counts COUT edges, one per 256
 * tracks, so a landing should be a sawtooth of the distance; the misses looked smooth in the place.
 *
 * WHAT IT DOES. cd-sled-approach's framework (a SeekL polled for its first second). D: moves inward to and outward to 13:20, 640 to 1,664
 * tracks in steps of 64. P: moves of 1,088 tracks inward and outward to twelve places, 00:45 to 50:00. Three times. Single speed.
 *
 * PREDICTED. THE COUNT: D is a sawtooth of period 256 (four steps), P flat. THE PLACE: D smooth, P bends as the twelve did (0 at 00:15, ~110
 * tracks at 01:30, back by 05:00). Both: a sawtooth on a bend.
 *
 * READ IT LIKE THIS. "D|P i|o <tracks> <target LBA> : <path>", time(M):sector-less-target; the first step is the landing;
 * experiments/jr/saw.js. No assertions. THE RULE: run it here first: `node hwtests/run.js cd-sled-saw --disc=xfiles --settle=600
 * --frames=40000 --quiet=6000`.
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
/* the LBA n tracks (+ outward) from an LBA: by the radius, 1.6 um a track */
static int32_t tracksFrom(int32_t lba, int32_t n) {
    const uint32_t r = radius(lba) + (uint32_t)((n * 16) / 10);      /* um; radius() to 1 um: under a track */
    const uint32_t q = r * r - 630000000u;                          /* r^2 - r0^2 = 636600 um^2 a second */
    return (int32_t)(q / 8488u) - 150;                              /* 636600 / 75 */
}
static void one(char what, int32_t to, int32_t n) {
    seekTo((uint32_t)tracksFrom(to, n)); waitCyc(100 * MS);
    shortPath((uint32_t)to, 225792u / 2, 20000000u);
    printf("%c %c %d %d :", what, n > 0 ? 'i' : 'o', (int)(n > 0 ? n : -n), (int)to);
    for (int i = 0; i < np && i < 12; i++) {
        if (pathS[i] < 0) printf(" %u.%02u:E", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u));
        else printf(" %u.%02u:%d", (unsigned)(pathT[i] / 1000000u), (unsigned)((pathT[i] % 1000000u) / 10000u), (int)(pathS[i] - to));
    }
    printf("\n");
}
int main() {
    printf("\ncdrom/cd-sled-saw\n");
    printf("Where a sled move lands: by distance at one place (D, 13:20) and by place at one distance (P, 1,088 tracks), inward (i) and\n");
    printf("outward (o). Polled, time(M):sector-less-target. Single speed. No assertions.\n\n");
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
    if (far < 50 * 60 * 75) { printf("disc too short for FAR (needs 51 minutes)\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\ncdrom/cd-sled-saw: Done.\n"); for (;;) VSync(0); }
    setmode(0x00);
    static const int32_t AT[12] = { 3225, 6600, 9900, 13350, 17850, 22350, 30000, 44850, 67350, 89850, 134850, 224850 };
    for (int rep = 0; rep < 3; rep++) {
        for (int n = 640; n <= 1664; n += 64) { one('D', 59850, n); one('D', 59850, -n); }
        for (int a = 0; a < 12; a++) { one('P', AT[a], 1088); if (a >= 6) one('P', AT[a], -1088); }
    }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-sled-saw: Done.\n");
    for (;;) VSync(0);
}
