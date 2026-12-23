/*
 * bus/bus-coldop - the fuzzer's "bus" step taken apart in COLD code: every subset of its four accesses, at each word of the line. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. On the SCPH-7001 scoreboard 88% of the bus cases' cold steps are 1-4 cycles off, both signs, while the same steps are right warm; 77 of the 105 cases that begin with
 * such a step have that first step wrong. One slow read alone is right cold (hwtests/bus-coldslow, five consoles). A step is: lw a delay register; 4 ALU; sw a changed value;
 * a slow read or more, each used; sw the old value back. Which access, or which pair, is it?
 *
 * WHAT IT DOES. Interrupts off, FlushCache before every run, the code straight on from a line's first word: v1 = Timer 2 at word 8; no-ops to word 16 + W; then
 *   A lw t0, COM_DELAY; 4 no-ops; B sw COM_DELAY; G no-ops; C the slow read, a no-op, and t4, t4, zero, 2 no-ops; D sw COM_DELAY, the kernel's; N no-ops; a3 = Timer 2.
 * An access left out is a no-op in its place, so every subset has the same length and the same lines.
 *   S V v R r G g N n X abcd : a3 - v1 for W 0 1 2 3 over 10 cold runs, each started 23 cycles or so later against the DRAM refresh: the least (no refresh in it), then /the commonest if that is another
 *   V 0: B stores the kernel's own value; 1: its low 12 bits 843h (recovery 3, hold 4, floating 8). R: cd 1F801800h lbu, spu 1F801DAEh lhu, bio BFC00100h lbu, ex1 BF000100h lbu
 *   abcd: 1 where A, B, C, D is there. G 0 1; N 0 8. COM_DELAY is put back after every run.
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. Take X 0000 off every row of the same N and G: single accesses first (1000, 0100, 0010, 0001), then the pairs. The smallest subset that is wrong is the finding.
 *
 * THE RULE: run it here first: `node hwtests/run.js bus-coldop`.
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
static const uint32_t RA[4] = { 0x1F801800u, 0x1F801DAEu, 0xBFC00100u, 0xBF000100u };
static const char* const RN[4] = { "cd ", "spu", "bio", "ex1" };

static void gen(int r, int g, int nn, int x, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, RA[r] >> 16);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = x & 8 ? I(LW, T9, T0, 0x1020) : 0;
    for (int i = 0; i < 4; i++) code[n++] = 0;
    code[n++] = x & 4 ? I(SW, T9, A1, 0x1020) : 0;
    for (int i = 0; i < g; i++) code[n++] = 0;
    code[n++] = x & 2 ? I(r == 1 ? LHU : LBU, T8, T4, RA[r] & 0xFFFF) : 0;
    code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24; code[n++] = 0; code[n++] = 0;
    code[n++] = x & 1 ? I(SW, T9, A0, 0x1020) : 0;
    for (int i = 0; i < nn; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

static uint16_t lo[2][4][2][2][16][4], hi[2][4][2][2][16][4];
#define RUNS 10

int main() {
    printf("\nbus/bus-coldop\n");
    printf("A cold bus step taken apart: lw / sw COM_DELAY, a slow read, sw COM_DELAY, every subset (X), at word W 0 1 2 3 of the line; Timer 2, least[/commonest] of %d cold runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY);
    for (int v = 0; v < 2; v++) for (int r = 0; r < 4; r++) for (int g = 0; g < 2; g++) for (int n = 0; n < 2; n++) for (int x = 0; x < 16; x++) for (int w = 0; w < 4; w++) {
        gen(r, g, n ? 8 : 0, x, w);
        const uint32_t val = v ? (com & ~0xFFFu) | 0x843u : com;
        uint16_t l = 0xFFFF, h = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int d = 0; d < i; d++) {}
            ip_flush();
            const uint16_t t = (uint16_t)((Fn)code)(com, val);
            write32(COM_DELAY, com);
            all[i] = t;
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int c = 0; for (int j = 0; j < RUNS; j++) c += all[j] == all[i]; if (all[i] < l) l = all[i]; if (c > best || (c == best && all[i] < h)) { best = c; h = all[i]; } }
        lo[v][r][g][n][x][w] = l; hi[v][r][g][n][x][w] = h;
    }
    const uint32_t c2 = read32(COM_DELAY);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM_DELAY %08x, after %08x\n", (unsigned)com, (unsigned)c2);
    for (int v = 0; v < 2; v++) for (int r = 0; r < 4; r++) for (int g = 0; g < 2; g++) for (int n = 0; n < 2; n++) for (int x = 0; x < 16; x++) {
        printf("  S V %d R %s G %d N %d X %d%d%d%d ", v, RN[r], g, n ? 8 : 0, x >> 3 & 1, x >> 2 & 1, x >> 1 & 1, x & 1);
        for (int w = 0; w < 4; w++) { const int a = lo[v][r][g][n][x][w], z = hi[v][r][g][n][x][w]; if (a == z) printf(" %d", a); else printf(" %d/%d", a, z); }
        printf("\n");
    }
    printf("\nbus/bus-coldop: Done.\n");
    for (;;) VSync(0);
}
