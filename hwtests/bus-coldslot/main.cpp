/*
 * bus/bus-coldslot - jal f with an access in the delay slot, f not in the cache: what goes first, the access or f's first line? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldret3 (SCPH-1001 = 7001 = 7501-u2): a Timer 2 read in the slot of a call goes behind the fill of the function's first line. Compiled code has a load or a store of an argument there all the time.
 *
 * WHAT IT DOES. Interrupts off, FlushCache, a caller warmed by one lap on a dummy, then f, never run before. The caller: Timer 2 (the start), no-ops, X, jalr f, K in the slot. f, entered at word W of its line:
 *   D no-ops, a reader of K's register (R 1) or a no-op (R 0), Timer 2 (the end), jr ra.
 *   K: --, ist = lw 1F801070h, ram = lw, cd = lbu 1F801803h, sw = sw to RAM, swt = sw to Timer 2's target, sws = sw to the scratchpad.   X: --, sw to RAM.   S: the jalr's word in its line (3: the slot is in the next line).
 *   H 1: f was run once more before, so that it is cached too (the control).
 *   A row: K X H R W, then for S 0 1 2 3 the cycles at D 0 1 2 4 over 8 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldslot`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* f at 0, the caller at 400h, its dummy at 500h, the data at 600h: apart in the cache */
static uint32_t* const code = pool;
static uint32_t* const call = pool + 0x100;
static uint32_t* const dummy = pool + 0x140;
enum { LW = 0x23, LBU = 0x24, LHU = 0x25, SW = 0x2B, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T3 = 11, T5 = 13, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* one, void* two, void* own);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define RUNS 8
#define KS 7
#define DS 4
static const char* const KN[KS] = { "-- ", "ist", "ram", "cd ", "sw ", "swt", "sws" };
static const int DN[DS] = { 0, 1, 2, 4 };

static uint32_t genK(int k) {
    switch (k) {
        case 1: return I(LW, T8, T0, 0x1070);
        case 2: return I(LW, T7, T0, 128);
        case 3: return I(LBU, T8, T0, 0x1803);
        case 4: return I(SW, T7, 0, 128);
        case 5: return I(SW, T8, 0, 0x1128);
        case 6: return I(SW, T9, 0, 0);
    }
    return 0;
}
static void genF(int d, int r, int w) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    int n = w + d;
    code[n++] = r ? R(T0, T0, T5, 0x25) : 0;
    code[n++] = I(LHU, T8, A3, 0x1120);
    code[n++] = 0; code[n++] = R(RA, 0, 0, 0x08);
}
static void genCall(int k, int x, int s) {
    for (int i = 0; i < 64; i++) call[i] = 0;
    call[0] = R(RA, 0, T3, 0x25); call[1] = R(A2, 0, T7, 0x25); call[2] = I(0x0F, 0, T8, 0x1F80); call[3] = I(0x0F, 0, T9, 0x1F80);
    call[4] = I(LHU, T8, V1, 0x1120);
    const int j = 12 + s;
    call[j - 1] = x ? I(SW, T7, 0, 64) : 0;
    call[j] = R(A0, 0, RA, 0x09); call[j + 1] = genK(k);
    call[20] = I(0x05, A0, A1, 4 - 20 - 1); call[21] = R(A1, 0, A0, 0x25);
    call[22] = R(T3, 0, 0, 0x08); call[23] = R(A3, V1, V0, 0x23);
    dummy[0] = R(RA, 0, 0, 0x08); dummy[1] = 0; dummy[2] = 0; dummy[3] = 0;
}

int main() {
    printf("\nbus/bus-coldslot\n");
    printf("jalr f with K in the slot, X before it; f (H 0: never run, H 1: cached) from word W: D no-ops, R 1 a reader of K, Timer 2. For S (the jalr's word) 0 1 2 3: cycles at D 0 1 2 4, least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    for (int h = 0; h < 2; h++) for (int k = 0; k < KS; k++) for (int x = 0; x < 2; x++) for (int r = 0; r < (k >= 1 && k <= 3 ? 2 : 1); r++) for (int w = 0; w < 4; w += h ? 4 : 2) {
        printf("  K %s X %s H %d R %d W %d", KN[k], x ? "sw" : "--", h, r, w);
        for (int s = 0; s < 4; s++) { printf("  S%d", s); for (int di = 0; di < DS; di++) {
            uint16_t all[RUNS], lo = 0xFFFF, c = 0;
            EnterCriticalSection();
            genF(DN[di], r, w); genCall(k, x, s);
            for (int i = 0; i < RUNS; i++) {
                for (volatile int z = 0; z < i; z++) {}
                ip_flush();
                if (h) ((Fn)call)(dummy, code + w, pool + 0x180);
                all[i] = (uint16_t)((Fn)call)(dummy, code + w, pool + 0x180);
            }
            ExitCriticalSection();
            int best = 0;
            for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < lo) lo = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
            printf(" %d", lo); if (lo != c) printf("/%d", c);
        } }
        printf("\n");
    }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-coldslot: Done.\n");
    for (;;) VSync(0);
}
