/*
 * bus/bus-coldland2 - bus-coldland's put-off read under six frames: what in the frame makes the return a cycle longer than on the fuzz host? (2026-12-23, the zero-reach session, AngryEmpath's project.)
 *
 * WHY. A cold I_STAT read that a line fill puts off, then jr ra: the closing Timer 2 read comes at the read's end + 1 on the fuzz host (experiments/zr/rdpos, rdpre), at its end + 2 here and in bus-coldret (SCPH-7001 = 7501-u2).
 * The word the caller goes on at (bus-coldland) and what is in front of the read in the cold code (rdpre) do not matter.
 *
 * WHAT IT DOES. bus-coldland's frame, one read (lw 1F801070h) at word W, P no-ops, jr ra; the caller goes on at word L (1 and 2), Timer 2 at once. The frames F:
 *   0 as bus-coldland;  1 the start read in the cached caller, right before the jalr, as the fuzz host has it (so the numbers are longer by the way in);  2 a wait of 400 loops in the caller before the jalr;
 *   3 the cold function 300h further on;  4 the fuzz host's I/O writes first (MDEC reset, Timer 0 and 1 modes and targets 0, I_MASK and I_STAT 0);  5 all of 1 - 4.
 *   T (cold) / M (warm) F P L : the cycles for W 0 1 2 3 over 10 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * FORECAST (before any run). The put-off cells (W 2 and 3) of one frame lose a cycle against frame 0, its other cells none: guess 1. If none does, not even 5, what is left is the code of the caller itself.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldland2 --quiet=6000`.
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
enum { LW = 0x23, LBU = 0x24, LHU = 0x25, SW = 0x2B, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T3 = 11, T4 = 12, T5 = 13, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* dummy, void* code, void* own);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }

static void genCode(int f, int p, int w) {
    int n = 0;
    uint32_t* const code = pool + (f == 3 || f == 5 ? 0xC0 : 0);
    code[n++] = I(0x0F, 0, T9, 0x1F80);
    while (n < 8) code[n++] = 0;
    code[n++] = f == 1 || f == 5 ? 0 : I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = I(LW, T9, T0, 0x1070);
    for (int i = 0; i < p; i++) code[n++] = 0;
    code[n++] = R(RA, 0, 0, 0x08);
    while (n < 64) code[n++] = 0;
}
/* the caller: one loop over the dummy and then the code, so that the code returns into cached lines */
static void genCall(int f, int land) {
    const int wait = f == 2 || f == 5, own = f == 1 || f == 5;
    int n = 0;
    call[n++] = R(RA, 0, T3, 0x25); call[n++] = R(A2, 0, T7, 0x25); call[n++] = I(0x0F, 0, T8, 0x1F80); call[n++] = 0;
    while (((n + 2 + (wait ? 4 : 0) + own) & 3) != land) call[n++] = 0;
    const int top = n;
    if (wait) { call[n++] = I(0x09, 0, T4, 400); call[n++] = I(0x09, T4, T4, -1); call[n++] = I(0x05, T4, 0, -2); call[n++] = 0; }
    if (own) call[n++] = I(LHU, T8, V1, 0x1120);
    call[n++] = R(A0, 0, RA, 0x09); call[n++] = 0;
    call[n++] = I(LHU, T8, A3, 0x1120); call[n++] = 0;
    call[n] = I(0x05, A0, A1, top - n - 1); n++; call[n++] = R(A1, 0, A0, 0x25);
    call[n++] = R(T3, 0, 0, 0x08); call[n++] = R(A3, V1, V0, 0x23);
    while (n < 48) call[n++] = 0;
}

#define RUNS 10
static uint16_t lo[2][6][4][2][4], hi[2][6][4][2][4];

int main() {
    printf("\nbus/bus-coldland2\n");
    printf("Frame F: an I_STAT read, P no-ops, jr ra back to word L of a line of a cached caller, Timer 2; cold (T) and warm (M), the read at word W 0 1 2 3; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n");
    printf("dummy at %03x, pool at %03x\n\n", (unsigned)((uint32_t)cr_dummy & 0xFFF), (unsigned)((uint32_t)pool & 0xFFF));
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int m = 0; m < 2; m++) for (int f = 0; f < 6; f++) for (int p = 0; p < 4; p++) for (int x = 0; x < 2; x++) for (int w = 0; w < 4; w++) {
        genCode(f, p, w); genCall(f, 1 + x);
        uint32_t* const code = pool + (f == 3 || f == 5 ? 0xC0 : 0);
        ip_flush();
        uint16_t l = 0xFFFF, c = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int z = 0; z < i; z++) {}
            if (f >= 4) { *(volatile uint32_t*)0x1F801824 = 0x80000000u; *(volatile uint32_t*)0x1F801074 = 0; *(volatile uint32_t*)0x1F801070 = 0; *(volatile uint32_t*)0x1F801104 = 0; *(volatile uint32_t*)0x1F801114 = 0; *(volatile uint32_t*)0x1F801108 = 0; *(volatile uint32_t*)0x1F801118 = 0; }
            if (!m) ip_flush(); else ((Fn)call)((void*)cr_dummy, code, pool + 0x180);
            all[i] = (uint16_t)((Fn)call)((void*)cr_dummy, code, pool + 0x180);
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < l) l = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
        lo[m][f][p][x][w] = l; hi[m][f][p][x][w] = c;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int m = 0; m < 2; m++) for (int f = 0; f < 6; f++) for (int p = 0; p < 4; p++) for (int x = 0; x < 2; x++) {
        printf("  %s F %d P %d L %d ", m ? "M" : "T", f, p, 1 + x);
        for (int w = 0; w < 4; w++) { const int a = lo[m][f][p][x][w], b = hi[m][f][p][x][w]; if (a == b) printf(" %d", a); else printf(" %d/%d", a, b); }
        printf("\n");
    }
    printf("\nbus/bus-coldland2: Done.\n");
    for (;;) VSync(0);
}
