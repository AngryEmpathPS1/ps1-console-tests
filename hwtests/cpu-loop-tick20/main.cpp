/*
 * cpu/cpu-loop-tick20 - WHERE IN A LOOP ONE DRAM REFRESH COSTS WHAT: cpu-loop-tick19's loops timed at 128 starts three cycles
 * apart, in order (2026-11-15)
 *
 * WHY. hwtests/cpu-loop-tick19 on four consoles (the same bytes): over eight turns a refresh costs `sw A+4; lw A+8` 2 cycles in
 * 52 of 256 runs and nothing in ~0 of those that held one, where v0.377.354 reads 2 in 7 and nothing in ~45 - this core has
 * places in a store-and-load loop where a refresh is free, the consoles have none, and a long run settles into the free place
 * (cpu-loop-tick8's sw; sh; lw 16.04 cycles a turn here, 16.38 on the consoles). A histogram does not say which place.
 *
 * WHAT IT DOES. As cpu-loop-tick19 (eight turns between two Timer 2 reads, interrupts off), each loop run 128 times with a
 * delay loop of r turns of three cycles before it, r = 0 .. 127 in order: 384 cycles of start, a refresh period and a half.
 * Printed: the least time, then each run's time less it as one character (0-9, then a-z for 10-35), in order of r. The
 * refresh moves three cycles earlier in the run with each r; a row is the refresh's cost by its place.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js cpu-loop-tick20 --emu`.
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
    printf("\ncpu/cpu-loop-tick20\n");
    printf("Each loop's eight turns at 128 starts three cycles apart: the least time, then each start's time less it. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    struct V { const char* name; void (*f)(uint32_t, volatile uint32_t*, uint32_t); };
    static const V vs[] = {
        { "CTRL", ctrl }, { "LW", lw }, { "SW", sw }, { "SWSH", swsh }, { "SW-L", swL }, { "SH-L", shL }, { "SWSH-L", swshL },
        { "SWSH-N-L", swshNL }, { "SWSH-T-L", swshTL }, { "SW-T-L", swTL }, { "INL-NOT2", inlNoT2 },
    };
    enum { NV = sizeof(vs) / sizeof(vs[0]), REP = 128 };
    static uint16_t t[NV][REP];
    for (int i = 0; i < NV; i++) {
        timeIt(vs[i].f, 8); timeIt(vs[i].f, 8);   /* the code warm */
        for (int r = 0; r < REP; r++) { wait3((uint32_t)r); t[i][r] = (uint16_t)timeIt(vs[i].f, 8); }
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < NV; i++) {
        uint16_t lo = 0xFFFFu; for (int r = 0; r < REP; r++) if (t[i][r] < lo) lo = t[i][r];
        printf("  %-9s %3u ", vs[i].name, (unsigned)lo);
        for (int r = 0; r < REP; r++) { const unsigned d = (unsigned)(t[i][r] - lo); printf("%c", d < 10 ? (char)('0' + d) : d < 36 ? (char)('a' + d - 10) : '?'); }
        printf("\n");
    }
    printf("\ncpu/cpu-loop-tick20: Done.\n");
    for (;;) VSync(0);
}
