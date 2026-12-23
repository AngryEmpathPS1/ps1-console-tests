/*
 * cpu/io-stpoll2 - a poll loop entered right behind an on-die store: which loops keep the first pass's wait, and which give it back?
 * (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/io-stpoll (SCPH-7001 = 1001): the read right behind the store waits a cycle on pass 1 only; a loop of 4 or 5 instructions ends a
 * cycle later for it, one of 6 to 8 does not. And hwtests/gpu-a0poll (SCPH-7501), whose loop reads Timer 2 and then a DMA register behind
 * CHCR2's store and jumps into its no-ops, ends a cycle later than this core. This takes that loop apart, with no DMA running.
 *
 * WHAT IT DOES. Blocks built in RAM, warm, interrupts off, Timer 2 at the system clock: a2 = Timer 2; 6 no-ops; the store S; the loop, N passes: lhu
 * Timer 2 into t0; the second read B; with J 1 a jump to the instruction behind its slot; P no-ops; addiu; bnez; a no-op in the slot; a3 = Timer 2.
 *   S non: a no-op;  dma: DMA0 MADR 1080h, its own value;  own: Timer 1's target 1118h (the read's 64-byte block)
 *   B non: none;  dma: lw DMA2 CHCR 10A8h;  J 0 / 1;  P 0-5;  N 1-4
 *   S s B b J j P p  s <t0 - a2, N 1 2 3 4>  e <a3 - a2, N 1 2 3 4>      min..max over 12 warm runs
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. A row less the S non row of the same B J P: s at N 2-4 and e say whether the wait of pass 1 stayed.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-stpoll2`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t n);
enum { SW = 0x2B, SH = 0x29, LW = 0x23, LHU = 0x25, A0 = 4, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int fn, int rs, int rt, int rd, int sa) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | ((uint32_t)sa << 6) | (uint32_t)fn; }

static void gen(int s, int b, int j, int p) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(LW, T9, T1, 0x1080); code[n++] = I(LHU, T9, T2, 0x1118);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A2, 0x1120);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = s == 0 ? 0 : s == 1 ? I(SW, T9, T1, 0x1080) : I(SH, T9, T2, 0x1118);
    const int top = n;
    code[n++] = I(LHU, T9, T0, 0x1120);
    if (b) code[n++] = I(LW, T9, T3, 0x10A8);
    if (j) { code[n] = 0x08000000u | ((((uint32_t)&code[n + 2]) >> 2) & 0x03FFFFFFu); n++; code[n++] = 0; }
    for (int i = 0; i < p; i++) code[n++] = 0;
    code[n++] = I(0x09, A0, A0, -1);
    code[n] = I(0x05, A0, 0, top - (n + 1)); n++;
    code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120); code[n++] = 0; code[n++] = 0;
    code[n++] = R(0x23, T0, A2, T0, 0); code[n++] = R(0x23, A3, A2, A3, 0);
    code[n++] = I(0x0C, T0, T0, 0xFFFF); code[n++] = I(0x0C, A3, A3, 0xFFFF);
    code[n++] = R(0x00, 0, T0, V0, 16); code[n++] = 0x03E00008u; code[n++] = R(0x25, V0, A3, V0, 0);
}

#define RUNS 12
static uint16_t lo[3][2][2][6][4][2], hi[3][2][2][6][4][2];
static const char* const SN[3] = { "non", "dma", "own" };
static const char* const BN[2] = { "non", "dma" };

int main() {
    printf("\ncpu/io-stpoll2\n");
    printf("A poll loop on Timer 2 right behind a store S; B a second on-die read, J a jump, P no-ops; N 1 2 3 4 passes: the last sample (s), the end (e).\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int s = 0; s < 3; s++) for (int b = 0; b < 2; b++) for (int j = 0; j < 2; j++) for (int p = 0; p < 6; p++) {
        gen(s, b, j, p); ip_flush();
        for (int n = 0; n < 4; n++) {
            uint16_t* l = lo[s][b][j][p][n]; uint16_t* h = hi[s][b][j][p][n]; l[0] = l[1] = 0xFFFF; h[0] = h[1] = 0;
            ((Fn)code)(n + 1);
            for (int i = 0; i < RUNS; i++) {
                const uint32_t v = ((Fn)code)(n + 1); const uint16_t d[2] = { (uint16_t)(v >> 16), (uint16_t)v };
                for (int k = 0; k < 2; k++) { if (d[k] < l[k]) l[k] = d[k]; if (d[k] > h[k]) h[k] = d[k]; }
            }
        }
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int s = 0; s < 3; s++) for (int b = 0; b < 2; b++) for (int j = 0; j < 2; j++) for (int p = 0; p < 6; p++) {
        printf("  S %s B %s J %d P %d", SN[s], BN[b], j, p);
        for (int k = 0; k < 2; k++) {
            printf("  %c", k ? 'e' : 's');
            for (int n = 0; n < 4; n++) { const int a = lo[s][b][j][p][n][k], z = hi[s][b][j][p][n][k]; if (a == z) printf(" %d", a); else printf(" %d..%d", a, z); }
        }
        printf("\n");
    }
    printf("\ncpu/io-stpoll2: Done.\n");
    for (;;) VSync(0);
}
