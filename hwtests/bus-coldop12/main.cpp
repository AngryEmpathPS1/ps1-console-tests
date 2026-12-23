/*
 * bus/bus-coldop12 - a cold read whose value is NEVER USED against one that is, straight on and with a jump back to cached code behind it. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. On the SCPH-7001 fuzz ladder (rounds r3, r4) every step that ends a case with an on-die read in cold code is one cycle longer than this core when the read sits at word 2 or 3 of its line, and
 * exact at word 0 or 1 - timers, DMA registers, I_STAT, MDEC status alike (experiments/clockmap/tcount/lastread.js). Behind it stand jr ra, a no-op and the return to cached code, so at word 2 and 3
 * the next line is fetched behind the read; and its value is never used. hwtests/bus-coldop to -coldop11 always had a reader behind the read. zero-reach's rdrun (runs of unused cold on-die reads) is
 * one cycle short for every line fetched behind a line of reads. Is it the unused value, the jump, or the run?
 *
 * WHAT IT DOES. Interrupts off, FlushCache, a cached caller warmed on a dummy, then the cold code: v1 = Timer 2 at word 8, no-ops to word 16 + W, N reads back to back into t0, t1, t2;
 *   R 0: nothing uses them; R 2, 3: or tN, tN, tN 2 or 3 words behind the last one (no reader sits in the load's delay slot);
 *   E s0: a Timer 2 read right behind; E s8: 8 no-ops first; E jr: jr ra, a no-op, and the Timer 2 read in the cached caller.
 *   K ist: lw 1F801070h; ram: lw from a RAM buffer; cd: lbu 1F801803h.
 *   T (cold) / M (warm) K N R E : the cycles for W 0 1 2 3 over 10 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop12`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); unsigned long long cw(void* dummy, void* code, void* own); void cw_dummy(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
    /* cw(dummy, code, own): the same four lines for the dummy and then the code, so the code returns into cached lines. v0 = the caller's Timer 2 read - v1, v1 = the code's own (t6) - v1 */
    ".balign 64\n.global cw\ncw:\n  move $t3, $ra\n  lui $t8, 0x1F80\n  nop\n  nop\n1:\n  jalr $a0\n  nop\n  lhu $a3, 0x1120($t8)\n  nop\n  bne $a0, $a1, 1b\n  move $a0, $a1\n  subu $v0, $a3, $v1\n  subu $v1, $t6, $v1\n  jr $t3\n  nop\n  nop\n  nop\n"
    ".global cw_dummy\ncw_dummy:\n  jr $ra\n  nop\n  nop\n  nop\n.set pop\n");

static uint32_t pool[1024 + 256] __attribute__((aligned(64)));
static uint32_t* code;
static uint32_t buf[32] __attribute__((aligned(64)));
enum { LW = 0x23, LBU = 0x24, LHU = 0x25, A2 = 6, T0 = 8, T6 = 14, T7 = 15, T9 = 25, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t OR(int r) { return ((uint32_t)r << 21) | ((uint32_t)r << 11) | 0x25; }
static const char* const KN[3] = { "ist", "ram", "cd " };
static const char* const EN[3] = { "s0", "s8", "jr" };
static const int RR[3] = { 0, 2, 3 };
static uint32_t rd(int k, int i) { return k == 0 ? I(LW, T9, T0 + i, 0x1070) : k == 1 ? I(LW, T7, T0 + i, 4 * i) : I(LBU, T9, T0 + i, 0x1803); }

static void gen(int k, int nr, int r, int e, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = ((uint32_t)A2 << 21) | ((uint32_t)T7 << 11) | 0x25;
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    for (int i = 0; i < nr; i++) code[n++] = rd(k, i);
    if (r) { for (int i = 1; i < r; i++) code[n++] = 0; code[n++] = OR(T0 + nr - 1); }
    if (e == 1) for (int i = 0; i < 8; i++) code[n++] = 0;
    if (e < 2) { code[n++] = I(LHU, T9, T6, 0x1120); code[n++] = 0; code[n++] = 0; }
    code[n++] = 0x03E00008u;
    while (n < 64) code[n++] = 0;
}

#define RUNS 10
static uint16_t lo[2][3][3][3][3][4], hi[2][3][3][3][3][4];

int main() {
    printf("\nbus/bus-coldop12\n");
    printf("N reads of K, unused (R 0) or used R words on, then the end E (s0, s8 straight on; jr back to cached code), cold (T) and warm (M), the first read at word W 0 1 2 3; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    {   /* the code away from the caller's cache lines */
        const uint32_t a = (uint32_t)cw & 0xFFF; code = pool;
        while (((((uint32_t)code & 0xFFF) - a + 0x200) & 0xFFF) < 0x400) code += 16;
    }
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int m = 0; m < 2; m++) for (int k = 0; k < 3; k++) for (int nr = 0; nr < 3; nr++) for (int r = 0; r < 3; r++) for (int e = 0; e < 3; e++) for (int w = 0; w < 4; w++) {
        gen(k, nr + 1, RR[r], e, w);
        ip_flush();
        uint16_t l = 0xFFFF, c = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int q = 0; q < i; q++) {}
            if (!m) ip_flush(); else cw((void*)cw_dummy, code, buf);
            const unsigned long long v = cw((void*)cw_dummy, code, buf);
            all[i] = (uint16_t)(e == 2 ? (uint32_t)v : (uint32_t)(v >> 32));
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < l) l = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
        lo[m][k][nr][r][e][w] = l; hi[m][k][nr][r][e][w] = c;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int m = 0; m < 2; m++) for (int k = 0; k < 3; k++) for (int nr = 0; nr < 3; nr++) for (int r = 0; r < 3; r++) for (int e = 0; e < 3; e++) {
        printf("  %s K %s N %d R %d E %s ", m ? "M" : "T", KN[k], nr + 1, RR[r], EN[e]);
        for (int w = 0; w < 4; w++) { const int a = lo[m][k][nr][r][e][w], b = hi[m][k][nr][r][e][w]; if (a == b) printf(" %d", a); else printf(" %d/%d", a, b); }
        printf("\n");
    }
    printf("\nbus/bus-coldop12: Done.\n");
    for (;;) VSync(0);
}
