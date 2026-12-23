/*
 * bus/bus-coldret3 - the 10 cycles lap one of a loop leaves behind when a RAM store ends a cached line: where in lap two they sit, and how long they wait. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldret2 (SCPH-1001 = 7001 = 7501-u2): a cached caller with sw at its line's last word and a Timer 2 read at the next line's word 0 is 10 cycles longer on lap two than this core, only when
 * lap one was the first ever. hwtests/bus-lostline, -lostline2: nothing is missing from the cache after lap one.
 *
 * WHAT IT DOES. Interrupts off, FlushCache, then the caller: lap one calls a dummy, lap two calls F. The caller: jalr F; S5; S6; X (its line's last word); then the next line: E no-ops, Timer 2 (the end), the branch back.
 *   The start (Timer 2 too) is at S: c8 = F's word 8; c16 = F's word 16; s5 = the jalr's delay slot; s6 = the word before X.
 *   F: cold = 20 words never run; hot = the dummy itself once more, all of lap two cached (S c8 and c16 have no row there).
 *   G: the turns of a small loop at F's start, before c8 (0, 40): does it wear off?   E 0 1 2: the end's word.
 *   D 0: straight after the flush. D 1: the caller has made a whole call on the dummy first (the row that has no extra cycles).
 *   A row: F S G D X, then the cycles for E 0 1 2 over 10 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldret3`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); void cr_dummy(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.balign 16\n.global cr_dummy\ncr_dummy:\n  jr $ra\n  nop\n  jr $ra\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* F at 0, the caller at 400h, the data at 600h: apart in the cache */
static uint32_t* const code = pool;
static uint32_t* const call = pool + 0x100;
enum { LHU = 0x25, SW = 0x2B, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T2 = 10, T3 = 11, T7 = 15, T8 = 24, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* dummy, void* code, void* own);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define RUNS 10
#define SS 4
static const char* const SN[SS] = { "c8 ", "c16", "s5 ", "s6 " };

static void genF(int s, int g) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    if (g) { code[0] = I(0x09, 0, T2, g); code[1] = I(0x05, T2, 0, -1); code[2] = I(0x09, T2, T2, -1); }   /* bnez t2, itself; addiu t2, -1 */
    if (s == 0) code[8] = I(LHU, T8, V1, 0x1120);
    if (s == 1) code[16] = I(LHU, T8, V1, 0x1120);
    code[18] = R(RA, 0, 0, 0x08);
}
static void genCall(int s, int x, int e) {
    int n = 0;
    for (int i = 0; i < 64; i++) call[i] = 0;
    call[n++] = R(RA, 0, T3, 0x25); call[n++] = R(A2, 0, T7, 0x25); call[n++] = I(0x0F, 0, T8, 0x1F80); call[n++] = 0;
    const int top = n;
    call[n++] = R(A0, 0, RA, 0x09);
    call[n++] = s == 2 ? I(LHU, T8, V1, 0x1120) : 0;
    call[n++] = s == 3 ? I(LHU, T8, V1, 0x1120) : 0;
    call[n++] = x ? I(SW, T7, 0, 64) : 0;
    n += e;
    call[n++] = I(LHU, T8, A3, 0x1120); call[n++] = 0;
    call[n] = I(0x05, A0, A1, top - n - 1); n++; call[n++] = R(A1, 0, A0, 0x25);
    call[n++] = R(T3, 0, 0, 0x08); call[n++] = R(A3, V1, V0, 0x23);
}
/* the loop ends when its two targets are the same address, so the hot rows go to a second jr ra in the dummy's own line */
static void row(int hot, int s, int g, int d, int x) {
    printf("  F %s S %s G %d D %d X %s", hot ? "hot " : "cold", SN[s], g, d, x ? "sw" : "--");
    for (int e = 0; e < 3; e++) {
        uint16_t all[RUNS], l = 0xFFFF, c = 0;
        void* const target = hot ? (void*)((uint32_t)cr_dummy + 8) : (void*)code;
        EnterCriticalSection();
        genF(s, g); genCall(s, x, e);
        for (int i = 0; i < RUNS; i++) {
            for (volatile int z = 0; z < i; z++) {}
            ip_flush();
            if (d) ((Fn)call)((void*)cr_dummy, (void*)cr_dummy, pool + 0x180);
            all[i] = (uint16_t)((Fn)call)((void*)cr_dummy, target, pool + 0x180);
        }
        ExitCriticalSection();
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < l) l = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
        if (l == c) printf(" %d", l); else printf(" %d/%d", l, c);
    }
    printf("\n");
}

int main() {
    printf("\nbus/bus-coldret3\n");
    printf("A cached caller's second lap: F, S (the start), G (a pause in F), D (a whole call first), X at the line's last word; cycles to a Timer 2 read at the next line's word E 0 1 2, least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    for (int s = 0; s < SS; s++) for (int g = 0; g < 2; g++) for (int d = 0; d < 2; d++) for (int x = 0; x < 2; x++) row(0, s, g * 40, d, x);
    for (int s = 2; s < SS; s++) for (int d = 0; d < 2; d++) for (int x = 0; x < 2; x++) row(1, s, 0, d, x);
    restoreTimer(2, prevT2);
    printf("\nbus/bus-coldret3: Done.\n");
    for (;;) VSync(0);
}
