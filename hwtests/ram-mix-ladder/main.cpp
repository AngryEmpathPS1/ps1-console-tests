/*
 * cpu/ram-mix-ladder - a real compiled function of RAM loads and stores, stopped after every instruction (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/print-cost: the test runner's putchar, 58 warm instructions in RAM, takes the SCPH-1001 and 7001 2 cycles less than the emulator, on every call, and
 * that moves the next test's start against the DRAM refresh. Which instruction?
 *
 * WHAT IT DOES. The function's instructions as they run for an ordinary character, branches replaced by no-ops (so it is one straight run), its variables moved to
 * this program's memory: the counters' page (V, four 1 KB rows' worth), the log pointer's page (V + 64 KB), the log's (V + 128 KB) and the stack. Warm, interrupts
 * off: Timer 2; 7 no-ops; the first n instructions; Timer 2.
 *   n <n> <the last instruction> <length>      the commonest of 128 warm runs (/ the fastest, where lower), each entered at another word of a sled (the first version's
 *   24 runs had one length, near the refresh's 256 cycles: its minimums held a refresh; the second's
 *   caller left stores in the write queue at the first Timer 2 read: 64 no-ops now)
 *   v 0: as compiled;  v 1: the counters' page and the log pointer's page one and the same;  v 2: every no-op-like (register) instruction gone
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js ram-mix-ladder`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[256] __attribute__((aligned(1024)));
static uint8_t arena[0x40000] __attribute__((aligned(1024)));
typedef uint32_t (*Fn)(void);
static const uint32_t seq[56] = { 0x3c021f80, 0x94461120, 0x3c098018, 0x95234c20, 0x3c0a8018, 0x3c088019, 0x8d424c24, 0x30c6ffff, 0x8d0594c0, 0xc3182b, 0x3c070004, 0x27bdffe8, 0x621821, 0xa7382b, 0x801025, 0xafbf0014, 0xad434c24, 0x0, 0xa5264c20, 0x3c038014, 0x651821, 0xa0640000, 0x24a50001, 0x3c068018, 0x2404000a, 0x8cc34c50, 0x0, 0xad0594c0, 0x23e00, 0x2c640020, 0x0, 0x73e03, 0x3c048018, 0x24844c64, 0x642021, 0x0, 0xa0870000, 0x3c058018, 0x3064000f, 0x24a54c54, 0x852021, 0x24630001, 0xa0870000, 0xacc34c50, 0x3c038018, 0x90634c48, 0x0, 0x0, 0x3c041f80, 0x94831054, 0x0, 0x30630002, 0x0, 0x0, 0x8fbf0014, 0x0 };
static uint8_t cnt[256];
static int n;
static void w(uint32_t x) { code[n++] = x; }
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t base_(uint32_t x, int v) {   // the function's own lui, moved: 8018 -> the counters', 8019 -> the log pointer's, 8014 -> the log's
    const uint32_t a = ((uint32_t)arena + 0xFFFF) >> 16, hi = x & 0xFFFF; uint32_t h = hi;
    if (hi == 0x8018) h = a; else if (hi == 0x8019) h = v == 1 ? a : a + 1; else if (hi == 0x8014) h = a + 2;
    return (x & 0xFFFF0000u) | h;
}

int main() {
    printf("\ncpu/ram-mix-ladder\n");
    printf("RAM loads and stores of a compiled function, Timer 2: cycles, the commonest of 128 warm runs / the fastest.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int v = 0; v < 3; v++) for (int k = 0; k <= 56; k++) {
        if (v == 2 && k && !(seq[k - 1] >> 31)) continue;
        n = 0; for (int i = 0; i < 64; i++) w(0);   // a sled: each run enters it at another word
        w(I(0x0F, 0, 25, 0x1F80)); w(I(0x09, 0, 4, 0x2E)); w(I(0x09, 0, 24, 0)); w(0x03A06021u); w(0x03E06821u);   // t4 = sp, t5 = ra
        for (int i = 0; i < 48; i++) w(0);   // the caller's stores leave the write queue first
        w(I(0x25, 25, 11, 0x1120)); for (int i = 0; i < 7; i++) w(0);
        for (int i = 0; i < k; i++) { uint32_t x = seq[i]; const int op = x >> 26; if (op == 0x0F) x = base_(x, v); if (v == 2 && !(x >> 31) && op != 0x0F && op != 0x09 && x) continue; if (v == 2 && !x) continue; w(x); }
        w(I(0x25, 25, 14, 0x1120)); w(0); w(0x0180E821u); w(0x01A00008u); w((14u << 21) | (11u << 16) | (2u << 11) | 0x23); w(0);
        ip_flush(); const Fn f = (Fn)code; volatile uint32_t* const V = (volatile uint32_t*)((((uint32_t)arena + 0xFFFF) & 0xFFFF0000u) + 0x4C00); volatile uint32_t* const G = (volatile uint32_t*)(((uint32_t)V & 0xFFFF0000u) + (v == 1 ? 0 : 0x10000) - 0x6B40);
        for (int i = 0; i < 256; i++) cnt[i] = 0;
        for (int i = 0; i < 129; i++) { for (int j = 0; j < 32; j++) V[j] = 0; const Fn g = (Fn)(code + (i * 37 & 63)); V[20] = 10; *G = 32; const uint16_t d = (uint16_t)(i ? g : f)(); if (i) cnt[d > 255 ? 255 : d]++; }
        printf("n %d %d %x ", v, k, k ? seq[k - 1] : 0); int m = 0, lo = 0; for (int i = 255; i >= 0; i--) { if (cnt[i]) lo = i; if (cnt[i] >= cnt[m]) m = i; } if (lo == m) printf("%d\n", m); else printf("%d/%d\n", m, lo);
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/ram-mix-ladder: Done.\n");
    for (;;) VSync(0);
}
