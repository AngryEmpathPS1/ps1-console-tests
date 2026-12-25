/*
 * gte/gte-write-sib - when is a GTE write seen: IRGB / IR / ORGB, LZCR and FLAG, behind LWC2, by SWC2, and with a GTE command in between? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. gte-irgb, gte-write-delay: MTC2 then MFC2. gte-lwc2-delay, gte-write-cold: LWC2 and SWC2 follow the same rule on ordinary registers. gtemvout3 / 4: MTC2 X ; COMMAND ; MFC2 X gives the moved value.
 * Never measured: IRGB's longer delay behind LWC2 or read by SWC2, any of these registers with a command between, and a second command reading the move (experiments/readthrough/N.md).
 *
 * WHAT IT DOES. The old value, 20 no-ops, W the new one, MID (- nothing, c the command NCLIP, which touches MAC0 and FLAG only), N = 0..4 no-ops, X the read. Interrupts off, all cached (warm), then the same words through KSEG1 (unc).
 *   W: mtc = mtc2 / ctc2, lwc = lwc2 from RAM. X: mfc = mfc2 / cfc2, swc = swc2, sqr = the command SQR, whose MAC1 is read much later.
 *   A row: per N o the old value, n the new one, b (ORGB) red and green new and blue old, 0 zero (FLAG: the command's), ? else, the last such value behind it.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js gte-write-sib`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" { void ip_flush(void); void cop2_on(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
        ".global cop2_on\ncop2_on:\n  mfc0 $t0, $12\n  lui $t1, 0x4000\n  or $t0, $t0, $t1\n  mtc0 $t0, $12\n  nop\n  nop\n  jr $ra\n  nop\n.set pop\n");

static uint32_t code[96] __attribute__((aligned(512)));
static uint32_t cell[8] __attribute__((aligned(32)));
typedef uint32_t (*Fn)(uint32_t oldv, uint32_t newv, void* src, void* dst);
#define KSEG1(p) ((Fn)(((uint32_t)(p)) | 0xA0000000u))
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t MT(int ctl, int rt, int rd) { return (ctl ? 0x48C00000u : 0x48800000u) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11); }
static uint32_t MF(int ctl, int rt, int rd) { return (ctl ? 0x48400000u : 0x48000000u) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11); }
#define NCLIP 0x4B400006u
#define SQR0 0x4A000028u
#define NN 5

struct Row { const char* name; int ctl, s, w, r; uint32_t ov, nv, oread, nread; };
static const Row ROWS[] = {
    { "VZ0 >VZ0 ", 0, 1, 1, 1, 0x11, 0x22, 0x11, 0x22 },
    { "IRGB>IR1 ", 0, 28, 28, 9, 0x0421, 0x0C63, 0x80, 0x180 }, { "IRGB>IR2 ", 0, 28, 28, 10, 0x0421, 0x0C63, 0x80, 0x180 }, { "IRGB>IR3 ", 0, 28, 28, 11, 0x0421, 0x0C63, 0x80, 0x180 },
    { "IRGB>IRGB", 0, 28, 28, 28, 0x0421, 0x0C63, 0x0421, 0x0C63 }, { "IRGB>ORGB", 0, 28, 28, 29, 0x0421, 0x0C63, 0x0421, 0x0C63 },
    { "IR1 >ORGB", 0, 28, 9, 29, 0x0421, 0x180, 0x0421, 0x0423 }, { "IR3 >ORGB", 0, 28, 11, 29, 0x0421, 0x180, 0x0421, 0x0C21 },
    { "LZCS>LZCR", 0, 30, 30, 31, 0x00FFFFFFu, 0x0000FFFFu, 8, 16 }, { "FLAG>FLAG", 1, 31, 31, 31, 0x1000, 0x00080000u, 0x1000, 0x00080000u },
    { "IR1 >SQR ", 0, 9, 9, 25, 0x11, 0x22, 0x121, 0x484 },
};
static void gen(const Row& g, int w, int x, int mid, int nops) {
    for (int i = 0; i < 96; i++) code[i] = 0;
    int n = 0;
    for (int r = 12; r < 15; r++) code[n++] = MT(0, 0, r);   /* SXY0-2 = 0: NCLIP's MAC0 0, FLAG 0 */
    code[n++] = MT(g.ctl, 4, g.s); n += 20;
    code[n++] = w == 0 ? MT(g.ctl, 5, g.w) : I(0x32, 6, g.w, 0);
    if (mid) code[n++] = NCLIP;
    n += nops;
    if (x == 2) { code[n++] = SQR0; n += 16; code[n++] = MF(0, 2, 25); }
    else code[n++] = x == 0 ? MF(g.ctl, 2, g.r) : I(0x3A, 7, g.r, 0);
    n += 6;
    if (x == 1) { code[n++] = I(0x23, 7, 2, 0); n++; }
    code[n++] = 0x03E00008u; n++;
}
int main() {
    static const char* const WN[2] = { "mtc", "lwc" };
    static const char* const XN[3] = { "mfc", "swc", "sqr" };
    printf("\ngte/gte-write-sib\n");
    printf("Write W, MID (- or c: NCLIP), N no-ops, read X: per N 0..%d, warm then uncached: o old, n new, b blue old.\n", NN - 1);
    printf("No assertions - compare against your emulator.\n\n");
    for (unsigned r = 0; r < sizeof(ROWS) / sizeof(ROWS[0]); r++) for (int w = 0; w < 2; w++) for (int x = 0; x < 3; x++) for (int mid = 0; mid < 2; mid++) {
        const Row& g = ROWS[r];
        if ((g.r == 25) != (x == 2)) continue;
        if (g.ctl && (w || x)) continue;
        char col[2][NN + 1]; uint32_t odd = 0; int hasOdd = 0;
        for (int n = 0; n < NN; n++) {
            gen(g, w, x, mid, n);
            cell[0] = g.nv; cell[4] = 0xEEEEEEEEu;
            uint32_t v[2];
            EnterCriticalSection();
            cop2_on();
            ip_flush();
            ((Fn)code)(g.ov, g.nv, cell, cell + 4);
            v[0] = ((Fn)code)(g.ov, g.nv, cell, cell + 4);
            v[1] = KSEG1(code)(g.ov, g.nv, cell, cell + 4);
            ExitCriticalSection();
            for (int c = 0; c < 2; c++) {
                const char l = v[c] == g.oread ? 'o' : v[c] == g.nread ? 'n' : v[c] == 0x0463 ? 'b' : v[c] == 0 ? '0' : '?';
                col[c][n] = l; if (l == '?') { odd = v[c]; hasOdd = 1; }
            }
        }
        col[0][NN] = col[1][NN] = 0;
        printf("  %s %s %s %s  %s %s", g.name, WN[w], XN[x], mid ? "c" : "-", col[0], col[1]);
        if (hasOdd) printf("  ?%08X", (unsigned)odd);
        printf("\n");
    }
    printf("\ngte/gte-write-sib: Done.\n");
    for (;;) VSync(0);
}
