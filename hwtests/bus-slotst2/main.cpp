/*
 * bus/bus-slotst2 - a RAM store in a taken jump's delay slot behind a load still on its way: the load's own value, or another? All cached. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-slotst (SCPH-1001 = 7001 = 7501-u2): a store of 0 in the slot is no later than one in straight code, the load before it used at once. hwtests/cpu-store-load2's copy loop (five consoles): lw v0, three
 * addiu, bne, sw v0 in the slot is most of a cycle a turn dearer than that. Which of the two makes the difference: the value, or the load that has not come back?
 *
 * WHAT IT DOES. Interrupts off, FlushCache, everything run once and then timed.
 *   L rows: 32 turns of [lw t0 (RAM), N no-ops, the count, the branch, its slot].   O rows: once, Timer 2, a store to RAM (S 1) or a no-op (S 0), lw t0, N no-ops, the branch, its slot, then lw, its reader, Timer 2.
 *   K (the store, to RAM): zr = of $0, ld = of t0, the loaded value, us = of $0, t0 read by an instruction right before the branch.   P: slot = in the slot, bef = right before the branch, a no-op in the slot;
 *   str (O only) = no branch at all.
 *   A row: cycles at N 0 1 2 3 4 5 6 over 8 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-slotst2`.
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
static const char* const KN[3] = { "zr", "ld", "us" };
static const char* const PN[3] = { "slot", "bef ", "str " };
static int n;

static uint32_t genK(int k) { return I(SW, A0, k == 1 ? T0 : 0, 128); }
static void head(void) {
    for (int i = 0; i < 128; i++) code[i] = 0;
    n = 0;
    code[n++] = I(0x0F, 0, T8, 0x1F80); code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x09, 0, T1, 32); code[n++] = 0;
}
static void tail(void) { code[n++] = I(LHU, T8, A3, 0x1120); code[n++] = 0; code[n++] = R(RA, 0, 0, 0x08); code[n++] = R(A3, V1, V0, 0x23); }
static void genOnce(int k, int p, int st, int d) {
    head();
    code[n++] = I(LHU, T8, V1, 0x1120);
    n = 12;
    code[n++] = st ? I(SW, A0, 0, 64) : 0;
    code[n++] = I(LW, A0, T0, 0);
    n += d;
    if (k == 2) code[n++] = R(T0, T0, T5, 0x25);
    if (p == 1) code[n++] = genK(k);
    if (p == 2) { code[n++] = 0; code[n++] = genK(k); }
    else { code[n] = I(0x04, 0, 0, 32 - n - 1); n++; code[n++] = p == 0 ? genK(k) : 0; n = 32; }
    code[n++] = I(LW, A0, T6, 4); code[n++] = 0; code[n++] = R(T6, T6, T5, 0x25); tail();
}
static void genLoop(int k, int p, int, int d) {
    head();
    code[n++] = I(LHU, T8, V1, 0x1120);
    n = 16;
    const int top = n;
    code[n++] = I(LW, A0, T0, 0);
    n += d;
    code[n++] = I(0x09, T1, T1, -1);
    if (k == 2) code[n++] = R(T0, T0, T5, 0x25);
    if (p == 1) code[n++] = genK(k);
    code[n] = I(0x05, T1, 0, top - n - 1); n++;
    code[n++] = p == 0 ? genK(k) : 0;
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

int main() {
    printf("\nbus/bus-slotst2\n");
    printf("lw, N no-ops, a taken branch with a RAM store K at P, all cached: cycles at N 0 1 2 3 4 5 6, least[/commonest] of %d. L rows: 32 turns.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    for (int l = 0; l < 2; l++) for (int st = 0; st < (l ? 1 : 2); st++) for (int k = 0; k < 3; k++) for (int p = 0; p < (l ? 2 : 3); p++) {
        printf("  %s S %d K %s P %s ", l ? "L" : "O", st, KN[k], PN[p]);
        for (int d = 0; d < DS; d++) { uint16_t lo, c; if (l) genLoop(k, p, st, d); else genOnce(k, p, st, d); run(&lo, &c); printf(" %d", lo); if (lo != c) printf("/%d", c); }
        printf("\n");
    }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-slotst2: Done.\n");
    for (;;) VSync(0);
}
