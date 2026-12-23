/*
 * cpu/io-stnrd2 - on-die stores behind a RAM load, and RAM accesses behind on-die stores: what does the next load wait? (2026-12-23, the clock-map
 * session, AngryEmpath's project.)
 *
 * WHY. hwtests/io-stnrd has 6 no-ops in front of its stores. Three warm fuzz cases that a rule made from it moved off the consoles (14900-29,
 * 14900-47, 10502-34; experiments/clockmap/busreg/caselad.js) have a RAM load there, or RAM accesses between the stores and the next load.
 *
 * WHAT IT DOES. Each block is built in RAM and run warm (the second run on), interrupts off, Timer 2 at the system clock: a2 = Timer 2; 6 no-ops;
 * the sequence; the load R; G no-ops; a3 = Timer 2. Every store puts back the value its register holds.
 *   A  P p Q q S s R r   a RAM load (P 0: never read, 1: its value used by the next instruction but one), q no-ops, K stores S, R
 *   B  X x R r           K stores to CD_DELAY 1018h, then x: L a RAM load, W a RAM store, LW, WL, WW, - nothing; then R
 *   C  N n S s R r       n loads of COM_DELAY 1020h back to back, K stores S, R
 *   S  mem: 1F801018h;  tim: Timer 1's target 1118h      R  ist: lw I_STAT 1070h;  mem: lw COM_DELAY 1020h;  non: a no-op
 *   each row: k1 <G 0 1> ... k4 <G 0 1> (B from k0)      a3 - a2, min..max over 12 warm runs; a RAM access can meet a refresh: read the min
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-stnrd2`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
static uint32_t cell[4] __attribute__((aligned(16)));
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, T0 = 8, T2 = 10, T3 = 11, T4 = 12, T5 = 13, A2 = 6, A3 = 7, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static void head(void) {
    const uint32_t c = (uint32_t)cell;
    n = 0; w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF));
    w(I(LW, T9, T0, 0x1018)); w(I(LHU, T9, T2, 0x1118));
    for (int i = 0; i < 6; i++) w(0);
    w(I(LHU, T9, A2, 0x1120));
    for (int i = 0; i < 6; i++) w(0);
}
static void stores(int s, int k) { for (int i = 0; i < k; i++) w(s ? I(SW, T9, T2, 0x1118) : I(SW, T9, T0, 0x1018)); }
static void tail(int r, int g) {
    w(r == 0 ? I(LW, T9, T3, 0x1070) : r == 1 ? I(LW, T9, T3, 0x1020) : 0);
    for (int i = 0; i < g; i++) w(0);
    w(I(LHU, T9, A3, 0x1120)); w(0); w(0);
    w(0x03E00008u); w(((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23); w(0);
}
static void run(int k) {
    ip_flush(); const Fn f = (Fn)code; f();
    uint16_t a = 0xFFFF, b = 0;
    for (int i = 0; i < 12; i++) { const uint16_t d = (uint16_t)f(); if (d < a) a = d; if (d > b) b = d; }
    if (k >= 0) printf("  k%d", k);
    if (a == b) printf(" %d", a); else printf(" %d..%d", a, b);
}
static const char* const SN[2] = { "mem", "tim" };
static const char* const RN[3] = { "ist", "mem", "non" };
static const char* const XN[6] = { "-", "L", "W", "LW", "WL", "WW" };

int main() {
    printf("\ncpu/io-stnrd2\n");
    printf("On-die stores behind a RAM load, RAM accesses behind on-die stores, Timer 2: cycles, G 0 1, min..max over 12 warm runs.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int p = 0; p < 2; p++) for (int q = 0; q < 6; q++) for (int s = 0; s < 2; s++) for (int r = 0; r < 3; r++) {
        printf("  A P %d Q %d S %s R %s", p, q, SN[s], RN[r]);
        for (int k = 1; k < 5; k++) for (int g = 0; g < 2; g++) {
            head(); w(I(LW, T8, T4, 0)); if (p) { w(0); w(0x01806824u); } for (int i = 0; i < q; i++) w(0);   /* and t5, t4, zero */
            stores(s, k); tail(r, g); run(g ? -1 : k);
        }
        printf("\n");
    }
    for (int x = 0; x < 6; x++) for (int r = 0; r < 3; r++) {
        printf("  B X %s R %s", XN[x], RN[r]);
        for (int k = 0; k < 5; k++) for (int g = 0; g < 2; g++) {
            head(); stores(0, k);
            for (const char* c = XN[x]; *c; c++) { if (*c == 'L') w(I(LW, T8, T4, 0)); else if (*c == 'W') w(I(SW, T8, 0, 4)); }
            tail(r, g); run(g ? -1 : k);
        }
        printf("\n");
    }
    for (int m = 1; m < 5; m++) for (int s = 0; s < 2; s++) for (int r = 0; r < 3; r++) {
        printf("  C N %d S %s R %s", m, SN[s], RN[r]);
        for (int k = 1; k < 5; k++) for (int g = 0; g < 2; g++) {
            head(); for (int i = 0; i < m; i++) w(I(LW, T9, T5, 0x1020)); stores(s, k); tail(r, g); run(g ? -1 : k);
        }
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/io-stnrd2: Done.\n");
    for (;;) VSync(0);
}
