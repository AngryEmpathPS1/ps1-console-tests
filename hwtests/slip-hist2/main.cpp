/*
 * cpu/slip-hist2 - a read behind queued RAM stores at every place of the DRAM refresh: every length and how often (clock-map, 2026-12-23)
 *
 * WHY. A refresh can hold a queued store back, so that a read behind it goes first and the whole run comes out SHORTER. Tests that print the fastest of a few runs (hwtests/pair-warm, pair-mid, read-first) then show which places of the refresh
 * their runs happened to meet, and an emulator with another start reads other cells wrong whether its rule is right or not. Here the start does not matter: many runs at random places, all of them counted.
 *
 * WHY A SECOND ONE. A rule was made while looking at hwtests/slip-hist's rows (a refresh among stores that a read passes is placed again behind the read), so that test cannot judge it. This one has none of its rows: other store orders, a read in the FIRST store's own row, other distances, other random places.
 *
 * WHAT IT DOES. Interrupts off, cached code. Timer 2, 7 no-ops, the stores, j no-ops, the read, k no-ops, Timer 2; 8,192 runs, each behind a random number of no-ops (0 to 255, the same random numbers in every line).
 * A line: the stores (A, B, C: words of three 1 KB rows), the read (T none, the closing Timer 2 is the read; G GPUSTAT; M a RAM word of a fourth row, P a RAM word of A's own row, 128 bytes on), j, k, then value:runs, the shortest first.
 * READ IT LIKE THIS. The set of values and their shares are the rule; the counts move by a few tens from start to start. There are no assertions - compare against your emulator.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

enum { DN = 256, RUNS = 8192 };
static uint32_t code[1024] __attribute__((aligned(4096)));
static uint8_t cell[0x1000] __attribute__((aligned(4096)));
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, T3 = 11, T4 = 12, T6 = 14, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static uint16_t v[128];

int main() {
    printf("\ncpu/slip-hist2\n");
    printf("A read behind queued RAM stores, 8192 runs at random places of the refresh: value:runs.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    static const char* const shape[5] = { "ABC", "ABA", "AAB", "AABB", "ABCA" };
    static const char rd[4] = "GMP";
    static const uint8_t jk[4][2] = { { 1, 0 }, { 3, 0 }, { 1, 1 }, { 0, 3 } };
    const uint32_t c = (uint32_t)cell;
    for (int q = 0; q < 5; q++) for (int r = 0; r < 3; r++) for (int z = 0; z < 4; z++) {
        n = 0; for (int i = 0; i < DN; i++) w(0);
        w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF)); for (int i = 0; i < 45; i++) w(0);
        w(I(LHU, T9, T3, 0x1120)); for (int i = 0; i < 7; i++) w(0);
        int at[3] = { 0x200, 0x600, 0xA00 };
        for (const char* p = shape[q]; *p; p++) { w(I(SW, T8, 0, at[*p - 'A'])); at[*p - 'A'] += 4; }
        for (int i = 0; i < jk[z][0]; i++) w(0);
        if (r == 0) w(I(LW, T9, T4, 0x1814));
        if (r == 1) w(I(LW, T8, T4, 0xC80));
        if (r == 2) w(I(LW, T8, T4, 0x280));
        for (int i = 0; i < jk[z][1]; i++) w(0);
        w(I(LHU, T9, T6, 0x1120)); w(0); w(0); w(0x03E00008u); w(((uint32_t)T6 << 21) | ((uint32_t)T3 << 16) | ((uint32_t)V0 << 11) | 0x23); w(0);
        for (int i = 0; i < 128; i++) v[i] = 0;
        ip_flush(); ((Fn)code)();
        uint32_t x = 0x7654321;
        for (int i = 0; i < RUNS; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; const uint32_t t = ((Fn)(code + (x >> 24)))() & 0xFFFF; v[t > 127 ? 127 : t]++; }
        printf("H %s R %c J %d K %d :", shape[q], rd[r], jk[z][0], jk[z][1]);
        for (int i = 0; i < 128; i++) if (v[i]) printf(" %d:%d", i, v[i]);
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/slip-hist2: Done.\n");
    for (;;) VSync(0);
}
