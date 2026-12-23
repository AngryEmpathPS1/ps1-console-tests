/*
 * cpu/io-stnrd3 - does a store two instructions behind an unread RAM load stand differently from one at any other distance? (2026-12-23, the clock-map
 * session, AngryEmpath's project.)
 *
 * WHY. hwtests/io-stnrd2 said so with lw, no-ops, CD_DELAY and Timer 1 (a rule was fitted to it: SQR, experiments/clockmap/busreg/mk_sqr.js). This is
 * the check it was not made from: other loads, other instructions between, other registers.
 *
 * WHAT IT DOES. As io-stnrd2: warm, interrupts off, a2 = Timer 2; 6 no-ops; the RAM load L, never read; q instructions F; K stores S back to back; the
 * load R; G no-ops; a3 = Timer 2. Every store puts back the value its register holds.
 *   L  lbu, lhu, lwl      F  lui: lui t5;  add: addu t5, t2, t2;  mfh: mfhi t5      Q 0..4 of them
 *   S  dma: DMA0 MADR 1080h;  msk: I_MASK 1074h (0 written: interrupts are off)      R  dma: lw DMA1 MADR 1090h;  tim: lhu Timer 1's target 1118h
 *   L l F f S s R r Q q   k1 <G 0 1> k2 <G 0 1> k3 <G 0 1>      a3 - a2, min..max over 12 warm runs
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-stnrd3`.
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
    w(I(LW, T9, T0, 0x1080)); w(I(LW, T9, T2, 0x1074));
    for (int i = 0; i < 6; i++) w(0);
    w(I(LHU, T9, A2, 0x1120));
    for (int i = 0; i < 6; i++) w(0);
}
static void stores(int s, int k) { for (int i = 0; i < k; i++) w(s ? I(SW, T9, T2, 0x1074) : I(SW, T9, T0, 0x1080)); }
static void tail(int r, int g) {
    w(r == 0 ? I(LW, T9, T3, 0x1090) : I(LHU, T9, T3, 0x1118));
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
static const char* const LN[3] = { "lbu", "lhu", "lwl" };
static const char* const FN[3] = { "lui", "add", "mfh" };
static const char* const SN[2] = { "dma", "msk" };
static const char* const RN[2] = { "dma", "tim" };

int main() {
    printf("\ncpu/io-stnrd3\n");
    printf("On-die stores Q instructions behind an unread RAM load, Timer 2: cycles, G 0 1, min..max over 12 warm runs.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int l = 0; l < 3; l++) for (int f = 0; f < 3; f++) for (int s = 0; s < 2; s++) for (int r = 0; r < 2; r++) for (int q = 0; q < 5; q++) {
        printf("  L %s F %s S %s R %s Q %d", LN[l], FN[f], SN[s], RN[r], q);
        for (int k = 1; k < 4; k++) for (int g = 0; g < 2; g++) {
            head(); w(l == 0 ? I(0x24, T8, T4, 0) : l == 1 ? I(LHU, T8, T4, 0) : I(0x22, T8, T4, 3));
            for (int i = 0; i < q; i++) w(f == 0 ? I(0x0F, 0, T5, 0x1234) : f == 1 ? (((uint32_t)T2 << 21) | ((uint32_t)T2 << 16) | ((uint32_t)T5 << 11) | 0x21) : (((uint32_t)T5 << 11) | 0x10));
            stores(s, k); tail(r, g); run(g ? -1 : k);
        }
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/io-stnrd3: Done.\n");
    for (;;) VSync(0);
}
