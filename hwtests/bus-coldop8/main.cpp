/*
 * bus/bus-coldop8 - does a slow read right behind a store to a delay register go ahead of the store in cold code? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. Of the scoreboard's cold bus steps, the ones whose first slow read is at word 3 of the line right behind the delay register's store at word 2 are 2 or 3 cycles long here, and two that store COM_DELAY
 * there (r4 900017-8 k4, r3 900012-67 k11) are 17 and 13 long. If the read goes to the bus before the store, it saves the store's cycles and it runs with the OLD delay value: both at once.
 *
 * WHAT IT DOES. Interrupts off, FlushCache before every cold run; v1 = Timer 2 at word 8; no-ops to word 16 + W; a store to a delay register; G no-ops; a byte read of the region, used; 2 no-ops;
 * a3 = Timer 2. The register is put back behind every run, before the next FlushCache.
 *   T R r V v G g : a3 - v1 for W 0 1 2 3 (the store's word) over 10 cold runs, the least, then /the commonest if that is another;  M: the same warm
 *   R cd (1F801803h, register 1F801018h), spu (1F801C0Eh, 14h), ex2 (1F802000h, 1Ch), ex1 (1F000100h, 08h), bio (1FC00100h, 10h)
 *   V 0: the region's own register, its own value;  1: the same with the read time field (bits 4-7) at 15;  2: COM_DELAY with C9BEh in its low half, r4 900017-8's value;  3: COM_DELAY, its own value
 *   G 0 1 2
 * READ IT. V 1 - V 0 and V 2 - V 3: 0 where the read ran with the old value, the timing's difference where it ran with the new one.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop8`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define COM_REG 0x1F801020u
extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[96] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t val);
enum { SW = 0x2B, LBU = 0x24, LHU = 0x25, A0 = 4, A3 = 7, T4 = 12, T8 = 24, T9 = 25, V0 = 2, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static const char* const RN[5] = { "cd ", "spu", "ex2", "ex1", "bio" };
static const uint32_t REG[5] = { 0x18, 0x14, 0x1C, 0x08, 0x10 }, HI[5] = { 0x1F80, 0x1F80, 0x1F80, 0x1F00, 0x1FC0 };
static const int LOW[5] = { 0x1803, 0x1C0E, 0x2000, 0x0100, 0x0100 };

static void gen(int r, int reg, int g, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, (int)HI[r]);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = I(SW, T9, A0, 0x1000 + reg);
    for (int i = 0; i < g; i++) code[n++] = 0;
    code[n++] = I(LBU, T8, T4, LOW[r]); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

static uint16_t lo[2][5][4][3][4], hi[2][5][4][3][4];
#define RUNS 10

int main() {
    printf("\nbus/bus-coldop8\n");
    printf("A delay register's store, G no-ops, a slow read, cold (T) and warm (M), the store at word W 0 1 2 3; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_REG); uint32_t own[5];
    for (int r = 0; r < 5; r++) own[r] = read32(0x1F801000u + REG[r]);
    for (int m = 0; m < 2; m++) for (int r = 0; r < 5; r++) for (int v = 0; v < 4; v++) for (int g = 0; g < 3; g++) for (int w = 0; w < 4; w++) {
        const int reg = v < 2 ? (int)REG[r] : 0x20;
        const uint32_t was = v < 2 ? own[r] : com, val = v == 1 ? (was | 0xF0u) : v == 2 ? ((was & 0xFFFF0000u) | 0xC9BEu) : was;
        gen(r, reg, g, w);
        ip_flush();
        uint16_t l = 0xFFFF, c = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int d = 0; d < i; d++) {}
            if (!m) ip_flush();
            else { ((Fn)code)(val); write32(0x1F801000u + reg, was); (void)read32(0x1F801000u + reg); }
            all[i] = (uint16_t)((Fn)code)(val);
            write32(0x1F801000u + reg, was); (void)read32(0x1F801000u + reg);
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int x = 0; for (int j = 0; j < RUNS; j++) x += all[j] == all[i]; if (all[i] < l) l = all[i]; if (x > best || (x == best && all[i] < c)) { best = x; c = all[i]; } }
        lo[m][r][v][g][w] = l; hi[m][r][v][g][w] = c;
    }
    int bad = read32(COM_REG) != com;
    for (int r = 0; r < 5; r++) bad += read32(0x1F801000u + REG[r]) != own[r];
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM %08x", (unsigned)com); for (int r = 0; r < 5; r++) printf(" %s %08x", RN[r], (unsigned)own[r]);
    printf("; registers changed by the test: %d\n", bad);
    for (int m = 0; m < 2; m++) for (int r = 0; r < 5; r++) for (int v = 0; v < 4; v++) for (int g = 0; g < 3; g++) {
        printf("  %s R %s V %d G %d ", m ? "M" : "T", RN[r], v, g);
        for (int w = 0; w < 4; w++) { const int x = lo[m][r][v][g][w], z = hi[m][r][v][g][w]; if (x == z) printf(" %d", x); else printf(" %d/%d", x, z); }
        printf("\n");
    }
    printf("\nbus/bus-coldop8: Done.\n");
    for (;;) VSync(0);
}
