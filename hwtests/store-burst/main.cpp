/*
 * cpu/store-burst - which two queued RAM stores are one burst, and may a read come between them? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/ram-mix-ladder (SCPH-1001 = 7001): a RAM load behind sw 4C24h, sh 4C20h, sb elsewhere lets the CPU go 2 cycles sooner than the emulator, which takes
 * any two stores to one 1 KB row, queued in time, for one burst no read may split. That pair runs backwards and mixes a word with a halfword.
 *
 * WHAT IT DOES. Warm, interrupts off, the write queue empty; Timer 2; 7 no-ops; [P 1: a store to another row]; store 1; store 2; j no-ops; the reader; k no-ops; Timer 2.
 *   P <0/1> D <step> W <widths> R <reader> K <k> : eight lengths, j = 0..7     the commonest of 128 runs, each entered at another word of a no-op sled
 *   (/ the fastest, where lower: a refresh can hold a store back and let the read go first, so the fastest run is not the one without a refresh)
 *   step      store 2's address less store 1's, in bytes: 4 -4 0 8 -8 64 256 -256
 *   widths    ww wh hh bb (sw sh sb)
 *   reader    0 none (Timer 2 itself);  1 a RAM load of the stores' row, another 64-byte block;  2 a RAM load of another row
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js store-burst`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[256] __attribute__((aligned(1024)));
static uint8_t cell[0x1000] __attribute__((aligned(4096)));   // row 0: the stores (at 200h) and reader 1 (at 0C0h); row 1 (400h): P's store; row 2 (800h): reader 2
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, SH = 0x29, SB = 0x28, LW = 0x23, LHU = 0x25, T3 = 11, T4 = 12, T6 = 14, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static uint16_t res[8], low[8];
static uint8_t cnt[256];
static uint16_t common(uint16_t* lo) { int m = 0; *lo = 0; for (int i = 255; i >= 0; i--) { if (cnt[i]) *lo = i; if (cnt[i] >= cnt[m]) m = i; } return m; }

int main() {
    printf("\ncpu/store-burst\n");
    printf("Two RAM stores, then a read, Timer 2: cycles, the commonest of 128 warm runs / the fastest.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    static const int step[8] = { 4, -4, 0, 8, -8, 64, 256, -256 };
    static const int op1[4] = { SW, SW, SH, SB }, op2[4] = { SW, SH, SH, SB };
    static const char* const nm[4] = { "ww", "wh", "hh", "bb" };
    const uint32_t c = (uint32_t)cell;
    for (int p = 0; p < 2; p++) for (int d = 0; d < 8; d++) for (int v = 0; v < 4; v++) for (int q = 0; q < 5; q++) {
        const int r = (q + 1) >> 1, k = q && !(q & 1) ? 2 : 0;   // q: 0 none; 1, 2 reader 1 with k 0, 2; 3, 4 reader 2
        for (int j = 0; j < 8; j++) {
            n = 0; for (int i = 0; i < 64; i++) w(0);   // a sled: each run enters it at another word
            w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF)); for (int i = 0; i < 45; i++) w(0);
            w(I(LHU, T9, T3, 0x1120)); for (int i = 0; i < 7; i++) w(0);
            if (p) w(I(SW, T8, 0, 0x400));
            w(I(op1[v], T8, 0, 0x200)); w(I(op2[v], T8, 0, 0x200 + step[d]));
            for (int i = 0; i < j; i++) w(0);
            if (r) w(I(LW, T8, T4, r == 1 ? 0x0C0 : 0x800));
            for (int i = 0; i < k; i++) w(0);
            w(I(LHU, T9, T6, 0x1120)); w(0); w(0); w(0x03E00008u); w(((uint32_t)T6 << 21) | ((uint32_t)T3 << 16) | ((uint32_t)V0 << 11) | 0x23); w(0);
            ip_flush(); const Fn f = (Fn)code; f();
            for (int i = 0; i < 256; i++) cnt[i] = 0;
            for (int i = 0; i < 128; i++) { const Fn g = (Fn)(code + ((i * 37) & 63)); const uint32_t t = g() & 0xFFFF; cnt[t > 255 ? 255 : t]++; }
            res[j] = common(&low[j]);
        }
        printf("P %d D %d W %s R %d K %d :", p, step[d], nm[v], r, k); for (int j = 0; j < 8; j++) if (low[j] < res[j]) printf(" %d/%d", res[j], low[j]); else printf(" %d", res[j]); printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/store-burst: Done.\n");
    for (;;) VSync(0);
}
