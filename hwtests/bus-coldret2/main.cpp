/*
 * bus/bus-coldret2 - the 10 extra cycles of a store at a cached line's end, on the caller's second lap: left behind by lap one, or lap two's own? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldret, X sto Q 1 (the store at the caller's line's last word, Timer 2 read at the next line's word 0): 10 cycles longer than this core on three consoles in every cold cell, warm exact.
 * hwtests/bus-lostline: the line filled behind such a store is in the cache afterwards.
 *
 * WHAT IT DOES. As bus-coldret (a cached caller laps over a dummy, then a cold function whose last word is K, then jr ra; the caller: Q no-ops, X, Timer 2), with P 0 and:
 *   D 0: FlushCache, one lap on the dummy, then the cold function (bus-coldret's cold rows).  D 1, D 2: one or two whole calls on the dummy more (a lap each) before it; the function itself is as cold.
 *   K --: nothing; ist: lw 1F801070h.   X: --, sw / sb to RAM, sws = sw to the scratchpad, swt = sw to Timer 2's target, ram = lw.
 *   D K X Q : the cycles for K at word W 0 2 over 10 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldret2`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); void cr_dummy(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.balign 16\n.global cr_dummy\ncr_dummy:\n  jr $ra\n  nop\n  nop\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* the cold function at 0, the caller at 400h, the data at 600h: apart in the cache; the dummy is wherever the linker put it (16 bytes, checked) */
static uint32_t* const code = pool;
static uint32_t* const call = pool + 0x100;
enum { LW = 0x23, LBU = 0x24, LHU = 0x25, SB = 0x28, SW = 0x2B, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T3 = 11, T4 = 12, T5 = 13, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* dummy, void* code, void* own);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define XS 6
#define QS 6
static const char* const KN[2] = { "-- ", "ist" };
static const char* const XN[XS] = { "-- ", "sw ", "sb ", "sws", "swt", "ram" };

static void genCode(int k, int p, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = k == 0 ? 0 : I(LW, T9, T0, 0x1070);
    for (int i = 0; i < p; i++) code[n++] = 0;
    code[n++] = R(RA, 0, 0, 0x08);
    while (n < 64) code[n++] = 0;
}
/* the caller: one loop over the dummy and then the code, so that the code returns into cached lines */
static void genCall(int x, int q) {
    int n = 0;
    call[n++] = R(RA, 0, T3, 0x25); call[n++] = R(A2, 0, T7, 0x25); call[n++] = I(0x0F, 0, T8, 0x1F80); call[n++] = I(0x0F, 0, T4, 0x1F80);
    const int top = n;
    call[n++] = R(A0, 0, RA, 0x09); call[n++] = 0;
    for (int i = 0; i < q; i++) call[n++] = 0;
    if (x == 1) call[n++] = I(SW, T7, 0, 64); else if (x == 2) call[n++] = I(SB, T7, 0, 64); else if (x == 3) call[n++] = I(SW, T4, 0, 0); else if (x == 4) call[n++] = I(SW, T8, 0, 0x1128); else if (x == 5) call[n++] = I(LW, T7, T5, 64);
    call[n++] = I(LHU, T8, A3, 0x1120); call[n++] = 0;
    call[n] = I(0x05, A0, A1, top - n - 1); n++; call[n++] = R(A1, 0, A0, 0x25);
    call[n++] = R(T3, 0, 0, 0x08); call[n++] = R(A3, V1, V0, 0x23);
    while (n < 48) call[n++] = 0;
}

#define RUNS 10
static uint16_t lo[3][2][XS][QS][2], hi[3][2][XS][QS][2];

int main() {
    printf("\nbus/bus-coldret2\n");
    printf("bus-coldret's cold rows with D calls (one lap each) on the dummy more first: K at word W 0 2, jr ra, Q no-ops, X, Timer 2; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n");
    printf("dummy at %03x, pool at %03x\n\n", (unsigned)((uint32_t)cr_dummy & 0xFFF), (unsigned)((uint32_t)pool & 0xFFF));
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int d = 0; d < 3; d++) for (int k = 0; k < 2; k++) for (int x = 0; x < XS; x++) for (int q = 0; q < QS; q++) for (int w = 0; w < 2; w++) {
        genCode(k, 0, w * 2); genCall(x, q);
        uint16_t l = 0xFFFF, c = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int z = 0; z < i; z++) {}
            ip_flush();
            for (int r = 0; r < d; r++) ((Fn)call)((void*)cr_dummy, (void*)cr_dummy, pool + 0x180);
            all[i] = (uint16_t)((Fn)call)((void*)cr_dummy, code, pool + 0x180);
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < l) l = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
        lo[d][k][x][q][w] = l; hi[d][k][x][q][w] = c;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int d = 0; d < 3; d++) for (int k = 0; k < 2; k++) for (int x = 0; x < XS; x++) for (int q = 0; q < QS; q++) {
        printf("  D %d K %s X %s Q %d ", d, KN[k], XN[x], q);
        for (int w = 0; w < 2; w++) { const int a = lo[d][k][x][q][w], b = hi[d][k][x][q][w]; if (a == b) printf(" %d", a); else printf(" %d/%d", a, b); }
        printf("\n");
    }
    printf("\nbus/bus-coldret2: Done.\n");
    for (;;) VSync(0);
}
