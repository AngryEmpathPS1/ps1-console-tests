/*
 * cpu/read-first - what a read pays for going ahead of queued RAM stores, and what the instruction behind it pays (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. The emulator lets a waiting read go ahead of queued stores for 2 cycles, 4 before a burst pair. That was read off hwtests/ram-store-io5 to 7, where every row
 * closes with a Timer 2 read RIGHT BEHIND the read. hwtests/store-burst and ram-mix-ladder (SCPH-1001 = 7001 = 9001) have no-ops there, and the console is 2 sooner.
 *
 * WHAT IT DOES. Warm, interrupts off, the write queue empty; Timer 2; 7 no-ops; the stores; j no-ops; the reader; k no-ops; Timer 2.
 *   Q <stores> R <reader> J <j> : eight lengths, k = 0..7     the commonest of 128 runs, each entered at another word of a no-op sled (/ the fastest, where lower)
 *   stores    a letter a word store, in order: one letter one 1 KB row, its words rising (AB, ABB, AAB, AABB, ABBB, AAAB, ABC, ABCC, ABAB, AA)
 *   reader    T Timer 2 (one row: k is 0);  M a RAM load of a fourth row;  G GPUSTAT;  I I_STAT
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js read-first`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[256] __attribute__((aligned(1024)));
static uint8_t cell[0x1000] __attribute__((aligned(4096)));   // rows A 000h, B 400h, C 800h: the stores; D C00h: the RAM read
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, SH = 0x29, SB = 0x28, LW = 0x23, LHU = 0x25, T3 = 11, T4 = 12, T6 = 14, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static uint16_t res[8], low[8];
static uint8_t cnt[256];
static uint16_t common(uint16_t* lo) { int m = 0; *lo = 0; for (int i = 255; i >= 0; i--) { if (cnt[i]) *lo = i; if (cnt[i] >= cnt[m]) m = i; } return m; }

int main() {
    printf("\ncpu/read-first\n");
    printf("A read behind queued RAM stores, k no-ops, Timer 2: cycles, the commonest of 128 warm runs / the fastest.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    static const char* const shape[10] = { "AB", "ABB", "AAB", "AABB", "ABBB", "AAAB", "ABC", "ABCC", "ABAB", "AA" };
    static const char rd[5] = "TMGI";
    const uint32_t c = (uint32_t)cell;
    for (int q = 0; q < 10; q++) for (int r = 0; r < 4; r++) for (int j = 0; j < 4; j++) {
        const int ks = r ? 8 : 1;
        for (int k = 0; k < ks; k++) {
            n = 0; for (int i = 0; i < 64; i++) w(0);   // a sled: each run enters it at another word
            w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF)); for (int i = 0; i < 45; i++) w(0);
            w(I(LHU, T9, T3, 0x1120)); for (int i = 0; i < 7; i++) w(0);
            int at[3] = { 0x200, 0x600, 0xA00 };
            for (const char* p = shape[q]; *p; p++) { w(I(SW, T8, 0, at[*p - 'A'])); at[*p - 'A'] += 4; }
            for (int i = 0; i < j; i++) w(0);
            if (r == 1) w(I(LW, T8, T4, 0xC80));
            if (r == 2) w(I(LW, T9, T4, 0x1814));
            if (r == 3) w(I(LW, T9, T4, 0x1070));
            for (int i = 0; i < k; i++) w(0);
            w(I(LHU, T9, T6, 0x1120)); w(0); w(0); w(0x03E00008u); w(((uint32_t)T6 << 21) | ((uint32_t)T3 << 16) | ((uint32_t)V0 << 11) | 0x23); w(0);
            ip_flush(); const Fn f = (Fn)code; f();
            for (int i = 0; i < 256; i++) cnt[i] = 0;
            for (int i = 0; i < 128; i++) { const Fn g = (Fn)(code + ((i * 37) & 63)); const uint32_t t = g() & 0xFFFF; cnt[t > 255 ? 255 : t]++; }
            res[k] = common(&low[k]);
        }
        printf("Q %s R %c J %d :", shape[q], rd[r], j); for (int k = 0; k < ks; k++) if (low[k] < res[k]) printf(" %d/%d", res[k], low[k]); else printf(" %d", res[k]); printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/read-first: Done.\n");
    for (;;) VSync(0);
}
