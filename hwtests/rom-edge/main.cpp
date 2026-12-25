/*
 * cpu/rom-edge - what it costs to enter ROM code from cached code, and to come back (clock-map, 2026-12-23)
 *
 * WHY. hwtests/rom-stores: a call of three ROM instructions takes 83 cycles on the SCPH-1001, 7001 and 9001 and 85 in the emulator, whatever runs in between. Is it the way in, the way out, or the Timer 2 read right behind the return?
 *
 * WHAT IT DOES. BFC02270h, the end of the BIOS's setjmp: `addu v0, zero, zero; jr ra; nop`. Entered at its start (3 instructions) or at the jr (2), or an empty `jr ra; nop` in cached RAM (0 from ROM). Cached code: Timer 2; k no-ops; jalr; a slot; the call; j no-ops; the
 * second read. The slot is a no-op (N) or a RAM store (W); the second read is Timer 2 (T), or GPUSTAT and then Timer 2 (G). Interrupts off, 1,024 runs a cell behind a random number of no-ops.
 * A line: instructions, slot, reader, k, then for j = 0 to 5 the commonest value, and behind a / the fastest where it is lower. "rom 0": another routine is there, and the rows mean nothing. There are no assertions - compare against your emulator.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void re_flush(void); void re_ret(void); }
__asm__(".text\n.set push\n.set noreorder\n.global re_flush\nre_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.balign 16\n.global re_ret\nre_ret:\n  jr $ra\n  nop\n  nop\n  nop\n.set pop\n");
static uint32_t code[1024] __attribute__((aligned(4096)));
static uint32_t cell[64] __attribute__((aligned(256)));
static uint16_t v[1024];
typedef uint32_t (*Fn)(uint32_t);
static int n; static void w(uint32_t x) { code[n++] = x; }
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }

int main() {
    printf("\ncpu/rom-edge\n");
    printf("Into ROM code from cached code and back, 1024 runs a cell: for j = 0 to 5 no-ops behind the return the commonest cycles (/fastest).\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint32_t* const r = (const uint32_t*)0xBFC02270; const bool ok = r[0] == 0x00001021 && r[1] == 0x03E00008 && r[2] == 0; printf("rom %d\n", ok);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t to[3] = { (uint32_t)(r), (uint32_t)(r + 1), (uint32_t)re_ret }; static const char in[4] = "320";
    uint32_t x = 0x1234567;
    for (int t = 0; t < 3; t++) for (int q = 0; q < 2; q++) for (int g = 0; g < 2; g++) for (int k = 0; k < 4; k++) {
        printf("C %c %c %c %d :", in[t], "NW"[q], "TG"[g], k);
        for (int j = 0; j < 6; j++) {
            n = 0; for (int i = 0; i < 256; i++) w(0);
            w(0x03E07821); w(I(0x0F, 0, 25, to[t] >> 16)); w(I(0x0D, 25, 25, to[t])); w(I(0x0F, 0, 24, 0x1F80)); w(I(0x0F, 0, 13, (uint32_t)cell >> 16)); w(I(0x0D, 13, 13, (uint32_t)cell)); while (n & 3) w(0); w(0); w(0); w(0); w(0);
            w(I(0x25, 24, 14, 0x1120)); w(0); w(0); for (int i = 0; i < k; i++) w(0);
            w(0x0320F809); w(q ? I(0x2B, 13, 0, 0) : 0); for (int i = 0; i < j; i++) w(0);
            if (g) w(I(0x23, 24, 12, 0x1814));
            w(I(0x25, 24, 11, 0x1120)); w(0); w(0); w(0x01E00008); w((11u << 21) | (14u << 16) | (2u << 11) | 0x23); for (int i = 0; i < 8; i++) w(0);
            re_flush(); for (int i = 0; i < 1024; i++) v[i] = 0; ((Fn)code)(0);
            for (int i = 0; i < 1024; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; const uint32_t c = ((Fn)(code + (x >> 24)))(0) & 0xFFFF; v[c > 1023 ? 1023 : c]++; }
            int m = 0, lo = -1; for (int i = 0; i < 1024; i++) { if (v[i] > v[m]) m = i; if (v[i] && lo < 0) lo = i; }
            printf(" %d", m); if (lo < m) printf("/%d", lo);
        }
        printf("\n");
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/rom-edge: Done.\n");
    for (;;) VSync(0);
}
