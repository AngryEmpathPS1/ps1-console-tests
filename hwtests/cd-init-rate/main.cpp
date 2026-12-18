/*
 * cdrom/cd-init-rate - how fast the disc turns after an Init, read as a sector rate: 300 sectors' INT1s timed end to end at
 * home after an Init, and after a short, a medium and a long seek (2026-12-18, the CD session; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-init-turn on the SCPH-7001 x2: the idle head's turn at home is 9.466 sectors after an Init (flat over 14 s)
 * and still 9.471 after a 16-sector read and a Pause 1.5 s after one, where hwtests/cd-head's after-Pause row (which comes after
 * SeekL 00:02:16 and SeekL 00:30:00) reads 9.445 and the spiral 9.434; this core's drive program 9.425 after both. An idle hold
 * that jumps back a track when its address comes round turns in the spiral's time, so a longer turn is the disc turning slower:
 * ~0.4%. cd-int1-spread at 00:30:00 after a long seek reads 451,496-451,602 cycles a sector on the 7001 x7 (451,584 exact). Is
 * the disc slow while READING after an Init too (a spindle state), and what clears it (any seek, a sled move, a speed change)?
 *
 * WHAT IT DOES. Interrupts off, the CD's flags polled psx-spx's way, every wait bounded (CLAUDE.md console rule 1); Timer 2 at the
 * system clock unwrapped in software. Single speed throughout (Setmode 00h). NROUND rounds of four parts, each a ReadN from
 * 00:02:16 timed over its INT1s 1..301 (300 sector times, end to end, so each INT1's jitter enters twice, not 300 times), a Pause,
 * then GetlocP every 20 ms for 2.4 s (cd-head's IDLE format):
 *   A: Init, then the read (the Setloc from home is a short seek).
 *   B: SeekL 00:02:16 and 1 s of hold, then the read (a short seek and a hold).
 *   C: SeekL 00:05:00 (a sled move, ~180 tracks), then the read (back the same way).
 *   D: SeekL 00:30:00 (a long seek, the spindle to another speed), then the read.
 * Commands: Init 0Ah, Setloc 02h, SeekL 15h, ReadN 06h, Pause 09h, Setmode 0Eh, GetlocP 11h only - no test command, no raw servo.
 * ~1.5 minutes.
 *
 * READ IT LIKE THIS. Per part a line: the round, the part, the 300 sectors' cycles and their mean (451,584 a sector is exact),
 * then the hold's GetlocP runs (experiments/head7001/idlehalves.js fits them). No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-init-rate --disc=xfiles --settle=600 --frames=12000 --quiet=12000`
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define MS(n) ((uint32_t)(n) * 33869u)
#define NROUND 3

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static uint8_t resp() { idx(1); return *CD1; }
static bool hasResp() { return (*CD0 & 0x20) != 0; }
static void drain() { for (int n = 0; n < 32 && hasResp(); n++) resp(); }   /* rule 1: bounded (the FIFO holds 16) */
static uint8_t bcd(uint32_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static uint32_t unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t cycles) { const uint32_t t0 = now(); while (now() - t0 < cycles) {} }

struct Got { uint8_t flag, n, b[8]; uint32_t t; };
static Got take(uint32_t limit = MS(3000)) {
    Got g; g.flag = 0; g.n = 0; g.t = 0;
    const uint32_t t0 = now();
    for (;;) {
        const uint32_t t = now();
        uint8_t f = irqFlag();
        /* An old board's flag can read 1 before 3, or 4 before 5 (psx-spx "Unstable IRQ Flag polling"): read it again. */
        if (f == 1 || f == 4) { const uint8_t f2 = irqFlag(); if (f2) f = f2; }
        if (f) { g.flag = f; g.t = t; break; }
        if (t - t0 > limit) { g.t = t; return g; }
    }
    while (hasResp() && g.n < 8) g.b[g.n++] = resp();
    drain();
    ackAll();
    return g;
}
static Got takeKind(uint8_t k, uint32_t limit = MS(3000)) {
    for (;;) { const Got g = take(limit); if (!g.flag || g.flag == k || g.flag == 5) return g; }
}
static void setloc(uint32_t lba) {
    const uint32_t a = lba + 150;
    ackAll(); param(bcd(a / 4500)); param(bcd((a / 75) % 60)); param(bcd(a % 75)); command(0x02); takeKind(3);
}
static void setmode(uint8_t m) { ackAll(); param(m); command(0x0E); takeKind(3); }
static uint32_t pauseAll() {
    ackAll(); command(0x09); uint32_t t = now();
    for (int i = 0; i < 24; i++) { const Got g = take(MS(2000)); t = g.t; if (!g.flag || g.flag == 2) break; }
    ackAll(); drain(); return t;
}
static uint32_t initDrive() { ackAll(); command(0x0A); take(); return takeKind(2, MS(5000)).t; }
static uint32_t readThenPause(uint32_t lba, int count) {
    setloc(lba); ackAll(); command(0x06); take();
    for (int i = 0; i < count; i++) takeKind(1);
    return pauseAll();
}
static int lbaOf(uint8_t m, uint8_t s, uint8_t f) { return (int)((unbcd(m) * 60 + unbcd(s)) * 75 + unbcd(f)) - 150; }

#define NIDLE 120
#define NOPOS (-100000)
static int idlePos[NIDLE]; static int idleN;
static void pollIdle() {
    const uint32_t t0 = now();
    idleN = 0;
    while (idleN < NIDLE) {
        const uint32_t due = t0 + MS(20) * (uint32_t)idleN;
        while ((int32_t)(now() - due) < 0) {}
        ackAll(); command(0x11);
        const Got g = take();
        idlePos[idleN++] = (g.flag == 3 && g.n >= 8) ? lbaOf(g.b[5], g.b[6], g.b[7]) : NOPOS - g.flag;
    }
}
static void msf(int lba) {
    if (lba <= NOPOS) { printf("INT%d", NOPOS - lba); return; }
    const int a = lba + 150;
    printf("%02d:%02d:%02d", a / 4500, (a / 75) % 60, a % 75);
}
static void showIdle(const char* part, int from, int round) {
    printf("  after %s, from %d s, round %d\n   ", part, from, round);
    int i = 0, col = 0;
    while (i < idleN) {
        int j = i + 1;
        while (j < idleN && idlePos[i] > NOPOS && idlePos[j] >= idlePos[j - 1] && idlePos[j] - idlePos[j - 1] <= 3) j++;
        printf(" "); msf(idlePos[i]);
        if (j - i > 1) { printf(".."); msf(idlePos[j - 1]); }
        printf("(%d)", j - i);
        if (++col % 5 == 0 && j < idleN) printf("\n   ");
        i = j;
    }
    printf("\n");
}
#define NSEC 300

static Got seekL(uint32_t lba) { setloc(lba); ackAll(); command(0x15); takeKind(3); return takeKind(2, MS(5000)); }
/* ReadN from `lba`: the time from the first INT1 to the 301st, in cycles (0 if one is missing), then Pause. */
static uint32_t timedRead(uint32_t lba, int* got) {
    setloc(lba); ackAll(); command(0x06); take();
    uint32_t t1 = 0, tn = 0; int n = 0;
    for (int i = 0; i <= NSEC; i++) {
        const Got g = takeKind(1);
        if (g.flag != 1) break;
        if (i == 0) t1 = g.t;
        tn = g.t; n++;
    }
    pauseAll();
    *got = n;
    return n == NSEC + 1 ? tn - t1 : 0;
}
static const char* PART[] = { "A after Init", "B after SeekL 00:02:16", "C after SeekL 00:05:00", "D after SeekL 00:30:00" };

int main() {
    printf("\ncdrom/cd-init-rate\n");
    printf("300 sectors timed end to end at 00:02:16 after an Init, a short, a medium and a long seek; the hold after each.\n");
    printf("About a minute and a half; nothing prints until each part is done.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    printf("IDLE: GetlocP's absolute sector every 20 ms for 2.4 s, as runs of climbing sectors (count):\n");
    for (int r = 0; r < NROUND; r++) {
        for (int p = 0; p < 4; p++) {
            if (p == 0) { initDrive(); setmode(0x00); }
            else if (p == 1) { seekL(16); idle(MS(1000)); }
            else if (p == 2) seekL(5 * 60 * 75 - 150);
            else seekL(30 * 60 * 75 - 150);
            int n = 0;
            const uint32_t c = timedRead(16, &n);
            pollIdle();
            printf("  after %s, round %d\n", PART[p], r);
            printf("   READ %d INT1s, 300 sectors %u cycles, mean %u.%02u\n", n, (unsigned)c, (unsigned)(c / NSEC), (unsigned)((c % NSEC) * 100 / NSEC));
            printf("   ");
            int i = 0, col = 0;
            while (i < idleN) {
                int j = i + 1;
                while (j < idleN && idlePos[i] > NOPOS && idlePos[j] >= idlePos[j - 1] && idlePos[j] - idlePos[j - 1] <= 3) j++;
                printf(" "); msf(idlePos[i]);
                if (j - i > 1) { printf(".."); msf(idlePos[j - 1]); }
                printf("(%d)", j - i);
                if (++col % 5 == 0 && j < idleN) printf("\n   ");
                i = j;
            }
            printf("\n");
        }
    }
    printf("RESUME\n");

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncdrom/cd-init-rate: Done.\n");
    for (;;) VSync(0);
}
