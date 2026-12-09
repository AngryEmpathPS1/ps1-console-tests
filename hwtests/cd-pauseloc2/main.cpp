/*
 * cdrom/cd-pauseloc2 - cd-pauseloc with the read's landing: GetlocP every 1 ms during the read (hwtests/cd-pauseslot2's poll), then
 * after the Pause's INT2 the hold's decoded headers (GetlocL) and position (GetlocP), timed from the target's INT1 (2026-12-08, the
 * CD session; the owner is AngryEmpath).
 *
 * WHY THE SECOND. cd-pauseloc on the SCPH-7001: GetlocP after the Pause is this core's, row for row; GetlocL takes three forms there
 * (-3 at ~50 ms and -2 at ~59 ms from INT1 as here; -3 already at INT2, ~43 ms; or a sector ahead, -2 at 52 and -1 at ~60) where this
 * core gives the first. Whether the form follows the read's landing, as the paused slot's does (cd-pauseslot2), is this test's question.
 *
 * WHY. hwtests/cd-pauseslot2 on the SCPH-7001 (STATUS "cd-pauseslot2 on the SCPH-7001"): the paused slot's fast / slow form follows
 * the read's landing as land_dadrckeep's rule says, but one ring slot further on - at the Pause's INT2 the console's hold has
 * decoded one sector more since its jump than this core's (the slot being written at INT2 holds target-1 there, target-2 here; the
 * slot-0 sector after the jump is target-4 on both). Three ways give that: the program's INT2 later against the hold, the decoder
 * blind after the hold's jump shorter, or the first sector after a landing begun earlier. This test times the hold's headers and
 * position against INT1 and INT2 both.
 *
 * WHAT IT DOES. Init, Setmode 80h; per row cd-pauseslot's cdLoad (Setloc, ReadN, the INT1 acknowledged, Want Data off / on, Pause,
 * its INT2), then GetlocL and GetlocP alternately, the next 0.5 ms after the last answer, for 80 ms. Each LBA twice (20 rows).
 * Interrupts off, the CD's flags polled (a 1 or 4 read again), every wait bounded (CLAUDE.md console rule 1). Only the drive's
 * normal commands.
 *
 * READ IT LIKE THIS. Per row: "L<lba>: INT1 <cycles from ReadN> pause <cycles INT1 -> Pause written> INT2 <cycles INT1 -> INT2>",
 * then "  R": the read's GetlocP changes (t in 0.1 ms from ReadN; I the INT1 met inside one), then "  L" and "  P": the hold's
 * GetlocL header / GetlocP position changes as t:d - t in 0.1 ms from INT1 (the answer's arrival), d less the target (E an error).
 * No assertions - compare against your emulator. experiments/cd7/holdsplit.js reads it.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-pauseloc2 --disc=xfiles --ntsc --frames=12000 --quiet=9000`
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static uint8_t bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }
static uint32_t unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { uint16_t t = readTimer(2); clk += (uint16_t)(t - lastT); lastT = t; return clk; }

static uint8_t waitInt(uint32_t limit) {
    const uint32_t t0 = now();
    for (;;) {
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) f = irqFlag();
        if (f) return f;
        if (now() - t0 > limit) return 0;
    }
}
static void drain() { idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1; }
static uint8_t cmd(uint8_t c, const uint8_t *p, int np, uint32_t limit = 3386880) {
    idx(0); for (int i = 0; i < np; i++) param(p[i]);
    idx(0); *CD1 = c;
    const uint8_t f = waitInt(limit);
    drain();
    ackAll();
    return f;
}

#define NLBA 10
#define NROW 20
#define NH 48
#define MS1 33869u
#define HOLD (MS1 * 80)
static const uint32_t LBAS[NLBA] = { 270, 141, 530, 80, 50, 255, 228, 34, 565, 485 };   /* cd-pauseslot's */
static uint32_t tInt1[NROW], tPauseW[NROW], tInt2[NROW]; static uint8_t fail[NROW];
static uint32_t lT[NROW][NH], pT[NROW][NH], rT[NROW][NH]; static int16_t lD[NROW][NH], pD[NROW][NH], rD[NROW][NH];
static uint8_t nl[NROW], np_[NROW], nr[NROW];
#define H_ERR (-30000)
#define H_INT1 (-30001)

static void note(uint32_t *T, int16_t *Dv, uint8_t *n, uint32_t t, int16_t d) {
    if (*n && Dv[*n - 1] == d) return;
    if (*n < NH) { T[*n] = t; Dv[*n] = d; (*n)++; }
}
static void show(const char *tag, const uint32_t *T, const int16_t *Dv, int n) {
    printf("  %s", tag);
    for (int i = 0; i < n; i++) {
        const uint32_t t = T[i] / 3387u;
        if (Dv[i] == H_ERR) printf(" %u:E", t); else if (Dv[i] == H_INT1) printf(" %u:I", t); else printf(" %u:%d", t, Dv[i]);
    }
    printf("\n");
}
/* One GetlocL (0x10: header at bytes 0-2) or GetlocP (0x11: absolute at bytes 5-7); the sector less lba, or H_ERR. */
static int16_t loc(uint8_t c, int32_t lba) {
    idx(0); *CD1 = c;
    const uint8_t f = waitInt(MS1 * 20);
    if (f != 3) { drain(); ackAll(); return H_ERR; }
    uint8_t r[8]; int n = 0;
    idx(1); while ((*CD0 & 0x20) && n < 8) r[n++] = *CD1;
    drain(); ackAll();
    if (n < 8) return H_ERR;
    const int o = c == 0x10 ? 0 : 5;
    return (int16_t)((int32_t)((unbcd(r[o]) * 60 + unbcd(r[o + 1])) * 75 + unbcd(r[o + 2])) - 150 - lba);
}

static uint32_t load(int row, uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t locv[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    idx(0); *CD3 = 0x00;
    if (cmd(0x02, locv, 3) != 3) return 1;
    const uint32_t t0 = now();
    if (cmd(0x06, 0, 0) != 3) return 2;
    /* GetlocP every 1 ms while the position is not one to four short of the target (at or past it means a jump back to come) */
    int32_t last = -100000; int got1 = 0; uint32_t ti = 0;
    for (;;) {
        if (last >= -4 && last <= -1) break;
        if (now() - t0 > 135476000u) return 7;
        const uint32_t ts = now();
        idx(0); *CD1 = 0x11;
        uint8_t f = waitInt(MS1 * 20);
        if (f == 1) { got1 = 1; ti = now(); note(rT[row], rD[row], &nr[row], ti - t0, H_INT1); drain(); ackAll(); f = waitInt(MS1 * 20); }
        if (f != 3) { drain(); ackAll(); note(rT[row], rD[row], &nr[row], now() - t0, H_ERR); }
        else {
            uint8_t r[8]; int n = 0;
            idx(1); while ((*CD0 & 0x20) && n < 8) r[n++] = *CD1;
            drain(); ackAll();
            if (n < 8) note(rT[row], rD[row], &nr[row], now() - t0, H_ERR);
            else { last = (int32_t)((unbcd(r[5]) * 60 + unbcd(r[6])) * 75 + unbcd(r[7])) - 150 - (int32_t)lba; note(rT[row], rD[row], &nr[row], now() - t0, (int16_t)last); }
        }
        if (got1) break;
        while (now() - ts < MS1) {}
    }
    if (!got1) {
        if (waitInt(135476000u) != 1) return 3;
        ti = now();
        drain();
        ackAll();
    }
    tInt1[row] = ti - t0;
    idx(0); *CD3 = 0x00; *CD3 = 0x80;
    tPauseW[row] = now() - ti;
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    const uint32_t t2 = now();
    tInt2[row] = t2 - ti;
    drain();
    ackAll();
    for (int k = 0; now() - t2 < HOLD; k++) {
        const uint8_t c = (k & 1) ? 0x11 : 0x10;
        const int16_t d = loc(c, (int32_t)lba);
        const uint32_t t = now() - ti;
        if (c == 0x10) note(lT[row], lD[row], &nl[row], t, d); else note(pT[row], pD[row], &np_[row], t, d);
        const uint32_t ts = now(); while (now() - ts < MS1 / 2) {}
    }
    idx(0); *CD3 = 0x00;
    return 0;
}


int main() {
    printf("\ncdrom/cd-pauseloc2\n");
    printf("GetlocP through the read; after Setloc / ReadN / INT1 / Want Data / Pause / INT2: GetlocL and GetlocP alternately for 80 ms.\n");
    printf("Needs The X-Files (USA) Disc 1. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(338690000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    for (int r = 0; r < NROW; r++) fail[r] = (uint8_t)load(r, LBAS[r % NLBA]);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("Init INT%u/INT%u, Setmode INT%u\n", i3, i2, sm);
    for (int r = 0; r < NROW; r++) {
        const uint32_t lba = LBAS[r % NLBA];
        if (fail[r]) { printf("L%u: failed at step %u\n", lba, fail[r]); continue; }
        printf("L%u: INT1 %u pause %u INT2 %u\n", lba, tInt1[r], tPauseW[r], tInt2[r]);
        show("R", rT[r], rD[r], nr[r]);
        show("L", lT[r], lD[r], nl[r]);
        show("P", pT[r], pD[r], np_[r]);
    }
    printf("\nDone.\n");
    for (;;) {}
}
