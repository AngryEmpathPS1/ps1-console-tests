/*
 * cpu/io-late2 - why does a poll loop of 5 instructions keep a late read's cycle when the same distance in straight-line code gives it back?
 * (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. An on-die read right behind an on-die store comes a cycle late; the next data load pays it, less a cycle a place from the 5th on. hwtests/io-stpoll2: a loop
 * of 5 keeps the cycle going round and gives it back falling out. hwtests/io-late1: a taken branch over an instruction does not keep it. What is left of a
 * loop: its next read loads the SAME register, its branch goes BACK, and it hangs on a register computed right before it.
 *
 * WHAT IT DOES. Warm, interrupts off, Timer 2 at the system clock: a2 = Timer 2; 6 no-ops; the store S; lhu Timer 2 into t0; Q instructions; the second lhu Timer 2.
 *   S non: a no-op;  dma: DMA0 MADR, its own value
 *   P str: straight on;  fwd: a taken branch over an instruction;  bak: a taken branch back to a second read;  lop: back to the first read itself, two passes
 *   R same: the second read loads t0 too;  dif: a3.  C 0: beq zero, zero;  1: addiu a0 then bnez a0 (str: the addiu alone)
 *   S s P p R r C c: the second read less a2, for Q 3 4 5 6 7 instructions between the reads, min..max over 12 warm runs
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. S dma less S non, same P R C Q: 1 the cycle is still paid, 0 given back. The first of R, P, C that keeps it at Q 4 is what a loop has.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-late2`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t n);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, A0 = 4, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int ret(int n, int r) { code[n++] = 0; code[n++] = 0; code[n++] = 0x03E00008u; code[n++] = ((uint32_t)r << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23; return n; }

static void gen(int s, int p, int same, int c, int q) {
    int n = 0; const int r = same ? T0 : A3;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(LW, T9, T1, 0x1080);
    int back = 0; code[n++] = I(0x04, 0, 0, 8); code[n++] = 0;      // over the block a bak branch goes to
    back = n; code[n++] = I(LHU, T9, r, 0x1120); n = ret(n, r); code[n++] = 0; code[n++] = 0;
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A2, 0x1120);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = s ? I(SW, T9, T1, 0x1080) : 0;
    const int top = n; code[n++] = I(LHU, T9, T0, 0x1120);
    for (int i = 0; i < q - 3; i++) code[n++] = 0;
    code[n++] = c ? I(0x09, A0, A0, -1) : 0;
    const int to = p == 1 ? n + 3 : p == 2 ? back : top;
    if (p == 0) code[n++] = 0; else { code[n] = c ? I(0x05, A0, 0, to - (n + 1)) : I(0x04, 0, 0, to - (n + 1)); n++; }
    code[n++] = 0;
    if (p == 1) code[n++] = 0;
    if (p == 3) { ret(n, T0); return; }
    code[n++] = I(LHU, T9, r, 0x1120); ret(n, r);
}

#define RUNS 12
static const char* const PN[4] = { "str", "fwd", "bak", "lop" };
static uint16_t lo[2][4][2][2][5], hi[2][4][2][2][5];
static int skip(int p, int same, int c) { return p == 3 && (!same || !c); }

int main() {
    printf("\ncpu/io-late2\n");
    printf("A late Timer 2 read, Q 3 4 5 6 7 instructions by the path P, a second one into the same register or another.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int s = 0; s < 2; s++) for (int p = 0; p < 4; p++) for (int r = 0; r < 2; r++) for (int c = 0; c < 2; c++) for (int q = 0; q < 5; q++) {
        if (skip(p, r, c)) continue;
        gen(s, p, r, c, q + 3); ip_flush(); uint16_t x = 0xFFFF, y = 0;
        for (int i = 0; i <= RUNS; i++) { const uint16_t t = (uint16_t)((Fn)code)(2); if (i) { if (t < x) x = t; if (t > y) y = t; } }
        lo[s][p][r][c][q] = x; hi[s][p][r][c][q] = y;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int s = 0; s < 2; s++) for (int p = 0; p < 4; p++) for (int r = 0; r < 2; r++) for (int c = 0; c < 2; c++) {
        if (skip(p, r, c)) continue;
        printf("  S %s P %s R %s C %d ", s ? "dma" : "non", PN[p], r ? "same" : "dif ", c);
        for (int q = 0; q < 5; q++) { const int a = lo[s][p][r][c][q], z = hi[s][p][r][c][q]; if (a == z) printf(" %d", a); else printf(" %d..%d", a, z); }
        printf("\n");
    }
    printf("\ncpu/io-late2: Done.\n");
    for (;;) VSync(0);
}
