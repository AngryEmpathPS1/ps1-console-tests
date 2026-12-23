/*
 * cpu/io-stnrd5 - an external read, then delay-register stores, then RAM accesses and a delay-register load (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. Fuzz case 14900-47: a CD read under a changed CD_DELAY; 5 instructions on, CD_DELAY and SPU_DELAY are put back; a RAM load nothing reads, a RAM store, then a load of EXP2_DELAY.
 * The emulator is 3 cycles slow at that load. io-stnrd4 has the same without the external read, and is right there (or 1 off).
 *
 * WHAT IT DOES. Built in RAM, run warm, interrupts off: CD_DELAY and SPU_DELAY are read, CD_DELAY's low 12 bits set to 943h where E says so; a2 = Timer 2; 6 no-ops; the external read E, an OR that reads its register 2 behind; Q no-ops in all between E
 * and the first store (the OR counts); K stores putting CD_DELAY 1018h and SPU_DELAY 1014h back; X; the load R; a3 = Timer 2.
 *   E  non: none;  cd: lbu 1F801803h;  cdm: the same with CD_DELAY changed;  rom: lb BFC00000h        X  -: nothing, L: a RAM load nothing reads, W: a RAM store
 *   R  exp: lw 101Ch;  non: a no-op
 *   E e X x R r   k<K> <Q 3 5 8 12> for K 0 1 2      a3 - a2, min..max over 24 warm runs
 * No assertions - compare against your emulator. 14900-47's own cell: E cdm X LW R exp k2, Q 5.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-stnrd5`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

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
static const char* const EN[4] = { "non", "cd", "cdm", "rom" };
static const char* const XN[4] = { "-", "L", "W", "LW" };
static const int QN[4] = { 3, 5, 8, 12 };

int main() {
    printf("\ncpu/io-stnrd5\n");
    printf("An external read, delay-register stores, RAM: cycles, Q 3 5 8 12, min..max over 24 warm runs.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int e = 0; e < 4; e++) for (int x = 0; x < 4; x++) for (int r = 0; r < 2; r++) {
        printf("  E %s X %s R %s", EN[e], XN[x], r ? "non" : "exp");
        for (int k = 0; k < 3; k++) for (int q = 0; q < 4; q++) {
            head(e == 2);
            if (e == 1 || e == 2) w(I(0x24, T9, T3, 0x1803)); else if (e == 3) w(I(0x20, 1, T3, 0)); else w(0);
            for (int i = 0; i < QN[q]; i++) w(i == 1 && e ? OR(T3) : 0);
            stores(k);
            for (const char* c = XN[x]; *c; c++) { if (*c == 'L') w(I(LW, T8, T4, 0)); else if (*c == 'W') w(I(SW, T8, 0, 4)); }
            tail(r ? 3 : 0, 0); run(q ? -1 : k);
        }
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/io-stnrd5: Done.\n");
    for (;;) VSync(0);
}
