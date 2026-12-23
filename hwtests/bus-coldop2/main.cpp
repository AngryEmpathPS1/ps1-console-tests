/*
 * bus/bus-coldop2 - TWO slow reads in cold code, 3 to 6 words apart, at each word of the line, with and without an on-die store right in front. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldop: of a cold bus step's accesses alone and in pairs only a slow read right behind a store was wrong, and one missing exemption in the core explains 256 of its 288 wrong
 * cells. With it the scoreboard's cold steps turn from too slow to too fast: a cost is missing where a step has two slow reads or more. bus-coldop had one.
 *
 * WHAT IT DOES. As bus-coldop: interrupts off, FlushCache before every run, v1 = Timer 2 at word 8, no-ops to word 16 + W, then
 *   B (S 1: sw COM_DELAY, the kernel's value; S 0: a no-op); read 1; a no-op; and t4, t4, zero; no-ops; read 2, D words behind read 1; a no-op; and; 2 no-ops; a3 = Timer 2.
 *   S s D d A r1 r2 : a3 - v1 for W 0 1 2 3 over 10 cold runs, the least (no refresh in it), then /the commonest if that is another
 *   r: cd 1F801800h lbu, spu 1F801DAEh lhu, bio BFC00100h lbu, ex1 BF000100h lbu, biw BFC00100h lw
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop2`.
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
static const uint32_t RA[5] = { 0x1F801800u, 0x1F801DAEu, 0xBFC00100u, 0xBF000100u, 0xBFC00100u };
static const int RO[5] = { LBU, LHU, LBU, LBU, LW };
static const char* const RN[5] = { "cd ", "spu", "bio", "ex1", "biw" };
#define T7 15

static void gen(int st, int d, int r1, int r2, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, RA[r1] >> 16); code[n++] = I(0x0F, 0, T7, RA[r2] >> 16);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = st ? I(SW, T9, A0, 0x1020) : 0;
    const int at = n;
    code[n++] = I(RO[r1], T8, T4, RA[r1] & 0xFFFF); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    while (n < at + d) code[n++] = 0;
    code[n++] = I(RO[r2], T7, T4, RA[r2] & 0xFFFF); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

static uint16_t lo[2][4][5][5][4], hi[2][4][5][5][4];
#define RUNS 10

int main() {
    printf("\nbus/bus-coldop2\n");
    printf("Two slow reads D words apart in cold code, S 1 behind an on-die store, at word W 0 1 2 3 of the line; Timer 2, least[/commonest] of %d cold runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY);
    for (int s = 0; s < 2; s++) for (int d = 0; d < 4; d++) for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) for (int w = 0; w < 4; w++) {
        gen(s, d + 3, a, b, w);
        uint16_t l = 0xFFFF, h = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int d = 0; d < i; d++) {}
            ip_flush();
            const uint16_t t = (uint16_t)((Fn)code)(com, com);
            write32(COM_DELAY, com);
            all[i] = t;
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int c = 0; for (int j = 0; j < RUNS; j++) c += all[j] == all[i]; if (all[i] < l) l = all[i]; if (c > best || (c == best && all[i] < h)) { best = c; h = all[i]; } }
        lo[s][d][a][b][w] = l; hi[s][d][a][b][w] = h;
    }
    const uint32_t c2 = read32(COM_DELAY);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM_DELAY %08x, after %08x\n", (unsigned)com, (unsigned)c2);
    for (int s = 0; s < 2; s++) for (int d = 0; d < 4; d++) for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) {
        printf("  S %d D %d A %s %s ", s, d + 3, RN[a], RN[b]);
        for (int w = 0; w < 4; w++) { const int x = lo[s][d][a][b][w], z = hi[s][d][a][b][w]; if (x == z) printf(" %d", x); else printf(" %d/%d", x, z); }
        printf("\n");
    }
    printf("\nbus/bus-coldop2: Done.\n");
    for (;;) VSync(0);
}
