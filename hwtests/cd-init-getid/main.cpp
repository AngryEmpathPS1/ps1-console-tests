/*
 * cdrom/cd-init-getid - Init's second response after nugget's own prefix (Init, 10 ms, Setmode 0, GetID, GetTN) and an idle, against
 * the same with Setmode alone (2026-12-18, the CD session; the owner is AngryEmpath).
 *
 * WHY. nugget's cdlinit asserts Init completes in >= 50 ms (its author: "typical ... around 120ms" on a 9001). In its chain the Init
 * comes after cdlid's last test - resetCDRom (Init, 10 ms, Setmode 0), GetID, GetTN - and ~580 ms of the framework's printing. Both of
 * this core's engines complete it in 35-49 ms. hwtests/cd-init-idle measured only Init after Init: on the ~126 ms tick (one turn of
 * the disc at home) up to 300 ms, 3.5-9 ms from 500 ms on - neither the author's 120 ms after ~580 ms. Whether GetID / GetTN (or
 * Setmode) between the two Inits change that is unmeasured: this measures it.
 *
 * WHAT IT DOES. Init, then NROUND rounds; a round runs both prefixes at every idle in IDLEMS once, the order rotated by the round:
 * prefix P (Init, 10 ms, Setmode 0, GetID, GetTN - nugget's) or S (Init, 10 ms, Setmode 0), the idle, then the measured Init.
 * Interrupts off, the CD's flags polled psx-spx's way, every wait bounded (CLAUDE.md console rule 1). Commands: Init 0Ah, Setmode
 * 0Eh, GetID 1Ah, GetTN 13h only - no test command, no raw servo. ~2 minutes.
 *
 * READ IT LIKE THIS. One line a trial: the prefix, the idle (ms), the round, the measured Init's INT3 from its write and INT2 from the
 * INT3, in system clock cycles (1 ms = 33,869), each response's first byte; then the prefix's GetID INT2 from its INT3. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-init-getid --disc=xfiles --settle=600 --frames=12000 --quiet=12000`
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define MS(n) ((uint32_t)(n) * 33869u)

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;

static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static bool hasResp() { return (*CD0 & 0x20) != 0; }
static uint8_t resp() { idx(1); return *CD1; }
static void drain() { for (int n = 0; n < 32 && hasResp(); n++) resp(); }   /* rule 1: bounded (the FIFO holds 16) */

/* Timer 2 on the system clock, widened to 32 bits by polling (every loop here reads it well inside its 65,536-cycle wrap). */
static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t cycles) { const uint32_t t0 = now(); while (now() - t0 < cycles) {} }

static int timeouts;
struct Got { uint8_t flag, stat; uint32_t t; };
/* The next interrupt, read again on an unexpected first 1 or 4 (psx-spx "Unstable IRQ Flag polling"), bounded in time. */
static Got take(uint32_t limit = MS(3000)) {
    Got g = { 0, 0, 0 };
    const uint32_t t0 = now();
    for (;;) {
        const uint32_t t = now();
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) f = irqFlag();
        if (f) { g.flag = f; g.t = t; break; }
        if (t - t0 > limit) { g.t = t; timeouts++; return g; }
    }
    if (hasResp()) g.stat = resp();
    drain();
    ackAll();
    return g;
}

struct Row { Got a, b; uint32_t t0; };
/* A command and its responses: the first, and a second when the first is INT3 and the command has one. */
static Row cmd(uint8_t c, int nparam, uint8_t p0, bool second) {
    Row r;
    ackAll();
    idx(0);
    for (int i = 0; i < nparam; i++) *CD2 = p0;
    r.t0 = now();
    command(c);
    r.a = take();
    r.b = (second && r.a.flag == 3) ? take() : Got{ 0, 0, 0 };
    return r;
}
static Row init() { return cmd(0x0A, 0, 0, true); }

#define NIDLE 6
#define NROUND 6
static const uint16_t IDLEMS[NIDLE] = { 0, 100, 300, 500, 580, 750 };
static Row row[2][NROUND][NIDLE], gid[NROUND][NIDLE];

int main() {
    printf("\ncdrom/cd-init-getid\n");
    printf("Init's INT2 after nugget's prefix (P: Init, 10 ms, Setmode 0, GetID, GetTN) or Setmode alone (S), then an idle; %d rounds. No assertions.\n\n", NROUND);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    init();
    for (int r = 0; r < NROUND; r++)
        for (int k = 0; k < 2 * NIDLE; k++) {
            const int j = (k + 5 * r) % (2 * NIDLE), p = j & 1, i = j >> 1;
            init();                                  /* resetCDRom: the Init ... */
            idle(MS(10));                            /* ... its 10 ms ... */
            cmd(0x0E, 1, 0, false);                  /* ... and Setmode 0 */
            if (p == 0) {
                gid[r][i] = cmd(0x1A, 0, 0, true);   /* GetID */
                cmd(0x13, 0, 0, false);              /* GetTN */
            }
            idle(MS(IDLEMS[i]));
            row[p][r][i] = init();
        }

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("Cycles at the system clock (1 ms = 33,869). INT3 from the command write, INT2 from the INT3.\n");
    for (int p = 0; p < 2; p++)
        for (int i = 0; i < NIDLE; i++)
            for (int r = 0; r < NROUND; r++) {
                const Row &x = row[p][r][i];
                printf("%c idle %4u r%d  INT%d %8u (%02x)", p ? 'S' : 'P', (unsigned)IDLEMS[i], r, x.a.flag, (unsigned)(x.a.t - x.t0), x.a.stat);
                if (x.b.flag) printf("   INT%d %9u (%02x)", x.b.flag, (unsigned)(x.b.t - x.a.t), x.b.stat);
                else printf("   no second response");
                if (!p) printf("   GetID INT%d %8u", gid[r][i].b.flag, (unsigned)(gid[r][i].b.t - gid[r][i].a.t));
                printf("\n");
            }
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-init-getid: Done.\n");
    for (;;) VSync(0);
}
