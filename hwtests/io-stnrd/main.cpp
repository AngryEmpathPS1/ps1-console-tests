/*
 * cpu/io-stnrd - an on-die read right behind K on-die stores: what does it wait, and who pays? (2026-12-23, the clock-map session, AngryEmpath's
 * project.)
 *
 * WHY. The SCPH-7001 scoreboard's bus cases (console-fuzzer rounds r3 / r4) end one operation with one or two stores that put delay registers
 * back and start the next with a load of one. By the prefix ladder, warm: behind ONE store this core is exact (260 of 270 steps), behind TWO it is
 * one cycle fast (141 of 142). experiments/clockmap/busreg/seam.js.
 *
 * WHAT IT DOES. Each block is built in RAM and run warm (the second run on), interrupts off, Timer 2 at the system clock: a2 = Timer 2; 6 no-ops;
 * K stores back to back; the load R; G no-ops; a3 = Timer 2. Every store puts back the value its register holds.
 *   S  mem: CD_DELAY 1F801018h;  dma: DMA0 MADR 1080h;  tim: Timer 1's target 1118h;  mix: mem, dma by turns
 *   R  mem: lw COM_DELAY 1020h;  dma: lw DMA1 MADR 1090h;  ist: lw I_STAT 1070h;  non: a no-op
 *   S s R r  k0 <G 0 1 2 3> ... k4 <G 0 1 2 3>      a3 - a2, min..max over 12 warm runs
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. R less non at the same K and G is what the load costs behind K stores; a cost that G takes away is paid by what follows.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-stnrd`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, T0 = 8, T1 = 9, T2 = 10, T3 = 11, A2 = 6, A3 = 7, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }

/* store kinds: the register's offset and the CPU register that holds its value (loaded in the head) */
static void gen(int s, int r, int k, int g) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80);
    code[n++] = I(LW, T9, T0, 0x1018); code[n++] = I(LW, T9, T1, 0x1080); code[n++] = I(LHU, T9, T2, 0x1118);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A2, 0x1120);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    for (int i = 0; i < k; i++) {
        const int q = s == 3 ? (i & 1) : s;
        code[n++] = q == 0 ? I(SW, T9, T0, 0x1018) : q == 1 ? I(SW, T9, T1, 0x1080) : I(SW, T9, T2, 0x1118);
    }
    code[n++] = r == 0 ? I(LW, T9, T3, 0x1020) : r == 1 ? I(LW, T9, T3, 0x1090) : r == 2 ? I(LW, T9, T3, 0x1070) : 0;
    for (int i = 0; i < g; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23;   /* jr ra; subu v0, a3, a2 */
    code[n++] = 0;
}

static const char* const SN[4] = { "mem", "dma", "tim", "mix" };
static const char* const RN[4] = { "mem", "dma", "ist", "non" };
#define RUNS 12
static uint16_t lo[4][4][5][4], hi[4][4][5][4];

int main() {
    printf("\ncpu/io-stnrd\n");
    printf("K on-die stores S back to back, the load R, G no-ops, Timer 2: cycles, K 0..4, G 0 1 2 3, min..max over %d warm runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int s = 0; s < 4; s++) for (int r = 0; r < 4; r++) for (int k = 0; k < 5; k++) for (int g = 0; g < 4; g++) {
        gen(s, r, k, g); ip_flush();
        const Fn f = (Fn)code; f();
        uint16_t a = 0xFFFF, b = 0;
        for (int i = 0; i < RUNS; i++) { const uint16_t d = (uint16_t)f(); if (d < a) a = d; if (d > b) b = d; }
        lo[s][r][k][g] = a; hi[s][r][k][g] = b;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int s = 0; s < 4; s++) for (int r = 0; r < 4; r++) {
        printf("  S %s R %s", SN[s], RN[r]);
        for (int k = 0; k < 5; k++) {
            printf("  k%d", k);
            for (int g = 0; g < 4; g++) { if (lo[s][r][k][g] == hi[s][r][k][g]) printf(" %d", lo[s][r][k][g]); else printf(" %d..%d", lo[s][r][k][g], hi[s][r][k][g]); }
        }
        printf("\n");
    }
    printf("\ncpu/io-stnrd: Done.\n");
    for (;;) VSync(0);
}
