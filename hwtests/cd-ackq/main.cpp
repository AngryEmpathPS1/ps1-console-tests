/*
 * cdrom/cd-ackq - how soon a second response that waited behind an unacknowledged INT3 arrives once the INT3 is acknowledged
 * (2026-12-16, the CD session; the owner is AngryEmpath).
 *
 * WHY. nugget's cdlinit.c (cdlInitDelayed) writes Init, leaves its INT3 unacknowledged for 500 ms - Init's work finishes behind it
 * - then acknowledges it and times the INT2: "we're really only measuring the roundtrip of the communication between the CPU and the
 * mechacon. It typically takes 350us" (asserted 100-1,000 us, on its author's SCPH-9001). The drive's own program here answers in
 * 1,088-1,536 us, the hand-written planner in 128-320 us. Our consoles have timed only an INT1 behind a pending INT3
 * (hwtests/cd-ack-times HOLD-OFF: 29-45k cycles after the acknowledge on the 9001, as the program), never a second response.
 *
 * WHAT IT DOES. Interrupts off, the CD's flags polled, Timer 2 at the system clock unwrapped in software, every wait bounded
 * (CLAUDE.md console rule 1). Each round, in a rotating order:
 *   I500 / I300  Init; its INT3 left unacknowledged 500 / 300 ms; then acknowledged as nugget does (the cause bits written, one
 *                response byte read) and the INT2 timed from there.
 *   I0           Init, its INT3 acknowledged at once; the INT2 timed from the INT3 (Init's own completion, as nugget's cdlInit).
 *   G50 / G0     GetID, its INT3 held 50 ms / acknowledged at once.
 *   P20 / P0     Pause with the drive paused (after a SeekL), its INT3 held 20 ms / acknowledged at once.
 * 6 rounds. Needs a data disc (any game).
 *
 * READ IT LIKE THIS. "<row>: <cycles> ..." per round - for a held row the cycles from the acknowledge to the second interrupt, for an
 * at-once row from the INT3 to it; a value is followed by "e" when the interrupt was not INT2 and by "*" when the flag read anything
 * but 3 during the hold. Cycles at 33,868,800 a second (350 us = 11,854). No assertions - compare against your emulator.
 *
 * MEASURED, SCPH-7001 x3 (2026-12-16; experiments/cd7/cd-ackq.tar.gz), against v0.377.476 at refresh phases 0 / 64 / 128 / 192
 * (median, range, rows over nugget's 1,000 us): I500 + I300 console 20-23k [6.0-80.6k] 6 / 36, the drive program (SC430934) 46k
 * [8.0-85.2k] 28 / 48, the planner 9-24k [8.2-27.8k] 0 / 48; G50 console 30k, program 39k, planner 41k; P20 console 35k, program
 * 24k, planner 50k; I0 per round, the same to ~2% on the console's three runs, the program 0.25-1.6M longer in every round (1.12-4.02M
 * against 0.68-3.10M) - an Init 30 ms after one whose INT2 was held. G0 / P0 agree on all three (~20.0k, ~8.0k).
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-ackq --disc --ntsc --frames=20000 --quiet=3000` (or `node tools/hwrunner.js cd-ackq --emu --disc`).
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
static void param(uint8_t v) { idx(0); *CD2 = v; }
static void command(uint8_t c) { idx(0); *CD1 = c; }
static uint8_t resp() { idx(1); return *CD1; }
static bool hasResp() { return (*CD0 & 0x20) != 0; }
static void drain() { for (int n = 0; n < 32 && hasResp(); n++) resp(); }
static uint8_t bcd(uint32_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void idle(uint32_t cycles) { const uint32_t t0 = now(); while (now() - t0 < cycles) {} }

/* The first interrupt flag, NOT acknowledged; 0 on the time limit. An old board's flag can read 1 before 3, or 4 before 5 (psx-spx
 * "Unstable IRQ Flag polling"): such a first read is read again (console rule 1). */
static uint8_t waitFlag(uint32_t limit, uint32_t* at) {
    const uint32_t t0 = now();
    for (;;) {
        const uint32_t t = now();
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) { const uint8_t f2 = irqFlag(); if (f2) f = f2; }
        if (f) { *at = t; return f; }
        if (t - t0 > limit) { *at = t; return 0; }
    }
}
/* nugget's ackCDRomCause and the one response read after it (cester-hw.c). */
static void ackNugget() {
    idx(1); const uint8_t c = *CD3;
    if (c & 7) { idx(1); *CD3 = 7; }
    if (c & 0x18) { idx(1); *CD3 = c & 0x18; }
    idx(1); (void)*CD1;
}
static void takeAny(uint32_t limit) { uint32_t t; waitFlag(limit, &t); drain(); ackAll(); }
static void seekl(uint32_t lba) {
    const uint32_t a = lba + 150;
    ackAll(); drain(); param(bcd(a / 4500)); param(bcd((a / 75) % 60)); param(bcd(a % 75)); command(0x02); takeAny(MS(3000));
    ackAll(); command(0x15); takeAny(MS(3000));
    for (int i = 0; i < 4; i++) { uint32_t t; const uint8_t f = waitFlag(MS(5000), &t); drain(); ackAll(); if (f != 1) break; }
    idle(MS(20));
}

struct Row { uint32_t v; uint8_t flag, odd; };
#define NR 6
#define NK 7
static const char* const NAME[NK] = { "I500", "I300", "I0", "G50", "G0", "P20", "P0" };
static const uint8_t CMD[NK] = { 0x0A, 0x0A, 0x0A, 0x1A, 0x1A, 0x09, 0x09 };
static const uint16_t HOLD[NK] = { 500, 300, 0, 50, 0, 20, 0 };
static Row rows[NK][NR];

static void one(int k, Row& r) {
    r.v = 0; r.flag = 0; r.odd = 0;
    if (CMD[k] == 0x09) seekl(16);
    ackAll(); drain();
    uint32_t t3;
    command(CMD[k]);
    const uint8_t f3 = waitFlag(MS(3000), &t3);
    if (f3 != 3) { r.flag = 0x80 | f3; drain(); ackAll(); idle(MS(200)); return; }
    uint32_t t0 = t3;
    if (HOLD[k]) {
        const uint32_t h0 = now();
        while (now() - h0 < MS(HOLD[k])) { if (irqFlag() != 3) r.odd = 1; }
        ackNugget();
        t0 = now();
    } else {
        drain(); ackAll();
    }
    uint32_t t2;
    const uint8_t f2 = waitFlag(MS(3000), &t2);
    r.flag = f2; r.v = t2 - t0;
    drain(); ackAll();
    idle(MS(30));
}

int main() {
    printf("\ncdrom/cd-ackq\n");
    printf("A second response behind an unacknowledged INT3: cycles from the acknowledge (held rows) or the INT3 (at-once rows). Needs a disc.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    idx(1); *CD2 = 0; ackAll(); drain();
    ackAll(); command(0x0A); takeAny(MS(3000)); takeAny(MS(3000)); idle(MS(200));
    for (int r = 0; r < NR; r++)
        for (int j = 0; j < NK; j++) {
            const int k = (j + 3 * r) % NK;
            one(k, rows[k][r]);
        }
    for (int k = 0; k < NK; k++) {
        printf("%-5s:", NAME[k]);
        for (int r = 0; r < NR; r++) {
            const Row& o = rows[k][r];
            if (o.flag & 0x80) { printf(" no-INT3(%u)", (unsigned)(o.flag & 7)); continue; }
            if (!o.flag) { printf(" TIMEOUT"); continue; }
            printf(" %u%s%s", (unsigned)o.v, o.flag != 2 ? "e" : "", o.odd ? "*" : "");
        }
        printf("\n");
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nDone.\n");
    return 0;
}
