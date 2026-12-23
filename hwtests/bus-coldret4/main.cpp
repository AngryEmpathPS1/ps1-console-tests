/*
 * bus/bus-coldret4 - the 10 cycles of a store at a cached line's end on lap two of a loop: which lap's store makes them, which lap pays, and is anything fetched again? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldret2, -coldret3 (SCPH-1001 = 7001 = 7501-u2): sw at the caller's line's last word, a Timer 2 read at the next line's word 0: 10 cycles more on lap two, not after the caller has left its loop and
 * come back. hwtests/bus-lostline, 2, 3: nothing is missing from the cache once the loop is left, and the pair costs nothing extra then. bus-coldret3 moved the loop's branch along with the read; here it stands still.
 *
 * WHAT IT DOES. Interrupts off, FlushCache, then a caller of two or three laps (L); each lap calls a function that returns to the caller's word 6, 7 or 8: word 7 is X, so a return to 8 leaves X out of that lap.
 *   The caller: jalr at word 4; 5, 6 no-ops; X at 7; then by shape: r8b10 = Timer 2 at word 8, the branch back at 10; r9b10 = Timer 2 at 9, branch at 10; r8b12 = Timer 2 at 8, branch at 12.
 *   Lap one's function returns to A, the last lap's (F, never run before; it reads Timer 2 for the start at its word 16) to B; the middle lap of L 3 returns to 6.
 *   K 1: F first overwrites the caller's words 6, 7 and one no-op of the next line (9 or 8) in RAM (uncached stores) with instructions that set bit 1, 2, 4: a word fetched again on the last lap shows itself.
 *   A row: shape L K X, then for A 6 7 8 the cycles at B 6 7 8 (:the bits, with K 1) over 10 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldret4`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* F at 0, the caller at 400h, lap one's function at 500h, the middle lap's at 540h, the data at 600h: apart in the cache */
static uint32_t* const code = pool;
static uint32_t* const call = pool + 0x100;
static uint32_t* const first = pool + 0x140;
static uint32_t* const mid = pool + 0x150;
enum { LHU = 0x25, SW = 0x2B, ORI = 0x0D, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* one, void* two, void* three, uint32_t* own);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define RUNS 10
static const char* const SN[3] = { "r8b10", "r9b10", "r8b12" };

/* t7 = the data, t6 = the caller through KSEG1, t0 t2 t5 = the marks; F ends the loop: a1 = a2 (= 0) */
static void genF(int k, int b) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    if (k) { code[4] = I(SW, T6, T0, 6 * 4); code[5] = I(SW, T6, T2, 7 * 4); code[6] = I(SW, T6, T5, k * 4); }
    code[16] = I(LHU, T8, V1, 0x1120);
    code[17] = I(0x09, RA, RA, (b - 6) * 4); code[18] = R(A2, 0, A1, 0x25);
    code[19] = R(RA, 0, 0, 0x08); code[20] = R(0, 0, A2, 0x25);
}
static void genRet(uint32_t* p, int to, int shift) {
    p[0] = I(0x09, RA, RA, (to - 6) * 4); p[1] = shift ? R(A2, 0, A1, 0x25) : 0; p[2] = R(RA, 0, 0, 0x08); p[3] = shift ? R(0, 0, A2, 0x25) : 0;
}
static void genCall(int s, int x) {
    for (int i = 0; i < 64; i++) call[i] = 0;
    call[0] = R(RA, 0, T3, 0x25); call[1] = R(A3, 0, T7, 0x25); call[2] = I(0x0F, 0, T8, 0x1F80); call[3] = R(0, 0, T4, 0x25);
    call[4] = R(A0, 0, RA, 0x09);
    call[7] = x ? I(SW, T7, 0, 64) : 0;
    call[s == 1 ? 9 : 8] = I(LHU, T8, A3, 0x1120);
    const int b = s == 2 ? 12 : 10;
    call[b] = I(0x05, A1, 0, 4 - b - 1); call[b + 1] = R(A1, 0, A0, 0x25);
    call[b + 2] = R(A3, V1, V0, 0x23);
    call[b + 3] = I(0x0C, V0, V0, 0xFFFF);
    call[b + 4] = ((uint32_t)T4 << 16) | ((uint32_t)T4 << 11) | (16u << 6);
    call[b + 5] = R(T3, 0, 0, 0x08); call[b + 6] = R(V0, T4, V0, 0x25);
}
/* sets t6, t0, t2, t5 and goes on to the caller, whose a3 is the data */
extern "C" uint32_t cr_go(void* one, void* two, void* three, uint32_t* own, uint32_t* callUnc, Fn call);
__asm__(".text\n.set push\n.set noreorder\n.global cr_go\ncr_go:\n  lw $t6, 16($sp)\n  lw $t9, 20($sp)\n  li $t0, 0x358C0001\n  li $t2, 0x358C0002\n  li $t5, 0x358C0004\n  jr $t9\n  nop\n.set pop\n");

int main() {
    printf("\nbus/bus-coldret4\n");
    printf("A loop entered cold, X at its cached line's word 7; lap one's call returns to word A, the last lap's to B (8 leaves X out). For A 6 7 8: the last lap's cycles at B 6 7 8 [:words fetched again], least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    for (int s = 0; s < 3; s++) for (int l = 2; l < 4; l++) for (int k = 0; k < 2; k++) for (int x = 0; x < 2; x++) {
        printf("  %s L %d K %d X %s", SN[s], l, k, x ? "sw" : "--");
        for (int a = 6; a < 9; a++) { printf("  A%d", a); for (int b = 6; b < 9; b++) {
            uint16_t all[RUNS], lo = 0xFFFF, c = 0; uint32_t bits = 0;
            EnterCriticalSection();
            for (int i = 0; i < RUNS; i++) {
                genF(k ? (s == 1 ? 8 : 9) : 0, b); genCall(s, x); genRet(first, a, 0); genRet(mid, 6, 1);
                for (volatile int z = 0; z < i; z++) {}
                ip_flush();
                const uint32_t v = cr_go(first, l == 3 ? mid : code, l == 3 ? code : 0, pool + 0x180, (uint32_t*)((uint32_t)call | 0xA0000000u), (Fn)call);
                all[i] = (uint16_t)v; bits |= v >> 16;
            }
            ExitCriticalSection();
            int best = 0;
            for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < lo) lo = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
            printf(" %d", lo); if (lo != c) printf("/%d", c); if (k) printf(":%d", (int)bits);
        } }
        printf("\n");
    }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-coldret4: Done.\n");
    for (;;) VSync(0);
}
