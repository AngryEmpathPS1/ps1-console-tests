/*
 * bus/bus-coldop7 - the join between two bus steps with controls: one or two stores to on-chip registers, then one or two reads, cold and warm; delay registers, timer targets, DMA addresses. (2026-12-23,
 * the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldop5 and 6: a second store to a delay register adds exactly 2 cycles to a cold read of the block behind it. Is that the bus controller's registers or any on-chip store, and does the
 * read have to be of the stores' own 64-byte block?
 *
 * WHAT IT DOES. Interrupts off, FlushCache before every cold run; v1 = Timer 2 at word 8; no-ops to word 19 + W; two stores, one and a no-op, or two no-ops; G no-ops; a read (lw); H no-ops; a second read or a
 * no-op; a no-op; both used; 2 no-ops; a3 = Timer 2. Every store writes the value its register had.
 *   T K k S n G g H h : a3 - v1 for W 0 1 2 3 over 10 cold runs, the least, then /the commonest if that is another;  M: the same warm
 *   K stores > reads: dly (1F801010h, 20h > 10h, 18h), tmr (1108h, 1118h, the timers' targets > the same), dma (10D0h, 10E0h, channel 5 and 6 addresses > the same), and two pairs across blocks: d>t, m>d
 *   S 0 1 2 stores;  G 0 1;  H 0 2, x (no second read)
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop7`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define COM_DELAY 0x1F801020u
extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[96] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t com, uint32_t val);
enum { SW = 0x2B, LW = 0x23, LBU = 0x24, LHU = 0x25, A0 = 4, A1 = 5, A3 = 7, T0 = 8, T4 = 12, T8 = 24, T9 = 25, V0 = 2, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static const char* const KN[5] = { "dly", "tmr", "dma", "d>t", "m>d" };
static const int ST_[5][2] = { { 0x1010, 0x1020 }, { 0x1108, 0x1118 }, { 0x10D0, 0x10E0 }, { 0x1010, 0x1020 }, { 0x10D0, 0x10E0 } };
static const int RD_[5][2] = { { 0x1010, 0x1018 }, { 0x1108, 0x1118 }, { 0x10D0, 0x10E0 }, { 0x1108, 0x1118 }, { 0x1010, 0x1018 } }, HH[3] = { 0, 2, 0 };
#define T5 13
static void gen(int q, int s, int k, int h, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 19 + w) code[n++] = 0;
    code[n++] = s > 0 ? I(SW, T9, A0, ST_[q][0]) : 0; code[n++] = s > 1 ? I(SW, T9, A1, ST_[q][1]) : 0;
    for (int i = 0; i < k; i++) code[n++] = 0;
    code[n++] = I(LW, T9, T4, RD_[q][0]); for (int i = 0; i < HH[h]; i++) code[n++] = 0;
    code[n++] = h < 2 ? I(LW, T9, T5, RD_[q][1]) : 0; code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T5 << 16) | ((uint32_t)T4 << 11) | 0x24;
    code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

static uint16_t lo[2][5][3][2][3][4], hi[2][5][3][2][3][4];
#define RUNS 10

int main() {
    printf("\nbus/bus-coldop7\n");
    printf("One or two stores to on-chip registers, G no-ops, a read, H no-ops, a second read, cold (T) and warm (M), at word W 0 1 2 3; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    uint32_t v[5][2], v2[5][2];
    for (int q = 0; q < 5; q++) for (int i = 0; i < 2; i++) v[q][i] = read32(0x1F800000u + ST_[q][i]);
    for (int m = 0; m < 2; m++) for (int q = 0; q < 5; q++) for (int s = 0; s < 3; s++) for (int k = 0; k < 2; k++) for (int h = 0; h < 3; h++) for (int w = 0; w < 4; w++) {
        gen(q, s, k, h, w);
        ip_flush();
        uint16_t l = 0xFFFF, c = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int d = 0; d < i; d++) {}
            if (!m) ip_flush();
            else ((Fn)code)(v[q][0], v[q][1]);
            all[i] = (uint16_t)((Fn)code)(v[q][0], v[q][1]);
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int x = 0; for (int j = 0; j < RUNS; j++) x += all[j] == all[i]; if (all[i] < l) l = all[i]; if (x > best || (x == best && all[i] < c)) { best = x; c = all[i]; } }
        lo[m][q][s][k][h][w] = l; hi[m][q][s][k][h][w] = c;
    }
    for (int q = 0; q < 5; q++) for (int i = 0; i < 2; i++) v2[q][i] = read32(0x1F800000u + ST_[q][i]);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    int bad = 0; for (int q = 0; q < 5; q++) for (int i = 0; i < 2; i++) bad += v[q][i] != v2[q][i];
    printf("registers changed by the test: %d\n", bad);
    static const char* const RN[3] = { "0", "2", "x" };
    for (int m = 0; m < 2; m++) for (int q = 0; q < 5; q++) for (int s = 0; s < 3; s++) for (int k = 0; k < 2; k++) for (int h = 0; h < 3; h++) {
        printf("  %s K %s S %d G %d H %s ", m ? "M" : "T", KN[q], s, k, RN[h]);
        for (int w = 0; w < 4; w++) { const int x = lo[m][q][s][k][h][w], z = hi[m][q][s][k][h][w]; if (x == z) printf(" %d", x); else printf(" %d/%d", x, z); }
        printf("\n");
    }
    printf("\nbus/bus-coldop7: Done.\n");
    for (;;) VSync(0);
}
