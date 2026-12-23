/*
 * bus/bus-coldref - what does a DRAM refresh cost cold code with slow reads in it? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldstep: forty of the scoreboard's bus steps, alone, are right or 1-3 cycles off with two rules in - the least of 8 runs, so with no refresh in them. In the ladder, one run each
 * with the refresh wherever it falls, the same steps are still wrong. A slow read keeps the bus off the RAM for 10-60 cycles: what happens to a refresh that falls due then?
 *
 * WHAT IT DOES. As bus-coldop2 without the store: v1 = Timer 2 at word 8, no-ops to word 17 + W, read 1 used, read 2 4 words behind it used, 2 no-ops, a3 = Timer 2; 64 cold runs, each started a
 * little later than the last (a loop of 0..63 turns before FlushCache), so the refresh falls everywhere.
 *   H r1 r2 W w : least | then +d*n: n runs took d cycles more, for every d seen
 *   r: cd 1F801800h lbu, spu 1F801DAEh lhu, bio BFC00100h lbu, ex1 BF000100h lbu, non: no read
 * No assertions - compare against your emulator: the sum of d*n over 64 is the refresh's mean cost. THE RULE: run it here first: `node hwtests/run.js bus-coldref`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define COM_DELAY 0x1F801020u
extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[96] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t com, uint32_t val);
enum { SW = 0x2B, LW = 0x23, LBU = 0x24, LHU = 0x25, A0 = 4, A1 = 5, A3 = 7, T0 = 8, T4 = 12, T8 = 24, T9 = 25, V0 = 2, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static const uint32_t RA[5] = { 0x1F801800u, 0x1F801DAEu, 0xBFC00100u, 0xBF000100u, 0 };
static const int RO[5] = { LBU, LHU, LBU, LBU, 0 };
static const char* const RN[5] = { "cd ", "spu", "bio", "ex1", "non" };
#define T7 15

static void gen(int st, int d, int r1, int r2, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, RA[r1] >> 16); code[n++] = I(0x0F, 0, T7, RA[r2] >> 16);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = st ? I(SW, T9, A0, 0x1020) : 0;
    const int at = n;
    code[n++] = r1 == 4 ? 0 : I(RO[r1], T8, T4, RA[r1] & 0xFFFF); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    while (n < at + d) code[n++] = 0;
    code[n++] = r2 == 4 ? 0 : I(RO[r2], T7, T4, RA[r2] & 0xFFFF); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

static uint16_t all[5][5][4][64];
#define RUNS 64

int main() {
    printf("\nbus/bus-coldref\n");
    printf("Two slow reads in cold code over %d starts against the DRAM refresh: H r1 r2 W w : least | +cycles*runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY);
    for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) for (int w = 0; w < 4; w++) {
        gen(0, 4, a, b, w);
        for (int i = 0; i < RUNS; i++) {
            for (volatile int d = 0; d < i; d++) {}
            ip_flush();
            all[a][b][w][i] = (uint16_t)((Fn)code)(com, com);
        }
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) for (int w = 0; w < 4; w++) {
        const uint16_t* t = all[a][b][w];
        uint16_t l = 0xFFFF;
        for (int i = 0; i < RUNS; i++) if (t[i] < l) l = t[i];
        printf("  H %s %s W %d : %d |", RN[a], RN[b], w, l);
        for (int d = 1; d < 64; d++) { int c = 0; for (int i = 0; i < RUNS; i++) c += t[i] == l + d; if (c) printf(" +%d*%d", d, c); }
        printf("\n");
    }
    printf("\nbus/bus-coldref: Done.\n");
    for (;;) VSync(0);
}
