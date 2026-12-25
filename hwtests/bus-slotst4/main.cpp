/*
 * bus/bus-slotst4 - a RAM store in a branch's delay slot, then a RAM load, all cached: does it take the branch, and does the store's value matter? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/warm-raloop (SCPH-7001 = 9001): the BIOS's sw ra in a taken jump's slot, then lw ra, is a cycle shorter than the emulator has it. hwtests/bus-slotst had the taken slot against straight code; it did not have a branch that is NOT
 * taken, nor a store of a value loaded just before (the copy loop the emulator's late cycle came from).
 *
 * WHAT IT DOES. Interrupts off, FlushCache, everything run once and then timed: Timer 2, no-ops, the branch and its slot, D no-ops, A and an instruction that uses it, Timer 2.
 *   P: tk = beq taken, nt = bne not taken, j = j, jr = jr, str = no branch at all, the store where the slot was.   A: -- = nothing, ram = lw of another word of the store's block.
 *   K in the slot: -- = a no-op, sw0 = sw $zero, v2 v3 v4 v5 = sw of the register a lw 2 3 4 5 instructions before it loads.
 *   Cycles at D 0 1 2 3 4 over 8 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-slotst4`.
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
static const char* const KN[6] = { "-- ", "sw0", "v2 ", "v3 ", "v4 ", "v5 " };
static const char* const PN[5] = { "tk ", "nt ", "j  ", "jr ", "str" };
static const char* const AN[2] = { "-- ", "ram" };
static int n;

static uint32_t genK(int k) { return k == 0 ? 0 : k == 1 ? I(SW, A0, 0, 128) : I(SW, A0, T3, 128); }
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
    const uint32_t to = (uint32_t)(code + 28);
    code[n++] = I(0x0F, 0, T6, to >> 16); code[n++] = I(0x0D, T6, T6, to); code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T8, V1, 0x1120);
    n = 19;   /* the branch at 19, its slot at 20 */
    if (k >= 2) code[20 - k] = I(LW, A0, T3, 256);
    code[n] = p == 0 ? I(0x04, 0, 0, 28 - n - 1) : p == 1 ? I(0x05, 0, 0, 28 - n - 1) : p == 2 ? (0x08000000u | ((to >> 2) & 0x03FFFFFFu)) : p == 3 ? R(T6, 0, 0, 0x08) : 0; n++;
    code[n++] = genK(k);
    if (p != 1 && p != 4) n = 28;
    n += d; genA(a); tail();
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
    printf("\nbus/bus-slotst4\n");
    printf("A RAM store K in the slot of a branch P, D no-ops, A and its reader, all cached: cycles at D 0 1 2 3 4, least[/commonest] of %d.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    for (int a = 0; a < 2; a++) for (int k = 0; k < 6; k++) for (int p = 0; p < 5; p++) {
        printf("  A %s K %s P %s ", AN[a], KN[k], PN[p]);
        for (int d = 0; d < DS; d++) { uint16_t lo, c; genOnce(k, p, a, d); run(&lo, &c); printf(" %d", lo); if (lo != c) printf("/%d", c); }
        printf("\n");
    }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-slotst4: Done.\n");
    for (;;) VSync(0);
}
