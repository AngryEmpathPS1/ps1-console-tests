/*
 * cdrom/cd-init-idle - Init's second response (INT2 after its INT3) against how long the drive sat idle after the Init before it
 * (2026-12-10, the CD session, main's go; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-init on the SCPH-9001 measured the two ends: back to back Init completes 4.20-4.22M cycles after its INT3 (~124 ms,
 * nugget's "typical ~120ms"), after 1 s idle 263-284k (~8 ms); this core under the drive program matches both within 1% (STATUS
 * "nuggetfw 801 -> 799 at v0.377.428"). nugget's cdlinit (>= 50 ms, one console, "may be a bit flaky ... depending on the motors
 * status") reads 33-49 ms on this core in its suite - a drive state BETWEEN the two ends, idle for some time after the file before.
 * Nobody has measured the middle: where Init's long completion falls to the short one, and whether it falls at once or by degrees.
 *
 * WHAT IT DOES. Init, then NROUND rounds; a round runs every idle in IDLEMS once, the order rotated by the round: an Init (its INT2
 * taken: the drive in the state an Init leaves), the idle, then the measured Init. Interrupts off, the CD's flags polled psx-spx's
 * way, every wait bounded (CLAUDE.md console rule 1). Only Init (0Ah): no test command, no raw servo. ~1 minute.
 *
 * READ IT LIKE THIS. One line a trial: the idle (ms), the round, the measured Init's INT3 from its write and INT2 from the INT3, in
 * system clock cycles (1 ms = 33,869), and each response's first byte. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-init-idle --disc=xfiles --settle=600 --frames=6000`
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

/* Wrap-safe: every loop that waits calls now(), far more often than once per 65,536 cycles. */
static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t cycles) { const uint32_t t0 = now(); while (now() - t0 < cycles) {} }

static int timeouts;
struct Got { uint8_t flag, stat; uint32_t t; };
/* Wait for a flag (up to `limit` cycles), note when, read its first response byte, drain, acknowledge. A first 1 or 4 is read again
 * (psx-spx "Unstable IRQ Flag polling", CLAUDE.md rule 1). */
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

struct InitRow { Got a, b; uint32_t t0; };
static InitRow init() {
    InitRow r;
    ackAll();
    r.t0 = now();
    command(0x0A);
    r.a = take();
    r.b = r.a.flag == 3 ? take() : Got{ 0, 0, 0 };
    return r;
}

#define NIDLE 10
#define NROUND 8
static const uint16_t IDLEMS[NIDLE] = { 0, 25, 50, 100, 150, 200, 300, 500, 750, 1000 };
static InitRow row[NROUND][NIDLE];

int main() {
    printf("\ncdrom/cd-init-idle\n");
    printf("Init's INT2 against the idle after the Init before it (0-1000 ms, %d rounds, the order rotated). No assertions.\n\n", NROUND);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();

    init();
    for (int r = 0; r < NROUND; r++)
        for (int k = 0; k < NIDLE; k++) {
            const int i = (k + 3 * r) % NIDLE;
            init();                          /* the state an Init leaves */
            idle(MS(IDLEMS[i]));
            row[r][i] = init();
        }

    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("Cycles at the system clock (1 ms = 33,869). INT3 from the command write, INT2 from the INT3.\n");
    for (int i = 0; i < NIDLE; i++)
        for (int r = 0; r < NROUND; r++) {
            const InitRow &x = row[r][i];
            printf("idle %4u r%d  INT%d %8u (%02x)", (unsigned)IDLEMS[i], r, x.a.flag, (unsigned)(x.a.t - x.t0), x.a.stat);
            if (x.b.flag) printf("   INT%d %9u (%02x)\n", x.b.flag, (unsigned)(x.b.t - x.a.t), x.b.stat);
            else printf("   no second response\n");
        }
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-init-idle: Done.\n");
    for (;;) VSync(0);
}
