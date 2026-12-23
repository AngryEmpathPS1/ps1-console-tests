/*
 * bus/bus-slotst - a store in a taken jump's delay slot, all of it cached: is it a cycle later than one before the jump, and for whom? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/cpu-store-load (SCPH-5501, PSone): a copy loop with its store in the branch's slot is a cycle a turn dearer, a RAM load at the loop's head. hwtests/bus-coldslot2 (SCPH-1001 = 7001 = 7501-u2): the same store
 * before a Timer 2 read, run once, is not. Is the cycle the RAM load's, or the loop's?
 *
 * WHAT IT DOES. Interrupts off, FlushCache, everything run once and then timed: Timer 2, no-ops, the jump, D no-ops, A and an instruction that uses it, Timer 2.
 *   K (the store): --, sw = to RAM, swt = to Timer 2's target, gp0 = 0 to 1F801810h (a no-op command), sws = to the scratchpad.   P: slot = in the jump's delay slot, bef = right before the jump, a no-op in the slot,
 *   str = no jump at all, the store where the slot was.   A: -- = nothing (two no-ops), ram = lw, ist = lw 1F801070h.
 *   A row: cycles at D 0 1 2 3 4 over 8 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 *   L rows: a loop of 32 turns, [A at the head, use, D no-ops, bne, slot] with K in the slot or right before the bne: the cycles for the 32 turns, least / commonest.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-slotst`.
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
#define DS 5
static const char* const KN[5] = { "-- ", "sw ", "swt", "gp0", "sws" };
static const char* const PN[3] = { "slot", "bef ", "str " };
static const char* const AN[3] = { "-- ", "ram", "ist" };
static int n;

static uint32_t genK(int k) {
    switch (k) {
        case 1: return I(SW, A0, 0, 128);
        case 2: return I(SW, T8, 0, 0x1128);
        case 3: return I(SW, T8, 0, 0x1810);
        case 4: return I(SW, T9, 0, 0);
    }
    return 0;
}
static void genA(int a) {
    code[n++] = a == 1 ? I(LW, A0, T0, 0) : a == 2 ? I(LW, T8, T0, 0x1070) : 0;
    code[n++] = 0;
    code[n++] = R(T0, T0, T5, 0x25);
}
static void head(void) {
    for (int i = 0; i < 128; i++) code[i] = 0;
    n = 0;
    code[n++] = I(0x0F, 0, T8, 0x1F80); code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x09, 0, T1, 32); code[n++] = 0;
}
static void tail(void) { code[n++] = I(LHU, T8, A3, 0x1120); code[n++] = 0; code[n++] = R(RA, 0, 0, 0x08); code[n++] = R(A3, V1, V0, 0x23); }
static void genOnce(int k, int p, int a, int d) {
    head();
    code[n++] = I(LHU, T8, V1, 0x1120);
    n = 15;
    code[n++] = p == 1 ? genK(k) : 0;
    if (p == 2) { code[n++] = 0; code[n++] = genK(k); }
    else { code[n] = I(0x04, 0, 0, 24 - n - 1); n++; code[n++] = p == 0 ? genK(k) : 0; n = 24; }
    n += d; genA(a); tail();
}
static void genLoop(int k, int p, int a, int d) {
    head();
    code[n++] = I(LHU, T8, V1, 0x1120);
    n = 16;
    const int top = n;
    genA(a); n += d;
    code[n++] = I(0x09, T1, T1, -1);
    code[n++] = 0;
    code[n++] = p == 1 ? genK(k) : 0;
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
    printf("\nbus/bus-slotst\n");
    printf("A store K at place P round a taken branch, D no-ops, A and its reader, all cached: cycles at D 0 1 2 3 4, least[/commonest] of %d. L rows: 32 turns of the same as a loop.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    for (int l = 0; l < 2; l++) for (int a = 0; a < 3; a++) for (int k = 0; k < 5; k++) for (int p = 0; p < (k == 0 ? 1 : l ? 2 : 3); p++) {
        printf("  %s A %s K %s P %s ", l ? "L" : "O", AN[a], KN[k], PN[p]);
        for (int d = 0; d < DS; d++) { uint16_t lo, c; if (l) genLoop(k, p, a, d); else genOnce(k, p, a, d); run(&lo, &c); printf(" %d", lo); if (lo != c) printf("/%d", c); }
        printf("\n");
    }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-slotst: Done.\n");
    for (;;) VSync(0);
}
