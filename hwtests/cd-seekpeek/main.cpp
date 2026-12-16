/*
 * cdrom/cd-seekpeek - the 1x short seek near the disc's start, watched from INSIDE the drive: cd-seek-path's cell (SeekL to
 * lba 1,000, GetlocP, a wait of W half sectors, SeekL to 1,000 + D) with the drive's own RAM read by the 19h,60h peek
 * (hwtests/cd-scex-locp's method) from the target SeekL's INT3 to its INT2 (the CD session, 2026-12-16).
 * WHY: in that seek the drive's program on this emulator takes the header of the sector that was in flight when its first
 * one-track jump back began (INFLIGHT_ANNOUNCE, src/cdservo.js) for a place past the target and jumps back again at once; five
 * consoles on The X-Files do not (cd-seek-path, INT2 ~9.2-9.9 M at w 0 against ~5.8 M here), the SCPH-5000 on FF7 Japan does.
 * The program throws away a header that comes BEFORE the first good Q after a jump. Two readings: the console's first good Q
 * comes later than here (the header then falls before it), or the header is not handed over at all. This reads the program's
 * last good Q ($55, a BCD frame), the last header it took ($01DF) and the seek's state ($6B: 0Dh = a jump back on a header past
 * the target), the same addresses on SC430916 / SC430934 / SC430944 (the emulator's drive program, experiments/cd7/seekpeek/st.js).
 * WHAT IT DOES: interrupts off, the CD's flags polled psx-spx's way, every wait bounded (CONSOLE RULE 1). Init, Demute, Setmode
 * 00h (1x). Per cell: the CONTROL (cd-seek-path's own unpolled SeekL), then the same cell with the peeks: $55, $01DF, $6B in
 * turn, back to back for 80 ms from the command (the seek never ends under them: PEEK_MS), each value kept with the console's clock
 * when it changes. Three rounds.
 * READ IT LIKE THIS: per cell "ctl" and "peek" (command write -> INT2, M cycles: a peek time far from ctl's means the peeks moved
 * the seek), then t:addr=value where a value changes, t in tenths of a ms from the target SeekL's command write; "|" the INT2.
 * $55 / $01DF are BCD frames of 00:15 (lba 1,000 = 00:15:25; -6 = 00:15:19). SAFE FOR THE DRIVE: reads and the drive's own
 * Setloc / SeekL only; no unlock. About 20 s.
 * THE RULE: run it here first: `node hwtests/run.js cd-seekpeek --disc=xfiles --frames=30000 --quiet=3000` (PSX_MODEL=SCPH-7001, PSX_CD_FIRMWARE its SC430934).
 */
#define main seekpath_main_unused
#include "../cd-seek-path/main.cpp"
#undef main

#ifndef PEEK_GAP
#define PEEK_GAP 0u
#endif
/* The peeked window: a command sent while a SeekL runs keeps the drive from ever ending it - on the consoles too (cd-seek-path's
 * polled half reads 0.00 on the 7501-u2, 2026-11-22, all six runs; the program on this emulator alike, peeks or GetlocP, any gap
 * from 1 to 10 ms) - so only the seek's first jumps are read, and the control gives its time. */
#ifndef PEEK_MS
#define PEEK_MS 80u
#endif
static const uint16_t ADDR[3] = { 0x55, 0x1DF, 0x6B };
static const char *NAME[3] = { "55", "1DF", "6B" };
#define NE 400
static uint32_t evT[NE]; static uint8_t evA[NE], evV[NE]; static int ne;
static void ev(uint32_t t, uint8_t a, uint8_t v) { if (ne < NE) { evT[ne] = t; evA[ne] = a; evV[ne] = v; ne++; } }

/* 19h,60h,lo,hi: a byte of the drive's RAM, -1 on an error or no answer; the seek's INT2, if it comes first, sets *t2. */
static int peek(uint16_t addr, uint32_t t0, uint32_t *t2) {
    param(0x60); param(addr & 0xFF); param(addr >> 8);
    command(0x19);
    const uint32_t tw = now();
    for (;;) {
        if (now() - tw > LIMIT) { timeouts++; return -1; }
        uint8_t f = irqFlag() & 7;
        if (!f) continue;
        if (f != 2 && f != 3 && f != 5) { f = irqFlag() & 7; if (f != 2 && f != 3 && f != 5) { drain(); ackAll(); continue; } }
        if (f == 2) { if (!*t2) { *t2 = now() - t0; ev(*t2, 9, 0); } drain(); ackAll(); continue; }
        if (f == 5) { drain(); ackAll(); return -1; }
        const uint8_t b0 = hasResp() ? resp() : 0xFF;
        drain(); ackAll();
        return b0;
    }
}

/* SeekL to lba with the peeks from its INT3 to its INT2 (and 2 ms after it); command write -> INT2 in cycles, 0 if none. */
static uint32_t seekPeek(uint32_t lba) {
    setloc(lba);
    ne = 0;
    const uint32_t t0 = now();
    command(0x15);
    if (waitInt(3) != 3) { drain(); ackAll(); return 0; }
    drain(); ackAll();
    uint32_t t2 = 0; int i = 0;
    while (now() - t0 < PEEK_MS * 33869u) {
        uint8_t f = irqFlag() & 7;
        if (f == 2 || f == 5) { f = irqFlag() & 7; if (f == 2 || f == 5) { if (!t2) { t2 = now() - t0; ev(t2, 9, 0); } drain(); ackAll(); } }
        const int v = peek(ADDR[i], t0, &t2);
        if (v >= 0) ev(now() - t0, (uint8_t)i, (uint8_t)v);
        i = (i + 1) % 3;
        const uint32_t tg = now();
        while (now() - tg < PEEK_GAP) {
            uint8_t g = irqFlag() & 7;
            if (g == 2 || g == 5) { g = irqFlag() & 7; if ((g == 2 || g == 5) && !t2) { t2 = now() - t0; ev(t2, 9, 0); drain(); ackAll(); } }
        }
    }
    return t2;
}

#define NCELL 4
static const int32_t PCELL[NCELL][2] = { { -6, 0 }, { -6, 1 }, { -6, 4 }, { -10, 8 } };

int main() {
    printf("\ncdrom/cd-seekpeek\n");
    printf("The 1x short seek from lba 1,000 seen inside the drive: per cell (distance, wait in half sectors) the control SeekL's\n");
    printf("time and the peeked one's (M cycles), then t:addr=value where the drive's $55 (last good Q frame), $1DF (last header\n");
    printf("taken) and $6B (seek state) change, t in tenths of a ms from the SeekL; | the INT2. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    uint16_t prev = initTimer(2, 2);
    lastT = readTimer(2); clk8 = 0;
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                   /* Demute */
    setmode(0x00);
    const uint32_t half = 225792u, origin = 1000;
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < NCELL; c++) {
            const uint32_t target = (uint32_t)((int32_t)origin + PCELL[c][0]); const int w = PCELL[c][1];
            seekTo(origin); getlocP();
            { const uint32_t t0 = now(); while (now() - t0 < half * (uint32_t)w) {} }
            const uint32_t ctl = seekTo(target);
            seekTo(origin); getlocP();
            { const uint32_t t0 = now(); while (now() - t0 < half * (uint32_t)w) {} }
            const uint32_t pk = seekPeek(target);
            printf("1x 1000 %c%d w%d : ctl %u.%02u peek %u.%02u :", PCELL[c][0] < 0 ? '-' : '+', (int)(PCELL[c][0] < 0 ? -PCELL[c][0] : PCELL[c][0]), w,
                   (unsigned)(ctl / 1000000u), (unsigned)((ctl % 1000000u) / 10000u), (unsigned)(pk / 1000000u), (unsigned)((pk % 1000000u) / 10000u));
            int last[3] = { -1, -1, -1 }, col = 0;
            for (int j = 0; j < ne; j++) {
                if (evA[j] < 3 && last[evA[j]] == evV[j]) continue;
                if (col >= 12) { printf("\n   "); col = 0; }
                if (evA[j] == 9) { printf(" %u:|", (unsigned)(evT[j] / 3387)); col++; continue; }
                last[evA[j]] = evV[j];
                printf(" %u:%s=%02X", (unsigned)(evT[j] / 3387), NAME[evA[j]], evV[j]); col++;
            }
            printf("  (%d samples)\n", ne);
        }
    }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-seekpeek: Done.\n");
    for (;;) VSync(0);
}
