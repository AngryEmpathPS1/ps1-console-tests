/*
 * cdrom/cd-pause-gates - after a double-speed Pause, the hold's jump back and the program's return to tracking ($6B 0Dh), watched
 * through the three gates the drive's program checks at each Q before it re-enters 0Dh (the CD session, 2026-12-17).
 *
 * WHY. hwtests/cd-pause-peek on the SCPH-7501 (u2, The X-Files, its SC430940): after a 2X Pause is done ($6B 01 at ~41.5 ms) the
 * hold jumps back a track (CX 4900, then E6 - the CLV's automatic mode) and the program re-enters 0Dh at ~70.8 ms in 8 of 12
 * console rows and ~64 ms in 4, where the program on the emulator's drive does so at ~63.7 ms in 6 of 6 - one 2X Q (6.7 ms) sooner,
 * though both see the same good Qs ($55 08 at 56.6 ms, 09 at ~62.5). The SCPH-1001 (SC430916) re-enters at ~57 ms on the console
 * and the emulator alike. The program re-enters 0Dh at a Q only when (docs/DRIVE-PROGRAM.md 6.2, S_1683): not moving ($42 bits 5
 * and 6 clear), the spindle state $6C 0Ah or 0Ch, and GFS ($41 bit 0, the DSP's good frame sync as the program last read it). On the
 * emulator's drive all three pass at the first good Q (pll and GFS up through the one-track jump). The CXD2510Q datasheet's frame
 * sync protection (13 frames forward, 3 back) and its LOCK rule (GFS sampled at 460 Hz, low after eight low samples) cannot hold
 * GFS low a 2X Q longer for one track. Which gate still fails at the console's Q 09 is what this reads (gap 7fe960ea).
 *
 * WHAT IT DOES. Init, Demute; then eight blocks, each: Setmode 00h, 3 s, Setmode 80h, 1 s, one Pause row (Setloc 00:02:16, ReadN,
 * its first INT1, Pause), peeking one byte with the 19h,60h peek in a loop from the Pause's INT3 acknowledge for 120 ms, and
 * printing each change "t=vv", t in tenths of a ms: the kinds in turn S ($6B, the stage: when 0Dh comes back), G ($41), M ($42),
 * C ($6C). A peek takes ~1.5 ms, so a change is seen up to ~1.5 ms late. Only RAM is read (Test 19h,60h): no servo, sled or spindle
 * command beyond the program's own Setmode / Setloc / ReadN / Pause. Every wait bounded; a half-set flag read again (rule 1).
 * Before the Init a ReadN and Pause set the program's data-mode bit ($6A.0, kept through Init), so the start does not depend on
 * what ran before it in the queue (STATUS "cd-lateack's 22% is the held response's own draw"). No assertions. Prints "Done.".
 * About 45 s.
 *
 * Run here first: `node hwtests/run.js cd-pause-gates --disc --frames=4000 --quiet=3500 --settle=600` (PSX_MODEL and
 * PSX_CD_FIRMWARE the console's; the disc the console held - the SCPH-7501-u2 x3 of 2026-12-17 ran on Ridge Racer (USA), their
 * folders' disc.json, so tools/consolegrade.js grades on it; --disc=ridgeracer here).
 */
#define CDPAUSE_NO_MAIN
#include "../cd-pause/main.cpp"

static uint32_t evT[64]; static uint8_t evV[64]; static int ne;
static void waitc(uint32_t cycles) { const uint32_t t0 = now(); while (now() - t0 < cycles) {} }

static void gateRow(char kind, uint16_t addr) {
    const uint32_t S = 33868800;
    param(0x00); param(0x02); param(0x16); simple(0x02);                 /* Setloc 00:02:16 */
    command(0x06); if (waitInt(3) != 3) { drain(); ackAll(); printf("%c ReadN refused\n", kind); return; }
    drain(); ackAll();
    if (waitInt(1) != 1) { drain(); ackAll(); printf("%c no INT1\n", kind); return; }
    drain(); ackAll();
    command(0x09);                                                       /* Pause */
    if (waitInt(3) != 3) { drain(); ackAll(); printf("%c Pause refused\n", kind); return; }
    drain(); ackAll();
    const uint32_t tack = now();
    ne = 0; int peeks = 0, last = -1; uint32_t done = 0;
    while (now() - tack < S / 1000 * 120) {
        param(0x60); param(addr & 0xFF); param(addr >> 8); command(0x19);
        const uint32_t ts = now();
        for (;;) {
            tick();
            const uint8_t f = irqFlag() & 7;
            if (!f) { if (now() - ts > S / 20) break; continue; }
            if (f == 2) { done = now() - tack; drain(); ackAll(); continue; }   /* the Pause's INT2; its peek's INT3 still to come */
            if (f == 3) {
                const int v = hasResp() ? resp() : -1; drain(); ackAll(); peeks++;
                if (v >= 0 && v != last && ne < 64) { evT[ne] = now() - tack; evV[ne] = (uint8_t)v; ne++; last = v; }
                break;
            }
            drain(); ackAll(); if (f == 5) break;
        }
    }
    printf("%c %02X pause %d peeks %d:", kind, addr, (int)done, peeks);
    for (int i = 0; i < ne; i++) printf(" %d=%02X", (int)(evT[i] / 3387), evV[i]);
    printf("\n");
}

int main() {
    printf("\ncdrom/cd-pause-gates\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    uint16_t prev = initTimer(2, 2);
    lastT = readTimer(2); clk8 = 0;
    const uint32_t S = 33868800;
    /* the program's data-mode bit set first: a read and a Pause (Init keeps it) */
    param(0x00); param(0x02); param(0x16); simple(0x02);
    command(0x06); waitInt(3); drain(); ackAll(); waitInt(1); drain(); ackAll();
    command(0x09); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                  /* Demute */
    if (discSectors() == 0) { printf("disc: none (GetTD gave 0) - nothing to time\n"); restoreTimer(2, prev); ExitCriticalSection(); printf("\nDone.\n"); for (;;) {} }
    static const char kinds[4] = { 'S', 'G', 'M', 'C' };
    static const uint16_t addrs[4] = { 0x6B, 0x41, 0x42, 0x6C };
    for (int b = 0; b < 8; b++) {
        setmode(0x00); waitc(3 * S);
        setmode(0x80); waitc(S);
        gateRow(kinds[b % 4], addrs[b % 4]);
    }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nDone.\n");
    for (;;) {}   /* park after Done. (console day: a program that returns leaves Unirom deaf) */
}
