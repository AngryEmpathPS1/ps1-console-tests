/*
 * cpu/cpu-loop-tick19 - WHAT ONE DRAM REFRESH COSTS A LOOP, by the loop's stores and loads: eight turns timed 256 times at
 * swept starts, the times' histogram (2026-11-15)
 * (Named cpu-loop-tick19 until 2026-12-25, and it still prints that: nine days later another test took the name, now hwtests/cpu-loop-tick19. The logs of 2026-11-15 are this one's.)
 *
 * WHY. tools/cpulooptest.js on v0.377.354: `sw A+4; sh A; lw A+8` (cpu-loop-tick8's SWSH-L) reads 16.38 cycles a turn on the
 * consoles and 16.04 here; with a Timer 2 read ahead of the load 17.48 / 17.10; `sw; lhu T2; lw` 15.23 / 15.10; `sw; sh; lhu A;
 * lw A+4` 22.43 / 22.29. A thousand turns' average cannot say whether every turn is a third of a cycle longer or the turn a
 * refresh falls in is five or six - and at 16 cycles a turn a refresh comes every sixteenth, so 0.34 a turn is 5.4 cycles a
 * refresh. cpu-loop-tick11 takes the least of eight runs, which leaves the refresh out by design.
 *
 * WHAT IT DOES. Interrupts off. Each loop runs EIGHT turns (96 .. 180 cycles: under one refresh period, so a run holds one
 * refresh or none) between two Timer 2 reads, 256 times, a delay loop of (r x 5) mod 128 turns of three cycles before each
 * so the refresh falls everywhere in it. Printed: the times that occurred and how often (time:count), least first. The least
 * is the eight turns bare; the others are one refresh, by where it fell. Loops (A a RAM word, T2 Timer 2; each ends
 * `addiu; bnez; nop`):
 *   CTRL      (nothing)                    LW        lw A+8                       SW        sw A+4
 *   SWSH      sw A+4; sh A                 SW-L      sw A+4; lw A+8               SH-L      sh A; lw A+8
 *   SWSH-L    sw A+4; sh A; lw A+8         SWSW-L    sw A+4; sw A; lw A+8         SWSH-L4   sw A+4; sh A; lw A+4
 *   SWSH-N-L  sw A+4; sh A; nop; lw A+8    SWSH-T-L  sw A+4; sh A; lhu T2; lw A+8 SW-T-L    sw A+4; lhu T2; lw A+8
 *   INL-NOT2  sw A+4; sh A; lhu A; lw A+4  SWSH-LF   sw A+4; sh A; lw A+4000h (another DRAM page)
 * No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js cpu-loop-tick19 --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u

static volatile uint32_t ramClk[0x1810] __attribute__((aligned(16)));

#define LOOP(name, body) static void name(uint32_t io, volatile uint32_t* p, uint32_t n) { \
    asm volatile(".set push\n.set noreorder\n1:\n" body "\n  addiu %0, %0, -1\n  bnez %0, 1b\n  nop\n.set pop\n" \
        : "+r"(n) : "r"(io), "r"(p) : "v0", "v1", "a0", "a1", "a2", "a3", "t0", "ra", "memory"); }

LOOP(ctrl, "")
LOOP(lw, "  lw $a1, 8(%2)\n")
LOOP(sw, "  sw $v0, 4(%2)\n")
LOOP(swsh, "  sw $v0, 4(%2)\n  sh $v0, 0(%2)\n")
LOOP(swL, "  sw $v0, 4(%2)\n  lw $a1, 8(%2)\n")
LOOP(shL, "  sh $v0, 0(%2)\n  lw $a1, 8(%2)\n")
LOOP(swshL, "  sw $v0, 4(%2)\n  sh $v0, 0(%2)\n  lw $a1, 8(%2)\n")
LOOP(swswL, "  sw $v0, 4(%2)\n  sw $v0, 0(%2)\n  lw $a1, 8(%2)\n")
LOOP(swshL4, "  sw $v0, 4(%2)\n  sh $v0, 0(%2)\n  lw $a1, 4(%2)\n")
LOOP(swshNL, "  sw $v0, 4(%2)\n  sh $v0, 0(%2)\n  nop\n  lw $a1, 8(%2)\n")
LOOP(swshTL, "  sw $v0, 4(%2)\n  sh $v0, 0(%2)\n  lhu $v1, 0(%1)\n  lw $a1, 8(%2)\n")
LOOP(swTL, "  sw $v0, 4(%2)\n  lhu $v1, 0(%1)\n  lw $a1, 8(%2)\n")
LOOP(inlNoT2, "  sw $v0, 4(%2)\n  sh $v0, 0(%2)\n  lhu $v1, 0(%2)\n  lw $a1, 4(%2)\n")
LOOP(swshLF, "  sw $v0, 4(%2)\n  sh $v0, 0(%2)\n  lw $a1, 0x4000(%2)\n")

static void __attribute__((noinline)) wait3(uint32_t n) {
    asm volatile(".set push\n.set noreorder\n  beqz %0, 2f\n  nop\n1:\n  addiu %0, %0, -1\n  bnez %0, 1b\n  nop\n2:\n.set pop\n" : "+r"(n) : : "memory");
}
static uint32_t timeIt(void (*f)(uint32_t, volatile uint32_t*, uint32_t), uint32_t n) {
    const uint16_t a = read16(T2_COUNT);
    f(T2_COUNT, ramClk, n);
    const uint16_t b = read16(T2_COUNT);
    return (uint16_t)(b - a);
}

int main() {
    printf("\ncpu/cpu-loop-tick19\n");
    printf("Each loop's eight turns timed 256 times at swept starts: the times that occurred and how often. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    struct V { const char* name; void (*f)(uint32_t, volatile uint32_t*, uint32_t); };
    static const V vs[] = {
        { "CTRL", ctrl }, { "LW", lw }, { "SW", sw }, { "SWSH", swsh }, { "SW-L", swL }, { "SH-L", shL }, { "SWSH-L", swshL },
        { "SWSW-L", swswL }, { "SWSH-L4", swshL4 }, { "SWSH-N-L", swshNL }, { "SWSH-T-L", swshTL }, { "SW-T-L", swTL },
        { "INL-NOT2", inlNoT2 }, { "SWSH-LF", swshLF },
    };
    enum { NV = sizeof(vs) / sizeof(vs[0]), REP = 256 };
    static uint16_t t[NV][REP];
    for (int i = 0; i < NV; i++) {
        timeIt(vs[i].f, 8); timeIt(vs[i].f, 8);   /* the code warm */
        for (int r = 0; r < REP; r++) { wait3((uint32_t)(r * 5) & 127u); t[i][r] = (uint16_t)timeIt(vs[i].f, 8); }
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("  loop       time:count ...\n");
    for (int i = 0; i < NV; i++) {
        printf("  %-9s", vs[i].name);
        uint16_t done = 0;
        for (;;) {
            uint32_t v = 0xFFFFu; for (int r = 0; r < REP; r++) if (t[i][r] > done && t[i][r] < v) v = t[i][r];
            if (v == 0xFFFFu) break;
            int c = 0; for (int r = 0; r < REP; r++) if (t[i][r] == v) c++;
            printf(" %u:%d", (unsigned)v, c);
            done = (uint16_t)v;
        }
        printf("\n");
    }
    printf("\ncpu/cpu-loop-tick19: Done.\n");
    for (;;) VSync(0);
}
