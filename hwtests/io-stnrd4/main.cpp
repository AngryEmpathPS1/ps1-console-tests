/*
 * cpu/io-stnrd4 - RAM stores behind on-die stores, near and on another DRAM page, then an on-die read (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/io-stnrd2 part B left its rows with a RAM store first off the core, and fuzz case 14900-47 (two delay-register stores, a RAM load, a RAM
 * store, a delay-register load) is 3 slow there though io-stnrd2's row of that shape is exact: its load and store may be on two DRAM pages.
 *
 * WHAT IT DOES. As io-stnrd2: warm, interrupts off, a2 = Timer 2; 6 no-ops; K stores by turns to EXP2_DELAY 101Ch and CD_DELAY 1018h (the values they
 * hold); X; the load R; G no-ops; a3 = Timer 2.
 *   X  W a RAM store, L a RAM load (never read), in order      P  0: the store beside the load's word, 1: 32 KB on, another page
 *   R  exp: lw 101Ch;  com: lw 1020h;  ist: lw I_STAT;  non: a no-op
 *   X x P p R r   k0 <G 0 1> ... k4 <G 0 1>      a3 - a2, min..max over 24 warm runs
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-stnrd4`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
static uint32_t cell[4] __attribute__((aligned(16)));
static uint32_t far_[8192 + 16] __attribute__((aligned(1024)));
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, T0 = 8, T2 = 10, T3 = 11, T4 = 12, T5 = 13, A2 = 6, A3 = 7, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static void head(void) {
    const uint32_t c = (uint32_t)far_;
    n = 0; w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF)); w(I(0x0D, 0, T5, 0x8000)); w(((uint32_t)T8 << 21) | ((uint32_t)T5 << 16) | ((uint32_t)T5 << 11) | 0x21);
    w(I(LW, T9, T0, 0x101C)); w(I(LW, T9, T2, 0x1018));
    for (int i = 0; i < 6; i++) w(0);
    w(I(LHU, T9, A2, 0x1120));
    for (int i = 0; i < 6; i++) w(0);
}
static void stores(int k) { for (int i = 0; i < k; i++) w(i & 1 ? I(SW, T9, T2, 0x1018) : I(SW, T9, T0, 0x101C)); }
static void tail(int r, int g) {
    w(r == 0 ? I(LW, T9, T3, 0x101C) : r == 1 ? I(LW, T9, T3, 0x1020) : r == 2 ? I(LW, T9, T3, 0x1070) : 0);
    for (int i = 0; i < g; i++) w(0);
    w(I(LHU, T9, A3, 0x1120)); w(0); w(0);
    w(0x03E00008u); w(((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23); w(0);
}
static void run(int k) {
    ip_flush(); const Fn f = (Fn)code; f();
    uint16_t a = 0xFFFF, b = 0;
    for (int i = 0; i < 24; i++) { const uint16_t d = (uint16_t)f(); if (d < a) a = d; if (d > b) b = d; }
    if (k >= 0) printf("  k%d", k);
    if (a == b) printf(" %d", a); else printf(" %d..%d", a, b);
}
static const char* const RN[4] = { "exp", "com", "ist", "non" };
static const char* const XN[5] = { "W", "WW", "LW", "WL", "LWW" };

int main() {
    printf("\ncpu/io-stnrd4\n");
    printf("RAM stores behind on-die stores, Timer 2: cycles, G 0 1, min..max over 24 warm runs.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int x = 0; x < 5; x++) for (int p = 0; p < 2; p++) for (int r = 0; r < 4; r++) {
        printf("  B X %s P %d R %s", XN[x], p, RN[r]);
        for (int k = 0; k < 5; k++) for (int g = 0; g < 2; g++) {
            head(); stores(k);
            for (const char* c = XN[x]; *c; c++) { if (*c == 'L') w(I(LW, T8, T4, 0)); else w(I(SW, p ? T5 : T8, 0, 4)); }
            tail(r, g); run(g ? -1 : k);
        }
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/io-stnrd4: Done.\n");
    for (;;) VSync(0);
}
