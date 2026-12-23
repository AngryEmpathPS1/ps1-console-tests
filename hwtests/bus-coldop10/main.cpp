/*
 * bus/bus-coldop10 - cold code: a read, its reader, then another access D words behind the reader. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. Two cells are a cycle off in the emulator behind a SLOW read, whatever its region (bus-coldop2, 3, 5, 6): (A) the reader waits at word 0 of the line whose fill put the read off and the next access is right behind it, at word 1:
 * a cycle too long; (B) the next access is a slow read at word 3 that goes ahead of the next line's fill: a cycle too short. Behind an on-die read the emulator is right in the grids so far. Which kinds of read and of access do it?
 *
 * WHAT IT DOES. Interrupts off, FlushCache before every cold run; v1 = Timer 2 at word 8; no-ops to word 16 + W; read P into t4; a no-op; and t4, t4 (the reader); D no-ops; access X; a no-op; or t5, t5; 2 no-ops; a3 = Timer 2.
 *   T P p X x D d : a3 - v1 for W 0 1 2 3 (P's word) over 10 cold runs, the least, then /the commonest if that is another;  M: the same warm. X tmr has four more numbers: X's own value - v1
 *   P non (a no-op), cd (lbu 1F801803h), bio (lbu 1FC00100h), die (lw 1F801074h, I_MASK), ram (lw, KSEG0)
 *   X non (a no-op), cd (as P), tmr (lhu 1F801120h, Timer 2), ods (sw 1F801074h, its own value), ram (lw, KSEG0, another 16 bytes), rms (sw there)
 *   D 0 1 2 3
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop10`.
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
enum { SW = 0x2B, LW = 0x23, LBU = 0x24, LHU = 0x25, A0 = 4, A1 = 5, A3 = 7, T4 = 12, T5 = 13, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t AND(int r) { return ((uint32_t)r << 21) | ((uint32_t)r << 11) | 0x24; }
static const char* const PN[5] = { "non", "cd ", "bio", "die", "ram" };
static const char* const XN[6] = { "non", "cd ", "tmr", "ods", "ram", "rms" };

static void gen(int p, int x, int d, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, 0x1FC0); code[n++] = ((uint32_t)A1 << 21) | ((uint32_t)T7 << 11) | 0x25;
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = p == 1 ? I(LBU, T9, T4, 0x1803) : p == 2 ? I(LBU, T8, T4, 0x0100) : p == 3 ? I(LW, T9, T4, 0x1074) : p == 4 ? I(LW, T7, T4, 0) : 0;
    code[n++] = 0; code[n++] = AND(T4);
    for (int i = 0; i < d; i++) code[n++] = 0;
    code[n++] = x == 1 ? I(LBU, T9, T5, 0x1803) : x == 2 ? I(LHU, T9, T5, 0x1120) : x == 3 ? I(SW, T9, A0, 0x1074) : x == 4 ? I(LW, T7, T5, 64) : x == 5 ? I(SW, T7, A0, 64) : 0;
    code[n++] = 0; code[n++] = ((uint32_t)T5 << 21) | ((uint32_t)T5 << 11) | 0x25; code[n++] = 0; code[n++] = 0;   // or t5, t5, zero: its value is kept
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = ((uint32_t)T5 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)T5 << 11) | 0x23; code[n++] = I(SW, T7, T5, 32);
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

#define RUNS 10
static uint16_t lo[2][5][6][4][4], hi[2][5][6][4][4], xv[2][5][4][4];

int main() {
    printf("\nbus/bus-coldop10\n");
    printf("A read P, its reader, D no-ops, an access X, cold (T) and warm (M), P at word W 0 1 2 3; least[/commonest] of %d runs; X tmr: | its own value.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t mask = read32(0x1F801074u);
    for (int m = 0; m < 2; m++) for (int p = 0; p < 5; p++) for (int x = 0; x < 6; x++) for (int d = 0; d < 4; d++) for (int w = 0; w < 4; w++) {
        gen(p, x, d, w);
        ip_flush();
        uint16_t l = 0xFFFF, c = 0, own = 0, all[RUNS], ox[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int e = 0; e < i; e++) {}
            if (!m) ip_flush(); else ((Fn)code)(mask, buf);
            all[i] = (uint16_t)((Fn)code)(mask, buf);
            ox[i] = (uint16_t)((volatile uint32_t*)buf)[8];
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < l) l = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; own = ox[i]; } }
        lo[m][p][x][d][w] = l; hi[m][p][x][d][w] = c; if (x == 2) xv[m][p][d][w] = own;
    }
    const int bad = read32(0x1F801074u) != mask;
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("registers changed by the test: %d\n", bad);
    for (int m = 0; m < 2; m++) for (int p = 0; p < 5; p++) for (int x = 0; x < 6; x++) for (int d = 0; d < 4; d++) {
        printf("  %s P %s X %s D %d ", m ? "M" : "T", PN[p], XN[x], d);
        for (int w = 0; w < 4; w++) { const int a = lo[m][p][x][d][w], b = hi[m][p][x][d][w]; if (a == b) printf(" %d", a); else printf(" %d/%d", a, b); }
        if (x == 2) { printf(" |"); for (int w = 0; w < 4; w++) printf(" %d", xv[m][p][d][w]); }
        printf("\n");
    }
    printf("\nbus/bus-coldop10: Done.\n");
    for (;;) VSync(0);
}
