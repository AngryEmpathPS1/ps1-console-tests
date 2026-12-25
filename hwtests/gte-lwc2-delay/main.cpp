/*
 * gte/gte-lwc2-delay - how many instructions after an LWC2 does MFC2 or SWC2 of the same register see the new value? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. The console fuzzer's finding 100-8 (SCPH-5501, 2026-11-13): `lwc2 $3 ; swc2 $3` stores the register's OLD word; the emulator stores the new one. Its sweep had the old word at 0 to 3 instructions between, the new one at 4 and 5, and something else again at 6 to 8.
 * hwtests/gte-write-delay has this for MTC2 / CTC2 read by MFC2 / CFC2 only. Nothing has measured a load into the GTE, nor a store out of it behind either write.
 *
 * WHAT IT DOES. Interrupts off, cached code: mtc2 of an old value, 16 no-ops, the write W of a new one, N no-ops, the read X.
 *   W: mtc = mtc2;  ram = lwc2 from RAM;  spd = lwc2 from the scratchpad.   X: mfc = mfc2;  swc = swc2 to RAM.
 *   A row: per N = 0..9 a letter, o the old value, n the new one, ? neither: first the warm run (all cached), then the cold one (the first after FlushCache). LZCS is read through LZCR (the count).
 *   W mtc X mfc is gte-write-delay's own case: oon... on every console measured.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js gte-lwc2-delay`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" { void ip_flush(void); void cop2_on(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
        ".global cop2_on\ncop2_on:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(256)));
static uint32_t cell[8] __attribute__((aligned(32)));
typedef uint32_t (*Fn)(uint32_t oldv, uint32_t newv, void* src, void* dst);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t MT(int rt, int rd) { return 0x48800000u | ((uint32_t)rt << 16) | ((uint32_t)rd << 11); }
static uint32_t MF(int rt, int rd) { return 0x48000000u | ((uint32_t)rt << 16) | ((uint32_t)rd << 11); }

#define NN 10
struct Reg { const char* name; int w, r; uint32_t ov, nv, oread, nread; };
static const Reg REGS[] = {
    { "VXY0", 0, 0, 0x00110012u, 0x00230024u, 0x00110012u, 0x00230024u }, { "VZ0 ", 1, 1, 0x11, 0x22, 0x11, 0x22 }, { "VZ1 ", 3, 3, 0x11, 0x22, 0x11, 0x22 }, { "RGBC", 6, 6, 0x11, 0x22, 0x11, 0x22 },
    { "OTZ ", 7, 7, 0x11, 0x22, 0x11, 0x22 }, { "IR0 ", 8, 8, 0x11, 0x22, 0x11, 0x22 }, { "IR1 ", 9, 9, 0x11, 0x22, 0x11, 0x22 }, { "SXY0", 12, 12, 0x11, 0x22, 0x11, 0x22 }, { "SZ0 ", 16, 16, 0x11, 0x22, 0x11, 0x22 },
    { "RGB0", 20, 20, 0x11, 0x22, 0x11, 0x22 }, { "MAC0", 24, 24, 0x11, 0x22, 0x11, 0x22 }, { "LZCS", 30, 31, 0x00FFFFFFu, 0x0000FFFFu, 8, 16 },
};
static void gen(const Reg& g, int w, int x, int nops) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    int n = 0;
    code[n++] = MT(4, g.w); n += 16;
    code[n++] = w == 0 ? MT(5, g.w) : I(0x32, 6, g.w, 0);
    n += nops;
    code[n++] = x == 0 ? MF(2, g.r) : I(0x3A, 7, g.r, 0);
    n += 6;
    if (x == 1) { code[n++] = I(0x23, 7, 2, 0); n++; }
    code[n++] = 0x03E00008u; n++;
}
static char letter(const Reg& g, uint32_t v) { return v == g.oread ? 'o' : v == g.nread ? 'n' : '?'; }

int main() {
    static const char* const WN[3] = { "mtc", "ram", "spd" };
    static const char* const XN[2] = { "mfc", "swc" };
    printf("\ngte/gte-lwc2-delay\n");
    printf("Write W, N no-ops, read X of one GTE register: o old, n new, per N 0..%d, warm then cold.\n", NN - 1);
    printf("No assertions - compare against your emulator.\n\n");
    volatile uint32_t* const spad = (volatile uint32_t*)0x1F800000;
    for (int w = 0; w < 3; w++) for (int x = 0; x < 2; x++) for (unsigned r = 0; r < sizeof(REGS) / sizeof(REGS[0]); r++) {
        const Reg& g = REGS[r];
        char warm[NN + 1], cold[NN + 1]; uint32_t odd = 0; int hasOdd = 0;
        for (int n = 0; n < NN; n++) {
            gen(g, w, x, n);
            cell[0] = g.nv; spad[0] = g.nv; cell[4] = 0xEEEEEEEEu;
            void* src = w == 2 ? (void*)spad : (void*)cell;
            EnterCriticalSection();
            cop2_on();
            ip_flush();
            const uint32_t c = ((Fn)code)(g.ov, g.nv, src, cell + 4);
            const uint32_t a = ((Fn)code)(g.ov, g.nv, src, cell + 4);
            ExitCriticalSection();
            cold[n] = letter(g, c); warm[n] = letter(g, a);
            if (warm[n] == '?') { odd = a; hasOdd = 1; } else if (cold[n] == '?') { odd = c; hasOdd = 1; }
        }
        warm[NN] = cold[NN] = 0;
        printf("  W %s X %s %s  %s %s", WN[w], XN[x], g.name, warm, cold);
        if (hasOdd) printf("  ?%08X", (unsigned)odd);
        printf("\n");
    }
    printf("\ngte/gte-lwc2-delay: Done.\n");
    for (;;) VSync(0);
}
