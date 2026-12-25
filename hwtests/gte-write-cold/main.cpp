/*
 * gte/gte-write-cold - in code run for the first time, when does a read see a GTE register written just before, by the write's place in its cache line? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. gte-write-delay: the old value for two instructions, cold as warm, on every console - its write was always the LAST word of a line. hwtests/gte-lwc2-delay (four consoles) had the write at word 1: cold, the old value for ONE instruction only.
 *
 * WHAT IT DOES. gte-lwc2-delay's routine with P more no-ops in front, so the write W stands at word P of its line (P 0..3), N = 0..5 no-ops, the read X. Interrupts off.
 *   A row: per N a letter, o the old value, n the new one, ? neither. Columns: cold (all lines new), next (the write's line cached, the ones behind it new), warm, unc (the same words through KSEG1).
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js gte-write-cold`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" { void ip_flush(void); void cop2_on(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
        ".global cop2_on\ncop2_on:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(256)));
static uint32_t cell[8] __attribute__((aligned(32)));
static uint32_t far_[2048] __attribute__((aligned(4096)));
static void evict(uint32_t* w) {
    uint32_t* q = far_ + (((uint32_t)w & 0xFFF) >> 2);
    q[0] = 0x03E00008u; q[1] = 0;
    ((void (*)(void))q)();
}
typedef uint32_t (*Fn)(uint32_t oldv, uint32_t newv, void* src, void* dst);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t MT(int rt, int rd) { return 0x48800000u | ((uint32_t)rt << 16) | ((uint32_t)rd << 11); }
static uint32_t MF(int rt, int rd) { return 0x48000000u | ((uint32_t)rt << 16) | ((uint32_t)rd << 11); }

#define NN 6
struct Reg { const char* name; int w, r; uint32_t ov, nv, oread, nread; };
static const Reg REGS[] = {
    { "VZ0 ", 1, 1, 0x11, 0x22, 0x11, 0x22 }, { "RGBC", 6, 6, 0x11, 0x22, 0x11, 0x22 }, { "MAC0", 24, 24, 0x11, 0x22, 0x11, 0x22 }, { "LZCS", 30, 31, 0x00FFFFFFu, 0x0000FFFFu, 8, 16 },
};
static void gen(const Reg& g, int w, int x, int nops, int p) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    int n = 0;
    code[n++] = MT(4, g.w); n += 15 + p;
    code[n++] = w == 0 ? MT(5, g.w) : I(0x32, 6, g.w, 0);
    n += nops;
    code[n++] = x == 0 ? MF(2, g.r) : I(0x3A, 7, g.r, 0);
    n += 6;
    if (x == 1) { code[n++] = I(0x23, 7, 2, 0); n++; }
    code[n++] = 0x03E00008u; n++;
}
static char letter(const Reg& g, uint32_t v) { return v == g.oread ? 'o' : v == g.nread ? 'n' : '?'; }

#define KSEG1(p) ((Fn)(((uint32_t)(p)) | 0xA0000000u))
int main() {
    static const char* const WN[3] = { "mtc", "ram", "spd" };
    static const char* const XN[2] = { "mfc", "swc" };
    printf("\ngte/gte-write-cold\n");
    printf("Write W at word P of its line, N no-ops, read X: o old, n new, per N 0..%d: cold, next, warm, unc.\n", NN - 1);
    printf("No assertions - compare against your emulator.\n\n");
    volatile uint32_t* const spad = (volatile uint32_t*)0x1F800000;
    for (int w = 0; w < 3; w++) for (int x = 0; x < 2; x++) for (int p = 0; p < 4; p++) for (unsigned r = 0; r < sizeof(REGS) / sizeof(REGS[0]); r++) {
        const Reg& g = REGS[r];
        char col[4][NN + 1];
        for (int n = 0; n < NN; n++) {
            cell[0] = g.nv; spad[0] = g.nv;
            void* src = w == 2 ? (void*)spad : (void*)cell;
            uint32_t v[4];
            EnterCriticalSection();
            cop2_on();
            gen(g, w, x, n, p);
            ip_flush();
            v[0] = ((Fn)code)(g.ov, g.nv, src, cell + 4);
            v[2] = ((Fn)code)(g.ov, g.nv, src, cell + 4);
            v[3] = KSEG1(code)(g.ov, g.nv, src, cell + 4);
            /* next: cache the lines up to the write's with a return behind that line, then put the test's words back */
            const uint32_t k0 = code[20], k1 = code[21];
            code[20] = 0x03E00008u; code[21] = 0;
            ip_flush();
            ((Fn)code)(g.ov, g.nv, src, cell + 4);
            code[20] = k0; code[21] = k1;
            /* the line of words 20-23 is cached with the return in it: push it out by a jump through the line 4 KB on */
            evict(code + 20);
            v[1] = ((Fn)code)(g.ov, g.nv, src, cell + 4);
            ExitCriticalSection();
            for (int c = 0; c < 4; c++) col[c][n] = letter(g, v[c]);
        }
        for (int c = 0; c < 4; c++) col[c][NN] = 0;
        printf("  W %s X %s P %d %s  %s %s %s %s\n", WN[w], XN[x], p, g.name, col[0], col[1], col[2], col[3]);
    }
    printf("\ngte/gte-write-cold: Done.\n");
    for (;;) VSync(0);
}
