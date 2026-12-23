/*
 * bus/bus-lostline - is a line that was filled right behind a store still in the cache afterwards? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldret (SCPH-1001 = 7001 = 7501-u2): in a loop entered cold, lap two is 10 cycles longer than this core when the caller's cached line ends in a store and the next line was first
 * filled right behind it - about one more line fill. hwtests/loop-cold has no such cell at any alignment, but its store runs while its own line is still being filled. Here the store's line is cached already.
 *
 * WHAT IT DOES. Interrupts off, FlushCache, then F, N times: line 1 calls a dummy (so the return finds line 1 cached), X at line 1's end, line 2 (four no-ops), line 3 (the way out). Then line 2 is timed
 *   by cached code that jumps straight to its word J (0 - 3; 4 is line 3's word 0): a line that is there costs the same for X "--" and for any X.
 *   Layout: w3 = X at word 3; w2 = X at word 2, a no-op at word 3; w23 = X at both; b0 b1 b2 = a branch at word 2 to line 2's word 0, 1, 2 with X in its delay slot.
 *   X: --, sw / sb to RAM, sws = sw to the scratchpad, swt = sw to Timer 2's target, lw from RAM, ist = lw 1F801070h.
 *   A row: layout X N, then the cycles for J 0 1 2 3 4 over 8 runs: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-lostline`.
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
enum { LW = 0x23, LHU = 0x25, SB = 0x28, SW = 0x2B, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T3 = 11, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* a, void* b, void* c);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define LAYS 6
#define XS 7
#define NS 3
#define JS 5
#define RUNS 8
static const char* const LN[LAYS] = { "w3 ", "w2 ", "w23", "b0 ", "b1 ", "b2 " };
static const char* const XN[XS] = { "-- ", "sw ", "sb ", "sws", "swt", "lw ", "ist" };

static uint32_t genX(int x) {
    switch (x) {
        case 1: return I(SW, T7, 0, 64);
        case 2: return I(SB, T7, 0, 64);
        case 3: return I(SW, T9, 0, 0);
        case 4: return I(SW, T8, 0, 0x1128);
        case 5: return I(LW, T7, T0, 64);
        case 6: return I(LW, T8, T0, 0x1070);
    }
    return 0;
}
/* F(dummy, -, data): t8 = 1F800000h, t9 = the scratchpad; out by t3, which the timing code links through too */
static void genF(int lay, int x) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    code[0] = R(RA, 0, T3, 0x25); code[1] = R(A2, 0, T7, 0x25); code[2] = I(0x0F, 0, T8, 0x1F80); code[3] = I(0x0F, 0, T9, 0x1F80);
    code[4] = R(A0, 0, RA, 0x09);
    if (lay != 0) code[6] = lay <= 2 ? genX(x) : I(0x04, 0, 0, 1 + lay - 3);
    if (lay != 1) code[7] = genX(x);
    code[12] = R(T3, 0, 0, 0x08);
}
/* meas(dummy, target): one loop over its dummy and then the target, so that the timing code is cached; returns the second lap's cycles */
static void genMeas(void) {
    int n = 0;
    for (int i = 0; i < 128; i++) meas[i] = 0;
    meas[n++] = I(0x0F, 0, T8, 0x1F80); meas[n++] = 0; meas[n++] = 0; meas[n++] = 0;
    const int top = n;
    meas[n++] = I(LHU, T8, V1, 0x1120); meas[n++] = 0;
    meas[n++] = R(A0, 0, T3, 0x09); meas[n++] = 0;
    meas[n++] = I(LHU, T8, A3, 0x1120); meas[n++] = 0;
    meas[n] = I(0x05, A0, A1, top - n - 1); n++; meas[n++] = R(A1, 0, A0, 0x25);
    meas[n++] = R(RA, 0, 0, 0x08); meas[n++] = R(A3, V1, V0, 0x23);
    mdum[0] = R(T3, 0, 0, 0x08);
}
static uint16_t lo[LAYS][XS][NS][JS], hi[LAYS][XS][NS][JS];

int main() {
    printf("\nbus/bus-lostline\n");
    printf("F N times from an empty cache: a return into cached line 1, X at its end, line 2 filled behind it. Then line 2 timed from its word J 0 1 2 3, and line 3 (4); least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n");
    printf("dummy at %03x, pool at %03x\n\n", (unsigned)((uint32_t)cr_dummy & 0xFFF), (unsigned)((uint32_t)pool & 0xFFF));
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    genMeas();
    for (int l = 0; l < LAYS; l++) for (int x = 0; x < XS; x++) {
        genF(l, x);
        for (int nn = 0; nn < NS; nn++) for (int j = 0; j < JS; j++) {
            uint16_t all[RUNS], least = 0xFFFF, c = 0;
            for (int i = 0; i < RUNS; i++) {
                for (volatile int z = 0; z < i; z++) {}
                ip_flush();
                for (int r = 0; r <= nn; r++) ((Fn)code)((void*)cr_dummy, 0, pool + 0x180);
                all[i] = (uint16_t)((Fn)meas)(mdum, code + 8 + j, 0);
            }
            int best = 0;
            for (int i = 0; i < RUNS; i++) { int n = 0; for (int k = 0; k < RUNS; k++) n += all[k] == all[i]; if (all[i] < least) least = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
            lo[l][x][nn][j] = least; hi[l][x][nn][j] = c;
        }
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int l = 0; l < LAYS; l++) for (int x = 0; x < XS; x++) for (int nn = 0; nn < NS; nn++) {
        printf("  %s X %s N %d ", LN[l], XN[x], nn + 1);
        for (int j = 0; j < JS; j++) { const int a = lo[l][x][nn][j], b = hi[l][x][nn][j]; if (a == b) printf(" %d", a); else printf(" %d/%d", a, b); }
        printf("\n");
    }
    printf("\nbus/bus-lostline: Done.\n");
    for (;;) VSync(0);
}
