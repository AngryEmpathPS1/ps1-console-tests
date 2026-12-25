/*
 * cpu/warm-raloop - a return address stored in a branch's delay slot, loaded back at once and jumped to (2026-12-23, the cold-io session, AngryEmpath's project.)
 *
 * WHY. The BIOS boot's busiest cached loop: two byte loads, a compare, a taken branch with sw ra in its slot, lw ra from the same address, jr ra. It runs 251,331 times in the boot's first 600 frames; src says 36 cycles, the timing model (experiments/clockmap/fable/sim3.js) 35,
 * and no console log here holds that shape.
 *
 * WHAT IT DOES. The loop's kinds of instruction in its order, at its places in the lines, in our own code. Built in RAM, run cached (the second run on), interrupts off, Timer 2 at the system clock; a2 = Timer 2, 8 to 11 no-ops, the loop once, G no-ops, a3 = Timer 2.
 *   all: as it stands          st -: a no-op for the store      st w / b / p: the store to the next word / another 64-byte block / another 1 KB page
 *   ld -: no-ops for the two byte loads     jr -: a branch for the jr      ra r / ra n: the load goes to a register the next instruction reads / nobody reads       d1 d2 d3: 1 2 3 more no-ops between the store and the load
 *   L <variant>  <G 0 1 2 3>      a3 - a2: the most common of 160 cached runs, each started at another place against the DRAM refresh / the least
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js warm-raloop`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void rl_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global rl_flush\nrl_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[96] __attribute__((aligned(64)));
static uint32_t data[2048] __attribute__((aligned(1024)));   /* pages of 1 KB: the bytes in 0 and 1, the return address in 2, the other page 3 */
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, LBU = 0x24, AT = 1, V0 = 2, A2 = 6, A3 = 7, T3 = 11, T4 = 12, T5 = 13, T7 = 15, T8 = 24, T9 = 25, RA = 31 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static void nops(int k) { while (k--) w(0); }
static const char* const VN[12] = { "all ", "st -", "st w", "st b", "st p", "ld -", "jr -", "ra r", "d1  ", "d2  ", "d3  ", "ra n" };

int main() {
    printf("\ncpu/warm-raloop\n");
    printf("sw ra in a branch's slot, lw ra, jr ra, cached: cycles, G 0 1 2 3, the most common of 160 runs / the least. No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int i = 0; i < 2048; i++) data[i] = 0;
    for (int v = 0; v < 12; v++) {
        printf("  L %s ", VN[v]);
        for (int g = 0; g < 4; g++) {
            const uint32_t c = (uint32_t)data; const int d = v >= 8 && v < 11 ? v - 7 : 0, st = v == 2 ? 0x844 : v == 3 ? 0x880 : v == 4 ? 0xC40 : 0x840;
            n = 0; w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF)); w(R(RA, 0, T7, 0x21));
            const uint32_t to = (uint32_t)(code + 57); w(I(0x0F, 0, RA, to >> 16)); w(I(0x0D, RA, RA, to & 0xFFFF)); w(I(SW, T8, RA, 0x840)); w(0);
            nops(16);   /* the store is long done before the clock is read */
            nops(4); w(I(LHU, T9, A2, 0x1120)); nops(9);                                                            /* 28: the clock; the loop starts at word 38, place 2 of its line */
            w(v == 5 ? 0 : I(LBU, T8, T5, 0x40)); w(v == 5 ? 0 : I(LBU, T8, T4, 0x440)); w(I(9, T3, T3, 0)); w(R(T4, T5, AT, 0x2A)); w(I(4, AT, 0, 3)); w(v == 1 ? 0 : I(SW, T8, RA, st));   /* 38..43 */
            nops(2);                                                                                                  /* 44 45, not run */
            nops(1 + d); w(I(LW, T8, v == 7 || v == 11 ? T3 : RA, 0x840)); w(v == 11 ? I(9, T4, T4, 0) : I(9, T3, T3, 0)); if (v == 6) w(I(4, 0, 0, 57 - n - 1)); else w(R(RA, 0, 0, 8)); w(0);   /* 46.. the target, place 2; the load at place 3 */
            nops(57 - n); w(I(4, 0, 0, 2)); w(0); w(0); w(0); nops(g); w(I(LHU, T9, A3, 0x1120)); w(0); w(0);   /* 57, place 1: the way back; its branch goes to 60, place 0 */
            w(R(T7, 0, 0, 8)); w(R(A3, A2, V0, 0x23)); w(0);
            rl_flush(); const Fn f = (Fn)code; f();
            static uint16_t got[160]; int top = 0, tn = 0; uint16_t a = 0xFFFF;
            for (int i = 0; i < 160; i++) { for (volatile int z = 0; z < (i & 31); z++) {} const uint16_t x = got[i] = (uint16_t)f(); if (x < a) a = x; }
            for (int i = 0; i < 160; i++) { int k = 0; for (int q = 0; q < 160; q++) k += got[q] == got[i]; if (k > tn || (k == tn && got[i] < got[top])) { tn = k; top = i; } }
            printf(" %d/%d", got[top], a);
        }
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/warm-raloop: Done.\n");
    for (;;) VSync(0);
}
