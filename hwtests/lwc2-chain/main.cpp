/*
 * cpu/lwc2-chain - LW and LWC2 from RAM in a row, warm: what does each cost behind the others? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/io-lwc2b, no store in front: LW LW LWC2, LW LWC2 LWC2 and LWC2 LW LWC2 cost the same, LW LWC2 LW a cycle more. The emulator gives all four the same.
 *
 * WHAT IT DOES. io-lwc2b's routine with K 0 and K 4 delay-register stores in front. X  L: lw, nothing reads it;  U: lw, and an OR reads its register behind it;  G: lwc2;  N: a no-op;  W: a RAM store.   R  exp: lw EXP2_DELAY 101Ch;  non: a no-op
 *   X x R r   k0 <Q 3 5 8 12>  k4 ...      a3 - a2, min..max over 24 warm runs
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js lwc2-chain`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); void cop2_on(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
        ".global cop2_on\ncop2_on:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n.set pop\n");

static uint32_t code[128] __attribute__((aligned(64)));
static uint32_t cell[4] __attribute__((aligned(16)));
static uint32_t far_[8192 + 16] __attribute__((aligned(1024)));
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, T0 = 8, T2 = 10, T3 = 11, T4 = 12, T5 = 13, A2 = 6, A3 = 7, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static void head(int m) {
    const uint32_t c = (uint32_t)far_;
    n = 0; w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF)); w(I(0x0D, 0, T5, 0x8000)); w(((uint32_t)T8 << 21) | ((uint32_t)T5 << 16) | ((uint32_t)T5 << 11) | 0x21);
    w(I(LW, T9, T0, 0x1014)); w(I(LW, T9, T2, 0x1018)); w(0); w(I(0x0F, 0, 1, 0xFFFF)); w(I(0x0D, 1, 1, 0xF000)); w(((uint32_t)1 << 21) | ((uint32_t)T2 << 16) | (1u << 11) | 0x24); w(I(0x0D, 1, 1, 0x943));
    w(m ? I(SW, T9, 1, 0x1018) : 0); w(I(0x0F, 0, 1, 0xBFC0)); for (int i = 0; i < 24; i++) w(0);
    for (int i = 0; i < 6; i++) w(0);
    w(I(LHU, T9, A2, 0x1120));
    for (int i = 0; i < 6; i++) w(0);
}
static void stores(int k) { for (int i = 0; i < k; i++) w(i & 1 ? I(SW, T9, T0, 0x1014) : I(SW, T9, T2, 0x1018)); }
static uint32_t OR(int r) { return ((uint32_t)r << 21) | ((uint32_t)r << 11) | 0x25; }
static void tail(int r, int g) {
    w(r == 0 ? I(LW, T9, T3, 0x101C) : r == 1 ? I(LW, T9, T3, 0x1020) : r == 2 ? I(LW, T9, T3, 0x1070) : 0);
    for (int i = 0; i < g; i++) w(0);
    w(I(LHU, T9, A3, 0x1120)); w(0); w(0); w(I(SW, T9, T2, 0x1018)); w(0);
    w(0x03E00008u); w(((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23); w(0);
}
static void run(int k) {
    ip_flush(); const Fn f = (Fn)code; f();
    uint16_t a = 0xFFFF, b = 0;
    for (int i = 0; i < 24; i++) { const uint16_t d = (uint16_t)f(); if (d < a) a = d; if (d > b) b = d; }
    if (k >= 0) printf("  k%d", k);
    if (a == b) printf(" %d", a); else printf(" %d..%d", a, b);
}
static const char* const XN[27] = { "L", "G", "LL", "LG", "GL", "GG", "LLL", "LGL", "LGG", "GLL", "GGL", "LGLL", "LGGL", "LGLG", "LLGL", "GLGL", "LNG", "LGN", "LNGL", "LGNL", "LGNNL", "UG", "UGL", "LGU", "LGW", "LW", "GW" };
static const int QN[4] = { 3, 5, 8, 12 };

int main() {
    printf("\ncpu/lwc2-chain\n");
    printf("Delay-register stores, then lw (L) or lwc2 (G) from RAM: cycles, Q 3 5 8 12, min..max over 24 warm runs.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    cop2_on();
    for (int x = 0; x < 27; x++) for (int r = 0; r < 2; r++) {
        printf("  X %s R %s", XN[x], r ? "non" : "exp");
        for (int k = 0; k < 5; k += 4) for (int q = 0; q < 4; q++) {
            head(0);
            for (int i = 0; i < QN[q]; i++) w(0);
            stores(k);
            for (const char* c = XN[x]; *c; c++) { w(*c == 'L' || *c == 'U' ? I(LW, T8, T4, 0) : *c == 'G' ? I(0x32, T8, 1, 0) : *c == 'W' ? I(SW, T8, 0, 4) : 0); if (*c == 'U') { w(OR(T4)); } }
            tail(r ? 3 : 0, 0); run(q ? -1 : k);
        }
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/lwc2-chain: Done.\n");
    for (;;) VSync(0);
}
