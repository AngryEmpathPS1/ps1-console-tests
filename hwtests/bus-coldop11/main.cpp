/*
 * bus/bus-coldop11 - cold code: a read, its reader 1-3 words behind it, then a read of the SAME or ANOTHER register D words behind the reader. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-coldop10: (A) the reader waiting at word 0 with an access right behind it: that access starts a cycle earlier than in the emulator, behind any kind of read; there the reader was always 2 words behind the read.
 * (B) two slow reads of the same register (bus-coldop2) are a cycle longer than the emulator has them where the second is at word 3; of two registers (bus-coldop10) they are right. (C) two RAM reads of two registers: 3 cycles shorter there.
 *
 * WHAT IT DOES. As bus-coldop10: v1 = Timer 2 at word 8; no-ops to word 16 + W; read P into t4; R - 1 no-ops; and t4, t4 (the reader); D no-ops; read X into t4 (S 1) or t5 (S 0); a no-op; or of that register; 2 no-ops; a3 = Timer 2.
 *   T S s P p X x R r D d : a3 - v1 for W 0 1 2 3 (P's word) over 10 cold runs, the least, then /the commonest if that is another;  M: the same warm
 *   P, X: cd (lbu 1F801803h), tmr (lhu 1F801120h, Timer 2), ram (lw, KSEG0; P and X 64 bytes apart).  R 1 2 3.  D 0 1 2
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop11`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[96] __attribute__((aligned(64)));
static uint32_t buf[32] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t mask, uint32_t* own);
enum { LW = 0x23, LBU = 0x24, LHU = 0x25, A1 = 5, A3 = 7, T4 = 12, T5 = 13, T7 = 15, T9 = 25, V0 = 2, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t OR(int r) { return ((uint32_t)r << 21) | ((uint32_t)r << 11) | 0x25; }
static const char* const PN[3] = { "cd ", "tmr", "ram" };
static uint32_t rd(int k, int t, int off) { return k == 0 ? I(LBU, T9, t, 0x1803) : k == 1 ? I(LHU, T9, t, 0x1120) : I(LW, T7, t, off); }

static void gen(int s, int p, int x, int r, int d, int w) {
    int n = 0; const int xt = s ? T4 : T5;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = OR(T5); code[n++] = ((uint32_t)A1 << 21) | ((uint32_t)T7 << 11) | 0x25;
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = rd(p, T4, 0);
    for (int i = 1; i < r; i++) code[n++] = 0;
    code[n++] = OR(T4);
    for (int i = 0; i < d; i++) code[n++] = 0;
    code[n++] = rd(x, xt, 64);
    code[n++] = 0; code[n++] = OR(xt); code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

#define RUNS 10
static uint16_t lo[2][2][3][3][3][3][4], hi[2][2][3][3][3][3][4];

int main() {
    printf("\nbus/bus-coldop11\n");
    printf("A read P, its reader R words on, D no-ops, a read X (S 1: the same register), cold (T) and warm (M), P at word W 0 1 2 3; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int m = 0; m < 2; m++) for (int s = 0; s < 2; s++) for (int p = 0; p < 3; p++) for (int x = 0; x < 3; x++) for (int r = 0; r < 3; r++) for (int d = 0; d < 3; d++) for (int w = 0; w < 4; w++) {
        gen(s, p, x, r + 1, d, w);
        ip_flush();
        uint16_t l = 0xFFFF, c = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int e = 0; e < i; e++) {}
            if (!m) ip_flush(); else ((Fn)code)(0, buf);
            all[i] = (uint16_t)((Fn)code)(0, buf);
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < l) l = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
        lo[m][s][p][x][r][d][w] = l; hi[m][s][p][x][r][d][w] = c;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int m = 0; m < 2; m++) for (int s = 0; s < 2; s++) for (int p = 0; p < 3; p++) for (int x = 0; x < 3; x++) for (int r = 0; r < 3; r++) for (int d = 0; d < 3; d++) {
        printf("  %s S %d P %s X %s R %d D %d ", m ? "M" : "T", s, PN[p], PN[x], r + 1, d);
        for (int w = 0; w < 4; w++) { const int a = lo[m][s][p][x][r][d][w], b = hi[m][s][p][x][r][d][w]; if (a == b) printf(" %d", a); else printf(" %d/%d", a, b); }
        printf("\n");
    }
    printf("\nbus/bus-coldop11: Done.\n");
    for (;;) VSync(0);
}
