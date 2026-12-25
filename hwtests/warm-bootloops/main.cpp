/*
 * cpu/warm-bootloops - the BIOS boot's next busiest cached loops, rebuilt from their pattern (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/warm-raloop checked the busiest one. With land_slval the boot's cached stretches agree with the timing model on 98.9%, but that is a model and not a console. These are the loops behind it by turns (loops.h, made by gen.js from the boot count).
 *
 * WHAT IT DOES. Each loop's instructions by kind, in their order, at their places in the lines, with the same registers depending on each other and its loads and stores in the same pages and 64-byte blocks. Built in RAM, run cached (the second run on), interrupts off, Timer 2 at the system clock:
 *   the clock, 9 to 12 no-ops, the loop once, G no-ops, the clock again.
 *   W <rank> as it stands; then with one of its loads or stores (-1 the first, -2 the second ...) replaced by a no-op.     G 0 1 2 3: the most common of 160 runs, each started at another place against the DRAM refresh / the least.
 * Not the same as in the BIOS: a jal is a j (the return address is not written), a load is always a word.
 * What a loop's load reads is a pointer to the data, so every address is good; an I/O read is I_STAT's.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js warm-bootloops`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void bl_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global bl_flush\nbl_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

struct Op { uint8_t j, w; char k; uint8_t d, ns, s, t, p, b; };
struct Loop { int rank, turns, n; Op op[40]; };
#include "loops.h"

static uint32_t code[256] __attribute__((aligned(64)));
static uint32_t* const data = (uint32_t*)0x80120000u;   /* free there (the program is under 80014000h, the runner at 80180000h); its low half is 0, so a lui alone is a good address too */
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, A2 = 6, A3 = 7, V0 = 2, T8 = 24, T9 = 25, RA = 31 };
static const int POOL[13] = { 1, 2, 3, 4, 5, 8, 9, 10, 11, 12, 13, 14, 15 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
static int n;
static void w(uint32_t x) { code[n++] = x; }

static void build(const Loop& L, int out, int g) {
    for (int i = 0; i < 256; i++) code[i] = 0;
    const uint32_t D = (uint32_t)data; 
    n = 0; w(I(0x0F, 0, T9, 0x1F80)); w(R(RA, 0, T8, 0x21));
    for (int i = 0; i < 13; i++) { w(I(0x0F, 0, POOL[i], D >> 16)); w(I(0x0D, POOL[i], POOL[i], D & 0xFFFF)); }
    n = 48; w(I(LHU, T9, A2, 0x1120)); n = 60 + L.op[0].w;
    int mem = 0, at[40];
    for (int i = 0; i < L.n; i++) {
        const Op& o = L.op[i];
        if (o.j) { n += 2; while ((n & 3) != o.w) n++; for (int q = i - 1; q >= 0; q--) if (L.op[q].k == 'b' || L.op[q].k == 'j') { const uint32_t to = (uint32_t)(code + n); if (L.op[q].k == 'j') code[at[q]] = 0x08000000u | ((to >> 2) & 0x03FFFFFFu); else code[at[q]] = L.op[q].ns == 1 ? I(5, L.op[q].s, 0, n - at[q] - 1) : I(4, L.op[q].s, L.op[q].ns ? L.op[q].t : 0, n - at[q] - 1); break; } }
        at[i] = n;
        const int adr = ((o.p - 1) & 7) * 0x400 + ((o.b - 1) & 15) * 0x40;
        switch (o.k) {
            case 'r': mem++; w(mem == out ? 0 : I(LW, o.s, o.d, adr)); break;
            case 's': mem++; w(mem == out ? 0 : I(SW, o.s, o.t, adr)); break;
            case 'i': mem++; w(mem == out ? 0 : I(LW, T9, o.d, 0x1070)); break;
            case 'b': w(o.ns == 2 ? I(5, o.s, o.t, 1) : I(4, o.s, 0, 1)); break;                                              /* not taken: a register that is not 0 against $zero; a taken one is written when its target is known */
            case 'j': w(0x08000000u | ((((uint32_t)(code + n + 2)) >> 2) & 0x03FFFFFFu)); break;
            default: w(o.d == 0 && o.ns == 0 ? 0 : o.ns == 0 ? I(0x0F, 0, o.d, D >> 16) : o.ns == 1 ? I(9, o.s, o.d, 0) : R(o.s, o.t, o.d, 0x25)); break;
        }
    }
    n += g; w(0); w(I(LHU, T9, A3, 0x1120)); w(0); w(0); w(R(T8, 0, 0, 8)); w(R(A3, A2, V0, 0x23)); w(0);
}

int main() {
    printf("\ncpu/warm-bootloops\n");
    printf("The boot's busiest cached loops by turns, cached: cycles, G 0 1 2 3, the most common of 160 runs / the least. No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int l = 0; l < LOOPS; l++) {
        int mems = 0; for (int i = 0; i < loops[l].n; i++) if (loops[l].op[i].k == 'r' || loops[l].op[i].k == 's' || loops[l].op[i].k == 'i') mems++;
        for (int out = 0; out <= mems; out++) {
            if (out) printf("  W %2d -%d ", loops[l].rank, out); else printf("  W %2d    ", loops[l].rank);
            for (int g = 0; g < 4; g++) {
                for (int i = 0; i < 2048; i++) data[i] = (uint32_t)data;
                build(loops[l], out, g); bl_flush(); const Fn f = (Fn)code; f();
                static uint16_t got[160]; int top = 0, tn = 0; uint16_t a = 0xFFFF;
                for (int i = 0; i < 160; i++) { for (volatile int z = 0; z < (i & 31); z++) {} const uint16_t x = got[i] = (uint16_t)f(); if (x < a) a = x; }
                for (int i = 0; i < 160; i++) { int k = 0; for (int q = 0; q < 160; q++) k += got[q] == got[i]; if (k > tn || (k == tn && got[i] < got[top])) { tn = k; top = i; } }
                printf(" %d/%d", got[top], a);
            }
            printf("\n");
        }
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("\ncpu/warm-bootloops: Done.\n");
    for (;;) VSync(0);
}
