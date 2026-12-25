/*
 * cpu/refresh-walk - where the DRAM refresh falls in a run of timed blocks, read off Timer 2 (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/io-stnrd2 and 3 print min..max of 24 runs. Three consoles print the same maximum in every row; an emulator with the right minimums has half of
 * them. It hits as many rows as the consoles, by as many cycles, but other rows. Either the phase of the refresh at a row's start is off, or it drifts in the row.
 *
 * WHAT IT DOES. Warm, interrupts off, Timer 2 at the system clock and never written: a refresh comes every 256 cycles and the timer wraps at 65,536, so the timer's
 * low byte is the refresh's phase and a constant.
 *   W s n   128 runs in a row of shape s, nothing printed between: <low byte of Timer 2 at the block's start>:<length>, in hex and decimal
 *           s 0: 8 no-ops;  1: lw RAM, not read;  2: lw RAM, sw RAM, lw I_STAT;  3: 4 lw RAM in a row
 *   P       Timer 2 round one printf of a line of 1, 2, 4 ... 64 characters, twice: cycles;   F  round FlushCache and the first, cold call, 8 times
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js refresh-walk`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
static uint32_t cell[16] __attribute__((aligned(64)));
static uint32_t rec[128] __attribute__((aligned(64)));
static uint16_t tp[64];
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, T3 = 11, T4 = 12, A2 = 6, A3 = 7, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static int n;
static void w(uint32_t x) { code[n++] = x; }
static void build(int s) {   // returns start << 16 | length
    const uint32_t c = (uint32_t)cell;
    n = 0; w(I(0x0F, 0, T9, 0x1F80)); w(I(0x0F, 0, T8, c >> 16)); w(I(0x0D, T8, T8, c & 0xFFFF)); for (int i = 0; i < 5; i++) w(0);
    w(I(LHU, T9, A2, 0x1120)); for (int i = 0; i < 6; i++) w(0);
    if (s == 0) for (int i = 0; i < 8; i++) w(0);
    if (s == 1) w(I(LW, T8, T4, 0));
    if (s == 2) { w(I(LW, T8, T4, 0)); w(I(SW, T8, 0, 4)); w(I(LW, T9, T3, 0x1070)); }
    if (s == 3) for (int i = 0; i < 4; i++) w(I(LW, T8, T4, 4 * i));
    w(I(LHU, T9, A3, 0x1120)); w(0); w(0);
    w(((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)A3 << 11) | 0x23);   // subu a3, a3, a2
    w(I(0x0C, A3, A3, 0xFFFF)); w(((uint32_t)A2 << 16) | ((uint32_t)A2 << 11) | (16u << 6));   // andi; sll a2, 16
    w(0x03E00008u); w(((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x25); w(0);
}
static const char line_[65] = "................................................................";

int main() {
    printf("\ncpu/refresh-walk\n");
    printf("Where the DRAM refresh falls, by Timer 2's low byte.\n");
    printf("No assertions - compare against your emulator.\n\n");
    initTimer(2, 0);
    EnterCriticalSection();
    volatile uint16_t* const t2 = (volatile uint16_t*)0x1F801120;
    for (int s = 0; s < 4; s++) for (int rep = 0; rep < 2; rep++) {
        build(s); ip_flush(); const Fn f = (Fn)code; f();
        for (int i = 0; i < 128; i++) rec[i] = f();
        for (int i = 0; i < 128; i += 16) { printf("W %d %d %d ", s, rep, i); for (int j = i; j < i + 16; j++) printf(" %x:%d", (rec[j] >> 16) & 0xFF, rec[j] & 0xFFFF); printf("\n"); }
    }
    int k = 0;
    for (int rep = 0; rep < 2; rep++) for (int len = 1; len <= 64; len *= 2) { const uint16_t a = *t2; printf("%s\n", line_ + 64 - len); const uint16_t b = *t2; tp[k++] = b - a; }
    printf("P"); for (int i = 0; i < k; i++) printf(" %d", tp[i]); printf("\n");
    k = 0; build(1); for (int i = 0; i < 8; i++) { const uint16_t a = *t2; ip_flush(); ((Fn)code)(); const uint16_t b = *t2; tp[k++] = b - a; }
    printf("F"); for (int i = 0; i < k; i++) printf(" %d", tp[i]); printf("\n");
    ExitCriticalSection();
    printf("\ncpu/refresh-walk: Done.\n");
    for (;;) VSync(0);
}
