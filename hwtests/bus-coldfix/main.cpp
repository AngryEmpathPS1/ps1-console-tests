/*
 * bus/bus-coldfix - the cycle a run of line fills costs once: where in the run is it, and does a wait for a read swallow it? (2026-12-23, the zero-reach session, AngryEmpath's project.)
 *
 * WHY. A run of fills that does not begin in a load's stall costs a cycle more, once (hwtests/seq-miss2, miss-grid; STATUS v0.377.80). This core charges it at the run's END. experiments/zr/rdst: a Timer 2 read inside cold code
 * samples a cycle earlier than this core (80 of 80, SCPH-7001 = 7501-u2). With that and the cycle at the run's START, bus-coldland2 is exact, but bus-coldret's rows whose caller waits for the read (X use) come out a cycle long.
 *
 * WHAT IT DOES. bus-coldret's cold function (Timer 2 at word 8 into v1, the read K at word 16 + W, P no-ops, jr ra), a cached caller with its own Timer 2 read before the call: frame A right before the jalr (the run begins in its
 * stall: no such cycle), frame B with 6 no-ops between (it does not). After the return: Q no-ops, X (-- : nothing; use: or t5, t0, t0), Timer 2.
 *   A/B K X P Q : for W 0 1 2 3 the sample inside, then the closing one, both less the caller's first; cold, the least of 10 runs, each started later against the DRAM refresh.
 * FORECAST (before any run). A: the inside sample a cycle under this core's. B less A: 7 inside (6 no-ops and the cycle), 7 at the close with X --.
 *   Close with X use: H-swallow: 6 (the wait for the read's end swallows the cycle), A's as this core. H-long: 7, and A's a cycle under this core's (the wait was fitted a cycle long on the late sample). Guess: H-long.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldfix --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define RUNS 10
extern "C" { void ip_flush(void); void cr_dummy(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.balign 16\n.global cr_dummy\ncr_dummy:\n  jr $ra\n  nop\n  nop\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* the cold function at 0, the caller at 400h, the data at 600h: apart in the cache; the dummy is wherever the linker put it (16 bytes, checked) */
static uint32_t* const code = pool;
static uint32_t* const call = pool + 0x100;
enum { LW = 0x23, LBU = 0x24, LHU = 0x25, SW = 0x2B, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T3 = 11, T6 = 14, T4 = 12, T5 = 13, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* dummy, void* code, void* own);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
static const char* const KN[3] = { "ist", "ram", "cd " };
static const char* const XN[2] = { "-- ", "use" };

static void genCode(int k, int p, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = k == 0 ? I(LW, T9, T0, 0x1070) : k == 1 ? I(LW, T7, T0, 0) : I(LBU, T9, T0, 0x1803);
    for (int i = 0; i < p; i++) code[n++] = 0;
    code[n++] = R(RA, 0, 0, 0x08);
    while (n < 64) code[n++] = 0;
}
/* the caller: one loop over the dummy and then the code, so that the code returns into cached lines */
static void genCall(int f, int x, int q) {
    int n = 0;
    call[n++] = R(RA, 0, T3, 0x25); call[n++] = R(A2, 0, T7, 0x25); call[n++] = I(0x0F, 0, T8, 0x1F80); call[n++] = 0;
    const int top = n;
    call[n++] = I(LHU, T8, T6, 0x1120); for (int i = 0; i < 6 * f; i++) call[n++] = 0;
    call[n++] = R(A0, 0, RA, 0x09); call[n++] = 0;
    for (int i = 0; i < q; i++) call[n++] = 0;
    if (x == 1) call[n++] = R(T0, T0, T5, 0x25);
    call[n++] = I(LHU, T8, A3, 0x1120); call[n++] = 0;
    call[n] = I(0x05, A0, A1, top - n - 1); n++; call[n++] = R(A1, 0, A0, 0x25);
    call[n++] = R(A3, T6, A3, 0x23); call[n++] = R(V1, T6, V1, 0x23); call[n++] = I(0x0C, A3, A3, 0xFF); call[n++] = I(0x0C, V1, V1, 0xFF); call[n++] = ((uint32_t)V1 << 16) | ((uint32_t)V1 << 11) | (8u << 6);
    call[n++] = R(T3, 0, 0, 0x08); call[n++] = R(A3, V1, V0, 0x25);
    while (n < 64) call[n++] = 0;
}

#define RUNS 10
static uint8_t in[2][3][2][2][2][4], cl[2][3][2][2][2][4];

int main() {
    printf("\nbus/bus-coldfix\n");
    printf("A cold function with Timer 2 at word 8 and a read K at word 16 + W, P no-ops, jr ra; the caller: Q no-ops, X, Timer 2. Frame A: the caller's first Timer 2 read right before the call; B: 6 no-ops between.\n");
    printf("For W 0 1 2 3: the sample inside / the closing one, less the caller's first; cold, the least of %d runs. No assertions - compare against your emulator.\n", RUNS);
    printf("dummy at %03x, pool at %03x\n\n", (unsigned)((uint32_t)cr_dummy & 0xFFF), (unsigned)((uint32_t)pool & 0xFFF));
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int f = 0; f < 2; f++) for (int k = 0; k < 3; k++) for (int x = 0; x < 2; x++) for (int p = 0; p < 2; p++) for (int q = 0; q < 2; q++) for (int w = 0; w < 4; w++) {
        genCode(k, 2 * p, w); genCall(f, x, 2 * q);
        ip_flush();
        uint32_t a = 0xFF, b = 0xFF;
        for (int i = 0; i < RUNS; i++) {
            for (volatile int z = 0; z < i; z++) {}
            ip_flush();
            const uint32_t r = ((Fn)call)((void*)cr_dummy, code, pool + 0x180);
            if ((r >> 8 & 0xFF) < a) a = r >> 8 & 0xFF;
            if ((r & 0xFF) < b) b = r & 0xFF;
        }
        in[f][k][x][p][q][w] = a; cl[f][k][x][p][q][w] = b;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int f = 0; f < 2; f++) for (int k = 0; k < 3; k++) for (int x = 0; x < 2; x++) for (int p = 0; p < 2; p++) for (int q = 0; q < 2; q++) {
        printf("  %s K %s X %s P %d Q %d ", f ? "B" : "A", KN[k], XN[x], 2 * p, 2 * q);
        for (int w = 0; w < 4; w++) printf(" %d %d ", in[f][k][x][p][q][w], cl[f][k][x][p][q][w]);
        printf("\n");
    }
    printf("\nbus/bus-coldfix: Done.\n");
    for (;;) VSync(0);
}
