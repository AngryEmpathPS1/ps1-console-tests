/*
 * bus/bus-lostline3 - which words does a RAM store at a line's end with a read right behind it throw out of the instruction cache? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldret3 (SCPH-1001 = 7001 = 7501-u2): sw at a cached line's last word, lhu Timer 2 at the next line's word 0, that line filled behind the store: the next time through the pair costs 10 cycles
 * more, once, however much later; not with a no-op between the two. hwtests/bus-lostline2: the read's line is all there afterwards. The store's own line was never looked at.
 *
 * WHAT IT DOES. Interrupts off, FlushCache, then F: line 1 calls a stub (so the return finds it cached), X at its last word 7, line 2 = Y at word 8 and no-ops, line 3 the way out. Then:
 *   the words 5 - 11 of F are overwritten IN RAM, each with an instruction that sets its own bit (ori t4, t4, 1 << word). The cache does not see that: a word still cached runs as before, one that is fetched
 *   again sets its bit. Then F is entered at word 5, 6, 7 or 8 and leaves by line 3.
 *   X: --, sw / sb to RAM, sws = sw to the scratchpad, lw from RAM.   Y: nop, t2 = lhu Timer 2, ram = lw from RAM, sw = a second store.   N: F ran N times (1, 2) before the overwriting; N 3 is the control, the cache emptied after it.
 *   A row: X Y N, then for the entry at word 5 6 7 8: the bits set (hex; bit 7 = word 7 came from RAM), and /the cycles.   All of 6 runs, each started later against the DRAM refresh, set the same bits, or a ! follows.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-lostline3`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t pool[512] __attribute__((aligned(2048)));   /* F at 0, the timing code at 400h, its dummy at 500h, F's stub at 540h, the data at 600h: apart in the cache */
static uint32_t* const code = pool;
static uint32_t* const meas = pool + 0x100;
static uint32_t* const mdum = pool + 0x140;
static uint32_t* const stub = pool + 0x150;
enum { LW = 0x23, LHU = 0x25, SB = 0x28, SW = 0x2B, ORI = 0x0D, ANDI = 0x0C, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T3 = 11, T4 = 12, T5 = 13, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* a, void* b, void* c);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define XS 5
#define YS 4
#define RUNS 6
static const char* const XN[XS] = { "-- ", "sw ", "sb ", "sws", "lw " };
static const char* const YN[YS] = { "nop", "t2 ", "ram", "sw " };

static void genF(int x, int y) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    code[0] = R(RA, 0, T3, 0x25); code[1] = R(A2, 0, T7, 0x25); code[2] = I(0x0F, 0, T8, 0x1F80); code[3] = I(0x0F, 0, T9, 0x1F80);
    code[4] = R(A0, 0, RA, 0x09);
    code[7] = x == 1 ? I(SW, T7, 0, 64) : x == 2 ? I(SB, T7, 0, 64) : x == 3 ? I(SW, T9, 0, 0) : x == 4 ? I(LW, T7, T0, 64) : 0;
    code[8] = y == 1 ? I(LHU, T8, V0, 0x1120) : y == 2 ? I(LW, T7, V0, 128) : y == 3 ? I(SW, T7, 0, 128) : 0;
    code[12] = R(T3, 0, 0, 0x08);
}
static void mark(void) { volatile uint32_t* const p = code; for (int i = 5; i < 12; i++) p[i] = I(ORI, T4, T4, 1 << i); }
/* meas(dummy, target, data): one loop over its dummy and then the target; returns the second lap's cycles, and t4's bits above them */
static void genMeas(void) {
    int n = 0;
    for (int i = 0; i < 80; i++) meas[i] = 0;
    meas[n++] = I(0x0F, 0, T8, 0x1F80); meas[n++] = R(RA, 0, T5, 0x25); meas[n++] = R(A2, 0, T7, 0x25); meas[n++] = I(0x0F, 0, T9, 0x1F80);
    const int top = n;
    meas[n++] = I(LHU, T8, V1, 0x1120); meas[n++] = R(0, 0, T4, 0x25);
    meas[n++] = R(A0, 0, T3, 0x09); meas[n++] = 0;
    meas[n++] = I(LHU, T8, A3, 0x1120); meas[n++] = 0;
    meas[n] = I(0x05, A0, A1, top - n - 1); n++; meas[n++] = R(A1, 0, A0, 0x25);
    meas[n++] = R(A3, V1, V0, 0x23); meas[n++] = I(ANDI, V0, V0, 0xFFFF);
    meas[n++] = ((uint32_t)T4 << 16) | ((uint32_t)T4 << 11) | (16u << 6);   /* sll t4, t4, 16 */
    meas[n++] = 0;
    meas[n++] = R(T5, 0, 0, 0x08); meas[n++] = R(V0, T4, V0, 0x25);
    mdum[0] = R(T3, 0, 0, 0x08); mdum[1] = 0;
    stub[0] = R(RA, 0, 0, 0x08); stub[1] = 0; stub[2] = 0; stub[3] = 0;
}

int main() {
    printf("\nbus/bus-lostline3\n");
    printf("F N times from an empty cache (X at a cached line's last word 7, Y at the next line's word 8), then words 5 - 11 marked in RAM and F entered at word 5 6 7 8: the words that came from RAM (bits)/cycles.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    genMeas();
    for (int nn = 1; nn <= 3; nn++) for (int y = 0; y < (nn == 3 ? 1 : YS); y++) for (int x = 0; x < (nn == 3 ? 1 : XS); x++) {
        printf("  X %s Y %s N %d ", XN[x], YN[y], nn);
        for (int j = 5; j < 9; j++) {
            uint32_t least = 0xFFFF, bits = 0; int odd = 0;
            EnterCriticalSection();
            for (int i = 0; i < RUNS; i++) {
                genF(x, y);
                for (volatile int z = 0; z < i; z++) {}
                ip_flush();
                for (int r = 0; r < nn; r++) ((Fn)code)(stub, 0, pool + 0x180);
                mark();
                if (nn == 3) ip_flush();   /* the control: every word has to come from RAM */
                const uint32_t v = ((Fn)meas)(mdum, code + j, pool + 0x180);
                if (i && (v >> 16) != bits) odd = 1;
                bits |= v >> 16;
                if ((v & 0xFFFF) < least) least = v & 0xFFFF;
            }
            ExitCriticalSection();
            printf(" %03x%s/%d", (unsigned)bits, odd ? "!" : "", (int)least);
        }
        printf("\n");
    }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-lostline3: Done.\n");
    for (;;) VSync(0);
}
