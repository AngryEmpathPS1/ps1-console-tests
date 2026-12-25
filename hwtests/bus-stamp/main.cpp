/*
 * bus/bus-stamp - WHEN an on-die store of the value a load just brought in lands, against a store of any other register, all cached (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. ps1-tests dma/chopping starts DMA2 with lw ; jal ; addiu ; sw of the loaded value. The emulator gave that store a head start of a cycle (land_busw2) and six rows came out a cycle short of the consoles; hwtests/bus-stval, which has such a store, read the same with
 * and without the head start: the read behind the store waits for it, and the wait hides the cycle. Here the store stamps its own time: it goes to Timer 2 and restarts it, and a read long after shows how long ago that was.
 *
 * WHAT IT DOES. Interrupts off, FlushCache, everything run once and then timed: Timer 1, no-ops, the load L, the store S H instructions behind it, D no-ops, a read of Timer 2, Timer 1. Every value stored is 0.
 *   S: cnt = sh Timer 2's count (1F801120h), mod = sh Timer 2's mode (1F801124h).   L: ram = lw RAM, pad = lw the scratchpad, die = lhu Timer 1's target (1F801118h), -- = none.   V: val = the store stores the loaded register, oth = another one (0 as well).
 *   H 1 2 3 4 5: 0 to 4 instructions between them (H 1 is the load's delay slot: the old value goes out, 0 as well).
 *   At D 8 9 10 12: Timer 2 as read, then after the bar Timer 1's cycles from end to end, over 8 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * READING IT: the left half counts from the store, so a store that lands a cycle EARLIER reads one MORE there. If a store of the loaded value has no head start, V val reads one LESS than V oth from H 3 on.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-stamp`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* the code at 0, the data at 600h */
static uint32_t* const code = pool;
enum { LW = 0x23, LHU = 0x25, SH = 0x29, A0 = 4, A3 = 7, T0 = 8, T3 = 11, T4 = 12, T5 = 13, T8 = 24, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* data);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int sa, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | ((uint32_t)sa << 6) | (uint32_t)f; }
#define RUNS 8
static const int DN[4] = { 8, 9, 10, 12 };
static const char* const SN[2] = { "cnt", "mod" };
static const char* const LN[4] = { "-- ", "ram", "pad", "die" };
static int n;
/* s: 0 count, 1 mode; l: 0 none, 1 RAM, 2 scratchpad, 3 on-die; v: 1 the store stores the loaded register */
static void gen(int s, int l, int v, int h, int d) {
    for (int i = 0; i < 128; i++) code[i] = 0;
    const int r = v ? T3 : T4;
    code[0] = I(0x0F, 0, T8, 0x1F80); code[1] = I(0x09, 0, T3, 0); code[2] = I(0x09, 0, T4, 0);
    code[8] = I(LHU, T8, V1, 0x1110);
    if (l) code[24 - h] = l == 1 ? I(LW, A0, r, 256) : l == 2 ? I(LW, T8, r, 0) : I(LHU, T8, r, 0x1118);
    code[24] = I(SH, T8, T3, s ? 0x1124 : 0x1120);
    n = 25 + d; code[n++] = I(LHU, T8, T0, 0x1120); code[n++] = 0; code[n++] = R(T0, T0, T5, 0, 0x25);
    code[n++] = I(LHU, T8, A3, 0x1110); code[n++] = 0; code[n++] = R(A3, V1, V0, 0, 0x23); code[n++] = I(0x0C, V0, V0, 0xFFFF);
    code[n++] = R(0, T0, T0, 16, 0x00); code[n++] = R(RA, 0, 0, 0, 0x08); code[n++] = R(V0, T0, V0, 0, 0x25);
}
static void pick(const uint16_t* a, uint16_t* lo, uint16_t* cm) {
    int best = 0; *lo = 0xFFFF; *cm = 0;
    for (int i = 0; i < RUNS; i++) { int q = 0; for (int j = 0; j < RUNS; j++) q += a[j] == a[i]; if (a[i] < *lo) *lo = a[i]; if (q > best || (q == best && a[i] < *cm)) { best = q; *cm = a[i]; } }
}
static void run(uint16_t out[4]) {
    uint16_t st[RUNS], all[RUNS];
    EnterCriticalSection();
    ip_flush();
    ((Fn)code)(pool + 0x180);
    for (int i = 0; i < RUNS; i++) { for (volatile int z = 0; z < i; z++) {} const uint32_t w = ((Fn)code)(pool + 0x180); st[i] = (uint16_t)(w >> 16); all[i] = (uint16_t)w; }
    ExitCriticalSection();
    pick(st, &out[0], &out[1]); pick(all, &out[2], &out[3]);
}
static void row(int s, int l, int v, int h) {
    uint16_t o[4][4];
    for (int d = 0; d < 4; d++) { gen(s, l, v, h, DN[d]); run(o[d]); }
    printf("  S %s L %s V %s H %d ", SN[s], LN[l], l == 0 ? "-- " : v ? "val" : "oth", h);
    for (int k = 0; k < 4; k += 2) { if (k) printf(" |"); for (int d = 0; d < 4; d++) { printf(" %d", o[d][k]); if (o[d][k] != o[d][k + 1]) printf("/%d", o[d][k + 1]); } }
    printf("\n");
}

int main() {
    printf("\nbus/bus-stamp\n");
    printf("A load L, a store S to Timer 2 of its value or another H instructions behind, D no-ops, Timer 2 read: its count at D 8 9 10 12 | the whole, least[/commonest] of %d.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    for (int i = 0; i < 128; i++) pool[0x180 + i] = 0;
    *(volatile uint32_t*)0x1F800000 = 0;
    const uint16_t prevT1 = initTimer(1, 0), prevT2 = initTimer(2, 0);
    *(volatile uint16_t*)0x1F801118 = 0;
    for (int s = 0; s < 2; s++) { row(s, 0, 0, 2); for (int l = 1; l < 4; l++) for (int v = 0; v < 2; v++) for (int h = 1; h < 6; h++) row(s, l, v, h); }
    restoreTimer(1, prevT1); restoreTimer(2, prevT2);
    printf("\nbus/bus-stamp: Done.\n");
    for (;;) VSync(0);
}
