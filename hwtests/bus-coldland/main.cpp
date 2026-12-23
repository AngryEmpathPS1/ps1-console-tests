/*
 * bus/bus-coldland - a cold function whose last on-die read is still on its way when it returns: does it matter at which word of its line the cached caller goes on? (2026-12-23, the zero-reach session, AngryEmpath's project.)
 *
 * WHY. The same cold code (a lone I_STAT read that a line fill puts off, jr ra) costs a cycle more in hwtests/bus-coldret than in the fuzz host (experiments/zr/rdpos), SCPH-7001 = 7501-u2 in both, and this core is in the same
 * state at both jumps. The fuzz host goes on at word 1 of a cached line, bus-coldret at word 2.
 *
 * WHAT IT DOES. bus-coldret's frame: interrupts off, FlushCache, a cached caller warmed on a dummy function, then the cold function: v1 = Timer 2 at word 8, no-ops to word 16 + W, K, P no-ops, jr ra, a no-op.
 *   The caller goes on at word L of its line: Q no-ops, Timer 2.
 *   K one: lw 1F801070h;  oth: sw 1F801108h (Timer 0's target), lw 1F801070h (another block);  own: sw 1F801108h, lhu 1F801104h (the same block). The store is at word W, the read behind it.
 *   T (cold) / M (warm) K P L Q : the cycles for W 0 1 2 3 over 10 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * FORECAST (before any run). H-land: L 1 is a cycle less than L 0, 2, 3 where the read was put off, for every K. H-reg: L does not matter; the fuzz host's own way out does. Guess: H-land.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldland --quiet=6000`.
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
static const char* const KN[3] = { "one", "oth", "own" };

static void genCode(int k, int p, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    if (k) code[n++] = I(SW, T9, 0, 0x1108);
    code[n++] = k == 2 ? I(LHU, T9, T0, 0x1104) : I(LW, T9, T0, 0x1070);
    for (int i = 0; i < p; i++) code[n++] = 0;
    code[n++] = R(RA, 0, 0, 0x08);
    while (n < 64) code[n++] = 0;
}
/* the caller: one loop over the dummy and then the code, so that the code returns into cached lines */
static void genCall(int land, int q) {
    int n = 0;
    call[n++] = R(RA, 0, T3, 0x25); call[n++] = R(A2, 0, T7, 0x25); call[n++] = I(0x0F, 0, T8, 0x1F80); call[n++] = 0;
    while (((n + 2) & 3) != land) call[n++] = 0;
    const int top = n;
    call[n++] = R(A0, 0, RA, 0x09); call[n++] = 0;
    for (int i = 0; i < q; i++) call[n++] = 0;
    call[n++] = I(LHU, T8, A3, 0x1120); call[n++] = 0;
    call[n] = I(0x05, A0, A1, top - n - 1); n++; call[n++] = R(A1, 0, A0, 0x25);
    call[n++] = R(T3, 0, 0, 0x08); call[n++] = R(A3, V1, V0, 0x23);
    while (n < 48) call[n++] = 0;
}

#define RUNS 10
static uint16_t lo[2][3][4][4][3][4], hi[2][3][4][4][3][4];

int main() {
    printf("\nbus/bus-coldland\n");
    printf("K, P no-ops, jr ra back to word L of a line of a cached caller: Q no-ops, Timer 2; cold (T) and warm (M), K at word W 0 1 2 3; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n");
    printf("dummy at %03x, pool at %03x\n\n", (unsigned)((uint32_t)cr_dummy & 0xFFF), (unsigned)((uint32_t)pool & 0xFFF));
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int m = 0; m < 2; m++) for (int k = 0; k < 3; k++) for (int p = 0; p < 4; p++) for (int x = 0; x < 4; x++) for (int q = 0; q < 3; q++) for (int w = 0; w < 4; w++) {
        genCode(k, p, w); genCall(x, q);
        ip_flush();
        uint16_t l = 0xFFFF, c = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int z = 0; z < i; z++) {}
            if (!m) ip_flush(); else ((Fn)call)((void*)cr_dummy, code, pool + 0x180);
            all[i] = (uint16_t)((Fn)call)((void*)cr_dummy, code, pool + 0x180);
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < l) l = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
        lo[m][k][p][x][q][w] = l; hi[m][k][p][x][q][w] = c;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int m = 0; m < 2; m++) for (int k = 0; k < 3; k++) for (int p = 0; p < 4; p++) for (int x = 0; x < 4; x++) for (int q = 0; q < 3; q++) {
        printf("  %s K %s P %d L %d Q %d ", m ? "M" : "T", KN[k], p, x, q);
        for (int w = 0; w < 4; w++) { const int a = lo[m][k][p][x][q][w], b = hi[m][k][p][x][q][w]; if (a == b) printf(" %d", a); else printf(" %d/%d", a, b); }
        printf("\n");
    }
    printf("\nbus/bus-coldland: Done.\n");
    for (;;) VSync(0);
}
