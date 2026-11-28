/*
 * cdrom/cd-spinpeek - where a drive that will not read gives up, read from inside the drive: the drive program's own focus and
 * spindle state, peeked through an Init, a Stop, a MotorOn and a ReadTOC (2026-11-28, the Fable CD session).
 *
 * WHY. Both SCPH-1001s stopped reading discs (the first on 2026-11-25: hwtests/cd-pause-stages found ~10% of its Q frames wrong
 * that day; the second answered hwtests/cd-discid "no disc" on 2026-11-28 - Getstat 00 after Init, GetTN INT5 01 80). Both still
 * answer over the cable. hwtests/cd-spinprobe (2026-11-09) watches such a drive from outside (Getstat every 50 ms); the drive's
 * program keeps the whole story in its RAM (docs/DRIVE-PROGRAM.md 6.1, SC430916 - the SCPH-1001's own): $6C the focus and spindle
 * state, $73 the FOK debounce, $41 GFS, $9D the focus losses in a row, $40 no disc / TOC read, 01E9 / 01EA the balance and gain
 * steps, 0200 the raw Q. Test 19h,60h,lo,hi reads a byte of it (~2 ms a peek), so the place a spin-up fails can be named:
 * no focus at all, focus found and lost, focus held with no frames, or frames with no good Q.
 *
 * WHAT IT DOES. Interrupts off, the CD's flag polled psx-spx's way, every wait bounded (rule 1), Timer 2 at the system clock / 8.
 * Getstat and Test 20h (the version), the bytes as found; then five commands - Init, Stop, MotorOn, ReadTOC, Reset - each with its first
 * response and then peeks of $6C $73 $41 $9D $40 $6D in turn ($6C every third) until $6C has sat at 00 (stopped), 0A or 0C
 * (running) for 3 s, or 20-25 s. Every CHANGE of a byte is kept with its time; any other response that arrives under the peeks
 * (the command's second, a late INT5) is kept with its bytes. Then Getstat, GetTN, GetID and GetlocP. Nothing printed inside a
 * watch. No seek is asked, no sector read; four spin-up tries at most, what a power-on does once. SAFE FOR THE DRIVE. Under 2 min.
 *
 * READ IT LIKE THIS. Per command: "first INTn bytes", the other responses, then per byte "t=vv" (t in ms from the command's write):
 *   $6C  1 lens down, 2 / 4 the two Focus-On tries, 3 / 5 lens down between and after, 6 spindle kick (focus found), 8 balance,
 *        9 gain, 7 adjustments already done, 0A single speed with CLV on, 10 / 11 / 12 stopping, braking, laser off, 00 stopped.
 *   $73  20 = FOK steady, 10 = FOK low and counting (64 ms of low is a focus loss), 00 = lost; meaningful from state 6 on.
 *   $41  bit 0 GFS now, bit 2 GFS held (frames locked: the "motor on" bit of the status).   $9D focus losses in a row (10 gives up).
 *   $40  bit 6 no disc / disc failed, bit 7 TOC read, bit 0 the sled's retract running.     $6D 01 no motor, 02 idle, 20 seeking.
 * A healthy drive from power-on: 1 2 6 8 9 0A in ~1.3 s, GFS held, $40 bit 7 soon after (the model: PREDICTED.txt).
 * THE RESET ROW IS THE ONE TO READ on a drive that had already given up: once $40 bit 6 (no disc) is set the program refuses
 * Stop and MotorOn (INT5 80h) and Init starts nothing, until the lid opens or the drive is reset (docs/DRIVE-PROGRAM.md 4.2, 6.3).
 * The addresses are SC430916's (dumped off an SCPH-5000; the SCPH-1001's own US program of the same version, 95/07/24 C1, is not
 * dumped and runs as it here). Another program's bytes sit elsewhere: read this test only on a C1 drive.
 *   1 2 3 4 5 00, $40 bit 6:        no focus on either try - no disc in the drive, or no reflection at all (laser, lens).
 *   2 -> 6 and back to 1, $9D up:   focus found and lost - a weak or dirty laser, or a disc that wobbles out of range.
 *   6 (8) held ~4 s, no GFS, 00:    focus holds and no frames - the spindle is not turning the disc, or the RF is too weak to lock.
 *   0A, GFS held, no TOC, late INT5: frames but no good Q - reading at the edge (the first SCPH-1001's state on 2026-11-25).
 * The Stop's 11 -> 12 time is half of what the brake had left when the disc stopped turning (/OV64): a disc that never spun
 * stops at once, one at speed takes longer.
 *
 * THE RULE: run it here first: `PSX_MODEL=SCPH-1001 node hwtests/run.js cd-spinpeek --disc=xfiles --frames=6000 --quiet=5500`
 * and with no disc (PREDICTED.txt has both).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <stdio.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define MS(n) ((uint32_t)(n) * 4234u)   /* Timer 2 at the system clock / 8: 4,233.6 a ms */

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t p) { idx(0); *CD2 = p; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static uint8_t resp() { idx(1); return *CD1; }
static bool hasResp() { return (*CD0 & 0x20) != 0; }
static void drain() { for (int i = 0; i < 32 && hasResp(); i++) resp(); }   /* rule 1: bounded (the FIFO holds 16) */

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t ticks) { const uint32_t t0 = now(); while (now() - t0 < ticks) {} }

static uint8_t rb[16]; static int nrb;
/* the next response within `limit` (its INT number, 0 if none; rb its bytes), psx-spx's polling: a 1 or 4 read again */
static uint8_t take(uint32_t limit) {
    const uint32_t t0 = now();
    uint8_t f = 0;
    for (;;) {
        f = irqFlag();
        if (f) { if (f == 1 || f == 4) { idle(25); f = irqFlag(); } break; }
        if (now() - t0 > limit) return 0;
    }
    nrb = 0; while (nrb < 16 && hasResp()) rb[nrb++] = resp();
    drain();
    ackAll();
    return f;
}
static void printResp(uint8_t f) { printf("INT%u", f); for (int i = 0; i < nrb && i < 8; i++) printf(" %02X", rb[i]); }

/* responses that are not a peek's: the watched command's second, a late INT5 */
#define MAXO 12
static struct { uint32_t ms; uint8_t intn, n, b[4]; } oth[MAXO];
static int noth;
static uint32_t base;

/* one byte of the drive's RAM (Test 19h,60h,lo,hi), -1 if no INT3 came in 100 ms */
static int peek(uint16_t addr) {
    param(0x60); param(addr & 0xFF); param(addr >> 8); command(0x19);
    const uint32_t t0 = now();
    for (;;) {
        uint8_t f = irqFlag();
        if (!f) { if (now() - t0 > MS(100)) return -1; continue; }
        if (f == 1 || f == 4) { idle(25); f = irqFlag(); }
        if (f == 3) { const int v = hasResp() ? resp() : -1; drain(); ackAll(); return v; }
        if (noth < MAXO) {
            oth[noth].ms = (now() - base) / 4234u; oth[noth].intn = f; oth[noth].n = 0;
            while (oth[noth].n < 4 && hasResp()) oth[noth].b[oth[noth].n++] = resp();
            noth++;
        }
        drain(); ackAll();
    }
}

#define NV 6
static const uint16_t VA[NV] = { 0x6C, 0x73, 0x41, 0x9D, 0x40, 0x6D };
static const uint8_t  VM[NV] = { 0xFF, 0xFF, 0x05, 0xFF, 0xC1, 0xFF };
static const uint8_t ORDER[9] = { 0, 1, 2, 0, 3, 2, 0, 4, 5 };
#define MAXE 420
#define PERV 70
static struct { uint32_t ms; uint8_t var, val; } ev[MAXE];
static int nev, perVar[NV], dropped[NV], lastV[NV];

static void phase(const char *name, uint8_t cmd, uint32_t capMs) {
    int peeks = 0, failed = 0, gfsNow = 0, gfsSeen = 0, fokMin = 0x100, st = -1, k = 0;
    nev = 0; noth = 0;
    for (int i = 0; i < NV; i++) { perVar[i] = dropped[i] = 0; lastV[i] = -1; }
    ackAll(); drain();
    base = now();
    command(cmd);
    const uint8_t f0 = take(MS(3000));
    const int n0 = nrb; uint8_t b0[8]; for (int i = 0; i < 8; i++) b0[i] = i < nrb ? rb[i] : 0;
    uint32_t steadySince = now();
    while (now() - base < MS(capMs)) {
        const int vi = ORDER[k]; k = (k + 1) % 9;
        const int v = peek(VA[vi]);
        if (v < 0) { if (++failed > 50) break; continue; }
        peeks++;
        if (vi == 1 && st >= 6 && st <= 0x0F && v < fokMin) fokMin = v;
        if (vi == 2) { gfsSeen++; if (v & 1) gfsNow++; }
        int rec = v & VM[vi];
        if (vi == 1) rec = v >= 0x20 ? 0x20 : v ? 0x10 : 0x00;
        if (rec != lastV[vi]) {
            lastV[vi] = rec;
            if (vi == 0) { st = rec; steadySince = now(); }
            if (nev < MAXE && perVar[vi] < PERV) { ev[nev].ms = (now() - base) / 4234u; ev[nev].var = (uint8_t)vi; ev[nev].val = (uint8_t)rec; nev++; perVar[vi]++; }
            else dropped[vi]++;
        }
        if ((st == 0x00 || st == 0x0A || st == 0x0C) && now() - steadySince > MS(3000)) break;
    }
    const uint32_t watched = (now() - base) / 4234u;
    static const uint16_t EA[5] = { 0x6C, 0x6D, 0x40, 0x9D, 0x4A };
    int e[5]; for (int i = 0; i < 5; i++) e[i] = peek(EA[i]);
    const int bal = peek(0x1E9), gain = peek(0x1EA);
    int q[20]; for (int i = 0; i < 10; i++) q[i] = peek(0x200 + i);
    for (int i = 0; i < 10; i++) q[10 + i] = peek(0x210 + i);
    /* the watch is over: print */
    printf("%s: first INT%u", name, f0);
    for (int i = 0; i < n0 && i < 8; i++) printf(" %02X", b0[i]);
    printf(" ; watched %u ms, %d peeks, %d unanswered\n", (unsigned)watched, peeks, failed);
    for (int i = 0; i < noth; i++) {
        printf("  other response at %u ms: INT%u", (unsigned)oth[i].ms, oth[i].intn);
        for (int j = 0; j < oth[i].n; j++) printf(" %02X", oth[i].b[j]);
        printf("\n");
    }
    for (int vi = 0; vi < NV; vi++) {
        printf("  $%02X:", (unsigned)VA[vi]);
        for (int i = 0; i < nev; i++) if (ev[i].var == vi) printf(" %u=%02X", (unsigned)ev[i].ms, ev[i].val);
        if (dropped[vi]) printf(" (+%d changes not kept)", dropped[vi]);
        printf("\n");
    }
    if (fokMin > 0xFF) printf("  FOK debounce in states 06-0F: not seen there");
    else printf("  FOK debounce in states 06-0F: least %02X", (unsigned)fokMin);
    printf(" ; GFS high in %d of %d peeks of $41\n", gfsNow, gfsSeen);
    printf("  at the end: $6C %02X $6D %02X $40 %02X $9D %02X $4A %02X balance %d gain %d\n",
           (unsigned)(e[0] & 0xFF), (unsigned)(e[1] & 0xFF), (unsigned)(e[2] & 0xFF), (unsigned)(e[3] & 0xFF), (unsigned)(e[4] & 0xFF), bal, gain);
    printf("  raw Q:");  for (int i = 0; i < 10; i++) printf(" %02X", (unsigned)(q[i] & 0xFF));
    printf(" ; Q kept:"); for (int i = 10; i < 20; i++) printf(" %02X", (unsigned)(q[i] & 0xFF));
    printf("\n");
}

static void one(const char *name, uint8_t c, int p, uint32_t second) {
    if (p >= 0) param((uint8_t)p);
    command(c);
    const uint8_t f = take(MS(3000));
    printf("%s: ", name); printResp(f);
    if (second && f == 3) { const uint8_t g = take(second); printf(" ; second "); printResp(g); }
    printf("\n");
}

int main() {
    printf("\ncdrom/cd-spinpeek\nThe drive program's focus and spindle state ($6C), FOK, GFS and focus losses through Init, Stop, MotorOn, ReadTOC.\n");
    EnterCriticalSection();
    const uint16_t prevMode = read16(T2_MODE);
    write16(T2_MODE, 0x200);
    lastT = read16(T2_COUNT); clk = 0; now();
    ackAll(); drain();
    one("Getstat", 0x01, -1, 0);
    one("Test 20h", 0x19, 0x20, 0);
    {
        const int a = peek(0x6C), b = peek(0x6D), c = peek(0x40), d = peek(0x9D), e = peek(0x4A), bal = peek(0x1E9), gain = peek(0x1EA);
        printf("as found: $6C %02X $6D %02X $40 %02X $9D %02X $4A %02X balance %d gain %d\n",
               (unsigned)(a & 0xFF), (unsigned)(b & 0xFF), (unsigned)(c & 0xFF), (unsigned)(d & 0xFF), (unsigned)(e & 0xFF), bal, gain);
    }
    phase("Init", 0x0A, 20000);
    phase("Stop", 0x08, 10000);
    phase("MotorOn", 0x07, 20000);
    phase("ReadTOC", 0x1E, 25000);
    /* Reset (1Ch): the drive's program starts over as at power-on - RAM cleared (the "no disc" flag $40.6 with it, which makes
       Stop and MotorOn refuse and Init do nothing), the lid found shut, the sled retracted, then the WHOLE spin-up with balance
       and gain. A drive that gave up long before this test ran shows its failing try here. */
    phase("Reset", 0x1C, 25000);
    one("Getstat", 0x01, -1, 0);
    one("GetTN", 0x13, -1, 0);
    one("GetID", 0x1A, -1, MS(5000));
    one("GetlocP", 0x11, -1, 0);
    write16(T2_MODE, prevMode);
    ExitCriticalSection();
    printf("\ncdrom/cd-spinpeek: Done.\n");
    for (;;) VSync(0);   /* park after Done. (console day: a program that returns leaves Unirom deaf) */
}
