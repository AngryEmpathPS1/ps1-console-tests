/*
 * cpu/load2-use - two loads in a row, then an instruction that reads one of them, the other, or both (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. The BIOS boot runs `lbu r15; lbu r14; addiu r29; slt r1, r14, r15` hundreds of thousands of times; two timing models are a cycle apart on it and
 * no test here has two loads, a gap, and a reader of both (cpu-loop-tick14 has the reader of one, load-use and pair-dep one load).
 *
 * WHAT IT DOES. Built in RAM, run warm (the second run on), interrupts off, Timer 2 at the system clock: a2 = Timer 2; 6 no-ops; load A into t4; load B into
 * t5; M no-ops; the reader; G no-ops; a3 = Timer 2.
 *   K  bb: lbu, lbu one word on;  bf: lbu, lbu 32 KB on;  ww: lw, lw one word on;  wi: lw, lhu Timer 1's target;  iw: lhu Timer 1's target, lw
 *   R  non: a no-op;  fst: slt t3, t4, zero;  snd: slt t3, t5, zero;  bth: slt t3, t5, t4
 *   K k R r   m0 <G 0 1 2 3> ... m3 <G 0 1 2 3>      a3 - a2, min..max over 24 warm runs
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js load2-use`.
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
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, T0 = 8, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, A2 = 6, A3 = 7, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static void head(void) {
    const uint32_t c = (uint32_t)far_;
    n = 0; w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF)); w(I(0x0D, 0, T6, 0x8000)); w(((uint32_t)T8 << 21) | ((uint32_t)T6 << 16) | ((uint32_t)T6 << 11) | 0x21);
    w(I(LW, T9, T0, 0x101C)); w(I(LW, T9, T2, 0x1018));
    for (int i = 0; i < 6; i++) w(0);
    w(I(LHU, T9, A2, 0x1120));
    for (int i = 0; i < 6; i++) w(0);
}
static void tail(int g) {
    for (int i = 0; i < g; i++) w(0);
    w(I(LHU, T9, A3, 0x1120)); w(0); w(0);
    w(0x03E00008u); w(((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23); w(0);
}
static void run(int k) {
    ip_flush(); const Fn f = (Fn)code; f();
    uint16_t a = 0xFFFF, b = 0;
    for (int i = 0; i < 24; i++) { const uint16_t d = (uint16_t)f(); if (d < a) a = d; if (d > b) b = d; }
    if (k >= 0) printf("  m%d", k);
    if (a == b) printf(" %d", a); else printf(" %d..%d", a, b);
}
static const char* const KN[5] = { "bb", "bf", "ww", "wi", "iw" };
static const char* const RN[4] = { "non", "fst", "snd", "bth" };
static uint32_t SLT(int d, int a, int b) { return ((uint32_t)a << 21) | ((uint32_t)b << 16) | ((uint32_t)d << 11) | 0x2A; }

int main() {
    printf("\ncpu/load2-use\n");
    printf("Two loads, M no-ops, a reader, Timer 2: cycles, G 0 1 2 3, min..max over 24 warm runs.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int k = 0; k < 5; k++) for (int r = 0; r < 4; r++) {
        printf("  K %s R %s", KN[k], RN[r]);
        for (int m = 0; m < 4; m++) for (int g = 0; g < 4; g++) {
            head();
            if (k < 2) { w(I(0x24, T8, T4, 0)); w(k ? I(0x24, T6, T5, 4) : I(0x24, T8, T5, 4)); }
            else if (k == 2) { w(I(LW, T8, T4, 0)); w(I(LW, T8, T5, 4)); }
            else if (k == 3) { w(I(LW, T8, T4, 0)); w(I(LHU, T9, T5, 0x1118)); }
            else { w(I(LHU, T9, T4, 0x1118)); w(I(LW, T8, T5, 0)); }
            for (int i = 0; i < m; i++) w(0);
            w(r == 0 ? 0 : r == 1 ? SLT(T3, T4, 0) : r == 2 ? SLT(T3, T5, 0) : SLT(T3, T5, T4));
            tail(g); run(g ? -1 : m);
        }
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/load2-use: Done.\n");
    for (;;) VSync(0);
}
