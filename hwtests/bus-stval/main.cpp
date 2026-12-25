/*
 * bus/bus-stval - a store of the value a load brought in, against a store of any other register, to RAM, an on-die register, the SPU and the CD, all cached (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-slotst4 (SCPH-1001 = 7001 = 9001): a RAM store 3 or more instructions behind a load starts a cycle early, but not when it stores the loaded value. The emulator has that head start in four copies (RAM, on-die, SPU, CD) and only RAM's was measured:
 * no store in hwtests/spu-wqread, -wqread3 or -wqland stores a register that was loaded, and no RAM load stands ahead of one.
 *
 * WHAT IT DOES. Interrupts off, FlushCache, everything run once and then timed: Timer 2, no-ops, the load L, the store S H instructions behind it, D no-ops, a read of the same place and an instruction that uses it, Timer 2. Every value is 0.
 *   S: ram = sw, die = sw DMA0 MADR (1F801080h), spu = sh voice 23's volume (1F801D70h), cd = sb the CD's index register (1F801800h).   the read: ram lw of another word of the block, die lw DMA0 MADR, spu lhu SPUSTAT, cd lbu 1F801800h.
 *   L: ram = lw RAM (another 256-byte block), die = lhu Timer 1's target (1F801118h), -- = none.   V: val = the store stores the loaded register, oth = another one (0 as well).   H 2 3 4 5.
 *   Cycles at D 0 1 2 3 4 over 8 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-stval`.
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
static const int LBU = 0x24, SH = 0x29, SB = 0x28, T4 = 12;
static const char* const SN[4] = { "ram", "die", "spu", "cd " };
static int n;
static uint32_t st(int s, int r) { return s == 0 ? I(SW, A0, r, 128) : s == 1 ? I(SW, T8, r, 0x1080) : s == 2 ? I(SH, T8, r, 0x1D70) : I(SB, T8, r, 0x1800); }
static uint32_t rd(int s) { return s == 0 ? I(LW, A0, T0, 0) : s == 1 ? I(LW, T8, T0, 0x1080) : s == 2 ? I(LHU, T8, T0, 0x1DAE) : I(LBU, T8, T0, 0x1800); }
/* l: 0 none, 1 RAM, 2 on-die; v: 1 the store stores the loaded register */
static void gen(int s, int l, int v, int h, int d) {
    for (int i = 0; i < 128; i++) code[i] = 0;
    code[0] = I(0x0F, 0, T8, 0x1F80); code[1] = I(0x09, 0, T3, 0); code[2] = I(0x09, 0, T4, 0);
    code[8] = I(LHU, T8, V1, 0x1120);
    if (l) code[24 - h] = l == 1 ? I(LW, A0, v ? (int)T3 : T4, 256) : I(LHU, T8, v ? (int)T3 : T4, 0x1118);
    code[24] = st(s, T3);
    n = 25 + d; code[n++] = rd(s); code[n++] = 0; code[n++] = R(T0, T0, T5, 0x25);
    code[n++] = I(LHU, T8, A3, 0x1120); code[n++] = 0; code[n++] = R(RA, 0, 0, 0x08); code[n++] = R(A3, V1, V0, 0x23);
}
static void run(uint16_t* lo, uint16_t* cm);
static void row(int s, int l, int v, int h) {
    printf("  S %s L %s V %s H %d ", SN[s], l == 0 ? "-- " : l == 1 ? "ram" : "die", l == 0 ? "-- " : v ? "val" : "oth", h);
    for (int d = 0; d < DS; d++) { uint16_t lo, c; gen(s, l, v, h, d); run(&lo, &c); printf(" %d", lo); if (lo != c) printf("/%d", c); }
    printf("\n");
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
    printf("\nbus/bus-stval\n");
    printf("A load L, a store S of its value or another H instructions behind, D no-ops, a read there: cycles at D 0 1 2 3 4, least[/commonest] of %d.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    for (int i = 0; i < 128; i++) pool[0x180 + i] = 0;
    *(volatile uint16_t*)0x1F801118 = 0;
    const uint16_t prevT2 = initTimer(2, 0);
    for (int s = 0; s < 4; s++) { row(s, 0, 0, 2); for (int l = 1; l < 3; l++) for (int v = 0; v < 2; v++) for (int h = 2; h < 6; h++) row(s, l, v, h); }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-stval: Done.\n");
    for (;;) VSync(0);
}
