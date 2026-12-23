/*
 * bus/bus-coldop6 - one or two delay register stores, then one or TWO reads of their block, cold and warm: the join between two bus steps. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. The scoreboard's bus steps end by putting one or two delay registers back and the next one begins by reading one; behind two such stores a step reads 2 cycles short here at every word of the line
 * (277 ladder steps, experiments/clockmap/busreg/NOTES.md "The join between steps"). hwtests/bus-coldop5 has one read behind them; the fuzz case 19000-6 has two, and no grid had the second one's wait.
 *
 * WHAT IT DOES. Interrupts off, FlushCache before every cold run; v1 = Timer 2 at word 8; no-ops to word 16 + W; P: a BIOS read, used, or three no-ops; the stores, back to back; G no-ops; lw BIOS_DELAY; H no-ops;
 * lw CD_DELAY (or a no-op); a no-op; both used; 2 no-ops; a3 = Timer 2. Every store writes the register's own value.
 *   T P p S s G g H h : a3 - v1 for W 0 1 2 3 over 10 cold runs, the least, then /the commonest if that is another;  M: the same warm
 *   P 0 1;  S non; 10 (BIOS_DELAY); 1020 (10, then COM_DELAY);  G 0 1;  H 0 1 2 4, x (no second read)
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop6`.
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
static const char* const SN[3] = { "non ", "10  ", "1020" };
static const int S1[3] = { 0, 0x10, 0x10 }, S2[3] = { 0, 0, 0x20 }, HH[5] = { 0, 1, 2, 4, 0 };
static uint32_t st(int r) { return r == 0 ? 0 : I(SW, T9, r == 0x20 ? A0 : A1, 0x1000 + r); }
#define T5 13
static void gen(int p, int s, int k, int h, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, 0xBFC0);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = p ? I(LBU, T8, T4, 0x0100) : 0; code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    code[n++] = st(S1[s]); code[n++] = st(S2[s]);
    for (int i = 0; i < k; i++) code[n++] = 0;
    code[n++] = I(LW, T9, T4, 0x1010); for (int i = 0; i < HH[h]; i++) code[n++] = 0;
    code[n++] = h < 4 ? I(LW, T9, T5, 0x1018) : 0; code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T5 << 16) | ((uint32_t)T4 << 11) | 0x24;
    code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

static uint16_t lo[2][2][3][2][5][4], hi[2][2][3][2][5][4];
#define RUNS 10

int main() {
    printf("\nbus/bus-coldop6\n");
    printf("One or two delay register stores, G no-ops, a delay register's read, H no-ops, another one's, cold (T) and warm (M), P 1 behind a BIOS read, W 0 1 2 3; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY), bio = read32(0x1F801010u);
    for (int m = 0; m < 2; m++) for (int p = 0; p < 2; p++) for (int s = 0; s < 3; s++) for (int k = 0; k < 2; k++) for (int r = 0; r < 5; r++) for (int w = 0; w < 4; w++) {
        gen(p, s, k, r, w);
        ip_flush();
        uint16_t l = 0xFFFF, h = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int d = 0; d < i; d++) {}
            if (!m) ip_flush();
            else ((Fn)code)(com, bio);
            all[i] = (uint16_t)((Fn)code)(com, bio);
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int c = 0; for (int j = 0; j < RUNS; j++) c += all[j] == all[i]; if (all[i] < l) l = all[i]; if (c > best || (c == best && all[i] < h)) { best = c; h = all[i]; } }
        lo[m][p][s][k][r][w] = l; hi[m][p][s][k][r][w] = h;
    }
    const uint32_t c2 = read32(COM_DELAY), b2 = read32(0x1F801010u);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM_DELAY %08x, after %08x; BIOS_DELAY %08x, after %08x\n", (unsigned)com, (unsigned)c2, (unsigned)bio, (unsigned)b2);
    static const char* const RN[5] = { "0", "1", "2", "4", "x" };
    for (int m = 0; m < 2; m++) for (int p = 0; p < 2; p++) for (int s = 0; s < 3; s++) for (int k = 0; k < 2; k++) for (int r = 0; r < 5; r++) {
        printf("  %s P %d S %s G %d H %s ", m ? "M" : "T", p, SN[s], k, RN[r]);
        for (int w = 0; w < 4; w++) { const int x = lo[m][p][s][k][r][w], z = hi[m][p][s][k][r][w]; if (x == z) printf(" %d", x); else printf(" %d/%d", x, z); }
        printf("\n");
    }
    printf("\nbus/bus-coldop6: Done.\n");
    for (;;) VSync(0);
}
