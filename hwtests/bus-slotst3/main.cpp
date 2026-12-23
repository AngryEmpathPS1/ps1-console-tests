/*
 * bus/bus-slotst3 - a RAM store some way behind a RAM load, and the load behind the store. All cached. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-slotst2 (SCPH-1001 = 7001 = 7501-u2): a store of the value just loaded starts a cycle later than a store of 0, from the 3rd instruction behind the load to the 9th. Which stores count? And with a load right
 * behind it, the loop of ten instructions is no longer than the one of nine on the consoles.
 *
 * WHAT IT DOES. Interrupts off, FlushCache, everything run once and then timed: Timer 2, lw t0, [an instruction M], N no-ops, the store, G no-ops, lw t6, its reader, Timer 2 (O rows); L rows: 32 turns of [lw t0, M, N no-ops, the count, the
 * store, G no-ops (the last in the branch's slot; G 0: the store is in the slot)].
 *   K (the store, to RAM): zr = $0, ld = t0, lh = t0 by sh, l2 = t0 twice (two words).   M: -- = none, use = or t5,t0,t0, lw2 = lw t4 (another word), mov = addu t0,t0,$0 (t0 written again by the CPU).
 *   F (where t0 comes from): ram, ist = 1F801070h, spd = the scratchpad.
 *   A row: cycles at N 1 2 3 5 6 7 9 over 8 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-slotst3`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* the code at 0, the data at 600h */
static uint32_t* const code = pool;
enum { LW = 0x23, LHU = 0x25, SW = 0x2B, A0 = 4, A3 = 7, T0 = 8, T1 = 9, T3 = 11, T5 = 13, T6 = 14, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* data);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define RUNS 8
#define DS 7
static const char* const KN[4] = { "zr", "ld", "lh", "l2" };
static const char* const MN[4] = { "-- ", "use", "lw2", "mov" };
static const char* const FN[3] = { "ram", "ist", "spd" };
static const int NN[DS] = { 1, 2, 3, 5, 6, 7, 9 };
static int n;

static void genK(int k) { code[n++] = I(k == 2 ? 0x29 : SW, A0, k ? T0 : 0, 128); if (k == 3) code[n++] = I(SW, A0, T0, 132); }
static void genF(int f, int m) {
    code[n++] = f == 0 ? I(LW, A0, T0, 0) : f == 1 ? I(LW, T8, T0, 0x1070) : I(LW, T9, T0, 0);
    if (m == 1) code[n++] = R(T0, T0, T5, 0x25);
    if (m == 2) code[n++] = I(LW, A0, 12, 8);
    if (m == 3) { code[n++] = 0; code[n++] = R(T0, 0, T0, 0x21); }
}
static void head(void) {
    for (int i = 0; i < 128; i++) code[i] = 0;
    n = 0;
    code[n++] = I(0x0F, 0, T8, 0x1F80); code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x09, 0, T1, 32); code[n++] = 0;
}
static void tail(void) { code[n++] = I(LHU, T8, A3, 0x1120); code[n++] = 0; code[n++] = R(RA, 0, 0, 0x08); code[n++] = R(A3, V1, V0, 0x23); }
static void genOnce(int k, int m, int f, int g, int d) {
    head();
    code[n++] = I(LHU, T8, V1, 0x1120);
    n = 12; genF(f, m); n += d; genK(k); n += g;
    code[n++] = I(LW, A0, T6, 4); code[n++] = 0; code[n++] = R(T6, T6, T5, 0x25); tail();
}
static void genLoop(int k, int m, int f, int g, int d) {
    head();
    code[n++] = I(LHU, T8, V1, 0x1120);
    n = 16;
    const int top = n;
    genF(f, m); n += d - 1;
    code[n++] = I(0x09, T1, T1, -1);
    if (g == 0) { code[n] = I(0x05, T1, 0, top - n - 1); n++; genK(k); }
    else { genK(k); n += g - 1; code[n] = I(0x05, T1, 0, top - n - 1); n++; code[n++] = 0; }
    n += 4; tail();
}
static void run(uint16_t* lo, uint16_t* cm) {
    uint16_t all[RUNS];
    EnterCriticalSection();
    ip_flush();
    ((Fn)code)(pool + 0x180);
    for (int i = 0; i < RUNS; i++) { for (volatile int z = 0; z < i; z++) {} all[i] = (uint16_t)((Fn)code)(pool + 0x180); }
    ExitCriticalSection();
    int best = 0; *lo = 0xFFFF; *cm = 0;
    for (int i = 0; i < RUNS; i++) { int q = 0; for (int j = 0; j < RUNS; j++) q += all[j] == all[i]; if (all[i] < *lo) *lo = all[i]; if (q > best || (q == best && all[i] < *cm)) { best = q; *cm = all[i]; } }
}

static void row(int l, int k, int m, int f, int g) {
    printf("  %s F %s M %s K %s G %d ", l ? "L" : "O", FN[f], MN[m], KN[k], g);
    for (int d = 0; d < DS; d++) { uint16_t lo, c; if (l) genLoop(k, m, f, g, NN[d]); else genOnce(k, m, f, g, NN[d]); run(&lo, &c); printf(" %d", lo); if (lo != c) printf("/%d", c); }
    printf("\n");
}

int main() {
    printf("\nbus/bus-slotst3\n");
    printf("lw, M, N no-ops, a RAM store K, G no-ops, lw, all cached: cycles at N 1 2 3 5 6 7 9, least[/commonest] of %d. L rows: 32 turns.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    for (int l = 0; l < 2; l++) {
        for (int k = 0; k < 2; k++) for (int g = 0; g < 4; g++) row(l, k, 0, 0, g);
        for (int k = 0; k < 4; k++) for (int m = 0; m < 4; m++) if (!(k < 2 && m == 0) && !(l && k == 3)) row(l, k, m, 0, 1);
        for (int f = 1; f < 3; f++) for (int k = 0; k < 2; k++) row(l, k, 0, f, 1);
    }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-slotst3: Done.\n");
    for (;;) VSync(0);
}
