/*
 * bus/bus-lostline2 - which code, filled right behind a RAM store that hit in the cache, is not there the next time? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldret2 (SCPH-1001 = 7001 = 7501-u2): a loop entered cold with a RAM store at a cached line's last word is 10 cycles longer on lap two, once, and not after one lap more. hwtests/bus-lostline:
 * a line of no-ops filled behind such a store IS there afterwards. In the loop that line begins with a Timer 2 read and leaves by a taken branch.
 *
 * WHAT IT DOES. As bus-lostline with X at word 3 of line 1, F once from an empty cache, and line 2 filled with Y:
 *   nop: four no-ops.  t0, t1: lhu Timer 2 at word 0, 1.  r0: lw from RAM at word 0.  b0 b1 b2: a taken branch at word 0, 1, 2 to code that is cached (its delay slot sets ra).
 *   t0b1 t0b2 t1b2 r0b2: both.  t0f2: lhu at word 0, the branch at word 2 going forward to line 3, which is not cached.
 *   X: --, sw to RAM, sws = sw to the scratchpad, lw from RAM.
 *   A row: Y X, then the cycles from line 2's word J 0 1 2 3 and line 3 (4) over 8 runs: the least, then /the commonest if that is another. What is missing from the cache shows against X --.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-lostline2`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); void cr_dummy(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.balign 16\n.global cr_dummy\ncr_dummy:\n  jr $ra\n  nop\n  nop\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* F at 0, the timing code at 400h, its dummy at 500h, the data at 600h: apart in the cache */
static uint32_t* const code = pool;
static uint32_t* const meas = pool + 0x100;
static uint32_t* const mdum = pool + 0x140;
static uint32_t* const stub = pool + 0x150;                 /* F's dummy, and where the branches back go: jr ra */
enum { LW = 0x23, LHU = 0x25, SB = 0x28, SW = 0x2B, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T3 = 11, T5 = 13, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* a, void* b, void* c);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define YS 12
#define XS 4
#define JS 5
#define RUNS 8
static const char* const YN[YS] = { "nop ", "t0  ", "t1  ", "r0  ", "b0  ", "b1  ", "b2  ", "t0b1", "t0b2", "t1b2", "r0b2", "t0f2" };
static const char* const XN[XS] = { "-- ", "sw ", "sws", "lw " };
static const int YT[YS] = { -1, 0, 1, -1, -1, -1, -1, 0, 0, 1, -1, 0 };   /* the Timer 2 read's word */
static const int YR[YS] = { -1, -1, -1, 0, -1, -1, -1, -1, -1, -1, 0, -1 };   /* the RAM read's */
static const int YB[YS] = { -1, -1, -1, -1, 0, 1, 2, 1, 2, 2, 2, 2 };   /* the branch's */

/* F(stub, -, data): out by t3, which the timing code links through too; a branch back leaves by the stub's jr ra */
static void genF(int y, int x) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    code[0] = R(RA, 0, T3, 0x25); code[1] = R(A2, 0, T7, 0x25); code[2] = I(0x0F, 0, T8, 0x1F80); code[3] = I(0x0F, 0, T9, 0x1F80);
    code[4] = R(A0, 0, RA, 0x09);
    code[7] = x == 1 ? I(SW, T7, 0, 64) : x == 2 ? I(SW, T9, 0, 0) : x == 3 ? I(LW, T7, T0, 64) : 0;
    if (YT[y] >= 0) code[8 + YT[y]] = I(LHU, T8, V0, 0x1120);
    if (YR[y] >= 0) code[8 + YR[y]] = I(LW, T7, V0, 128);
    if (YB[y] >= 0) {
        const int at = 8 + YB[y], to = y == YS - 1 ? 12 : (int)(stub - code);
        code[at] = I(0x04, 0, 0, to - at - 1);
        if (y != YS - 1) code[at + 1] = R(T3, 0, RA, 0x25);
    }
    code[12] = R(T3, 0, 0, 0x08);
}
/* meas(dummy, target, data): one loop over its dummy and then the target, so that the timing code is cached; returns the second lap's cycles */
static void genMeas(void) {
    int n = 0;
    for (int i = 0; i < 128; i++) meas[i] = 0;
    meas[n++] = I(0x0F, 0, T8, 0x1F80); meas[n++] = R(RA, 0, T5, 0x25); meas[n++] = R(A2, 0, T7, 0x25); meas[n++] = 0;
    const int top = n;
    meas[n++] = I(LHU, T8, V1, 0x1120); meas[n++] = 0;
    meas[n++] = R(A0, 0, T3, 0x09); meas[n++] = 0;
    meas[n++] = I(LHU, T8, A3, 0x1120); meas[n++] = 0;
    meas[n] = I(0x05, A0, A1, top - n - 1); n++; meas[n++] = R(A1, 0, A0, 0x25);
    meas[n++] = R(T5, 0, 0, 0x08); meas[n++] = R(A3, V1, V0, 0x23);
    mdum[0] = R(T3, 0, 0, 0x08); mdum[1] = 0;
    stub[0] = R(RA, 0, 0, 0x08); stub[1] = 0; stub[2] = 0; stub[3] = 0;
}
static uint16_t lo[YS][XS][JS], hi[YS][XS][JS];

int main() {
    printf("\nbus/bus-lostline2\n");
    printf("F once from an empty cache: a return into cached line 1, X at its last word, line 2 = Y filled behind it. Then line 2 timed from its word J 0 1 2 3, and line 3 (4); least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    genMeas();
    for (int y = 0; y < YS; y++) for (int x = 0; x < XS; x++) {
        genF(y, x);
        for (int j = 0; j < JS; j++) {
            uint16_t all[RUNS], least = 0xFFFF, c = 0;
            for (int i = 0; i < RUNS; i++) {
                for (volatile int z = 0; z < i; z++) {}
                ip_flush();
                ((Fn)code)(stub, 0, pool + 0x180);
                all[i] = (uint16_t)((Fn)meas)(mdum, code + 8 + j, pool + 0x180);
            }
            int best = 0;
            for (int i = 0; i < RUNS; i++) { int n = 0; for (int k = 0; k < RUNS; k++) n += all[k] == all[i]; if (all[i] < least) least = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
            lo[y][x][j] = least; hi[y][x][j] = c;
        }
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int y = 0; y < YS; y++) for (int x = 0; x < XS; x++) {
        printf("  Y %s X %s ", YN[y], XN[x]);
        for (int j = 0; j < JS; j++) { const int a = lo[y][x][j], b = hi[y][x][j]; if (a == b) printf(" %d", a); else printf(" %d/%d", a, b); }
        printf("\n");
    }
    printf("\nbus/bus-lostline2: Done.\n");
    for (;;) VSync(0);
}
