/*
 * cpu/io-late1 - two rules found in poll loops on Timer 2, asked elsewhere: a store to a timer's target, and a late read's cycle across a branch.
 * (2026-12-23, the clock-map session, AngryEmpath's project.) A HELD-OUT test: neither rule was fitted to it.
 *
 * WHY. hwtests/io-stpoll and -stpoll2 (SCPH-1001 = 7001 = 7501) gave two rules. TGH: a store to Timer 2's TARGET does not stop its counter, as one to its count
 * or mode does for 3 cycles. LPB: an on-die read right behind an on-die store comes a cycle late; the next data load pays it, less a cycle a place from the 5th
 * on, and a loop's branch back moves that edge by one. This asks the first of all three timers, and the second of straight-line code.
 *
 * WHAT IT DOES. Warm, interrupts off, the timers at the system clock, free-running.
 *   T n W w: timer n read; 6 no-ops; the store W; G no-ops; timer n read, G 0 1 2 3 4 6.  W non: a no-op;  own: its target, the same value;  oth: its target, another
 *     value (both reads' difference);  cnt: its count, 100h (the read less 100h);  mod: its mode, 0 (the read)
 *   S s B b A a: a2 = Timer 2; 6 no-ops; the store S; lhu Timer 2; A no-ops; B; N no-ops; a3 = Timer 2: a3 - a2 for N 0 1 2 3 4 5.  S non: a no-op;  dma: DMA0 MADR, its own value
 *     B non: two no-ops;  bnt: a branch not taken;  bnx: one taken to the instruction behind its slot;  bsk: one taken over an instruction;  jsk: a jump over one
 *   min..max over 12 warm runs. No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. T: own and oth as non, cnt and mod lower: the target does not stop the counter. S dma less S non, same B A N: 1 where the late cycle is still paid,
 * 0 where it was given back; bsk / jsk against non says whether a taken branch moves the edge, bnx whether that is the branch or the address.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-late1`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t v);
enum { SW = 0x2B, SH = 0x29, LW = 0x23, LHU = 0x25, A0 = 4, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }

static int head(int tm) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(LW, T9, T1, 0x1080);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A2, 0x1100 + 16 * tm);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    return n;
}
static void tail(int n, int tm, int raw) {   // raw: the last read itself
    code[n++] = I(LHU, T9, A3, 0x1100 + 16 * tm); code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = raw ? (((uint32_t)A3 << 21) | ((uint32_t)V0 << 11) | 0x25) : (((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23);
    code[n++] = 0;
}
static void genT(int tm, int w, int g) {
    int n = head(tm);
    code[n++] = w == 0 ? 0 : I(SH, T9, A0, 0x1100 + 16 * tm + (w == 3 ? 0 : w == 4 ? 4 : 8));
    for (int i = 0; i < g; i++) code[n++] = 0;
    tail(n, tm, w >= 3);
}
static void genS(int s, int b, int a, int k) {
    int n = head(2);
    code[n++] = s ? I(SW, T9, T1, 0x1080) : 0;
    code[n++] = I(LHU, T9, T0, 0x1120);
    for (int i = 0; i < a; i++) code[n++] = 0;
    if (b == 0) { code[n++] = 0; code[n++] = 0; }
    if (b == 1) { code[n++] = I(0x05, 0, 0, 2); code[n++] = 0; }          // bne zero, zero
    if (b == 2) { code[n++] = I(0x04, 0, 0, 1); code[n++] = 0; }          // beq zero, zero to the next
    if (b == 3) { code[n++] = I(0x04, 0, 0, 2); code[n++] = 0; code[n++] = 0; }
    if (b == 4) { code[n] = 0x08000000u | ((((uint32_t)&code[n + 3]) >> 2) & 0x03FFFFFFu); n++; code[n++] = 0; code[n++] = 0; }
    for (int i = 0; i < k; i++) code[n++] = 0;
    tail(n, 2, 0);
}

#define RUNS 12
static const int GV[6] = { 0, 1, 2, 3, 4, 6 };
static const char* const WN[5] = { "non", "own", "oth", "cnt", "mod" };
static const char* const BN[5] = { "non", "bnt", "bnx", "bsk", "jsk" };
static uint16_t tl[3][5][6], th[3][5][6], sl[2][5][4][6], sh[2][5][4][6];
#define TREG(n, o) (*(volatile uint16_t*)(0x1F801100u + 16u * (n) + (o)))

static void row(const uint16_t* l, const uint16_t* h) { for (int g = 0; g < 6; g++) { if (l[g] == h[g]) printf(" %d", l[g]); else printf(" %d..%d", l[g], h[g]); } printf("\n"); }

int main() {
    printf("\ncpu/io-late1\n");
    printf("T: a timer read, a store to it, G 0 1 2 3 4 6 no-ops, the timer read. S: a late Timer 2 read, A no-ops, a branch B, N 0 1 2 3 4 5 no-ops, Timer 2.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT0 = initTimer(0, 0), prevT1 = initTimer(1, 0), prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int t = 0; t < 3; t++) for (int w = 0; w < 5; w++) for (int g = 0; g < 6; g++) {
        const uint16_t tgt = TREG(t, 8); genT(t, w, GV[g]); ip_flush();
        const uint32_t v = w == 2 ? 0xFFF0u : w == 3 ? 0x100u : w == 4 ? 0u : tgt; uint16_t a = 0xFFFF, b = 0;
        for (int i = 0; i <= RUNS; i++) {
            TREG(t, 0) = 0x1000; for (volatile int d = 0; d < 4; d++) { }
            uint16_t r = (uint16_t)((Fn)code)(v); if (w == 3) r -= 0x100; TREG(t, 8) = tgt;
            if (i) { if (r < a) a = r; if (r > b) b = r; }
        }
        tl[t][w][g] = a; th[t][w][g] = b;
    }
    for (int s = 0; s < 2; s++) for (int b = 0; b < 5; b++) for (int a = 0; a < 4; a++) for (int k = 0; k < 6; k++) {
        genS(s, b, a, k); ip_flush(); uint16_t x = 0xFFFF, y = 0;
        for (int i = 0; i <= RUNS; i++) { const uint16_t r = (uint16_t)((Fn)code)(0); if (i) { if (r < x) x = r; if (r > y) y = r; } }
        sl[s][b][a][k] = x; sh[s][b][a][k] = y;
    }
    ExitCriticalSection();
    restoreTimer(0, prevT0); restoreTimer(1, prevT1); restoreTimer(2, prevT2);
    for (int t = 0; t < 3; t++) for (int w = 0; w < 5; w++) { printf("  T %d W %s ", t, WN[w]); row(tl[t][w], th[t][w]); }
    for (int s = 0; s < 2; s++) for (int b = 0; b < 5; b++) for (int a = 0; a < 4; a++) { printf("  S %s B %s A %d ", s ? "dma" : "non", BN[b], a); row(sl[s][b][a], sh[s][b][a]); }
    printf("\ncpu/io-late1: Done.\n");
    for (;;) VSync(0);
}
