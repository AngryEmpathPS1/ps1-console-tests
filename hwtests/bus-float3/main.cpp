/*
 * bus/bus-float3 - a delay register put back behind a floating read: does it matter that the read's value was used, that COM_DELAY had only just changed,
 * or that two registers go back? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-float2 (SCPH-1001 = 7001 = 7501): a delay register's access waits out the floating time. With that rule 45 of the SCPH-7001 scoreboard's 55
 * bus steps that end so read too slow here: one cycle when COM_DELAY alone goes back, two when a second register goes with it. Those steps differ from
 * bus-float2 in three things: they change COM_DELAY right before the read, they use the value two instructions behind it, and some put two registers back.
 *
 * WHAT IT DOES. Warm, interrupts off: a2 = Timer 2; 6 no-ops; D; a no-op; lbu of the BIOS ROM; a no-op; U; G no-ops; X; a3 = Timer 2.
 *   V: COM_DELAY's low half: k the kernel's with F in bits 8-11;  m 3066h with F (longer recovery and hold, another strobe)
 *   F 1 8 15;  D 0: COM_DELAY set long before, 1: by the store D;  U 0: a no-op, 1: and t4, t4, zero (uses the read's value)
 *   X none;  com: sw COM_DELAY, the kernel's;  two: sw CD_DELAY 1018h, its own value, then com;  rev: com, then CD_DELAY
 *   S V v F f D d U u X x : a3 - a2 for G 0 1 2 3 4 6 10, min..max over 8 warm runs
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. X com with D 0 U 0 V k is bus-float2's skr row. The first of D, U, V that moves a row there is what the rule lacks.
 *
 * THE RULE: run it here first: `node hwtests/run.js bus-float3`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define COM_DELAY 0x1F801020u
extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t now, uint32_t kernel);
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, LBU = 0x24, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T1 = 9, T4 = 12, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }

static void gen(int d, int u, int x, int g) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, 0xBFC0);
    code[n++] = I(LW, T9, T1, 0x1018);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A2, 0x1120);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = d ? I(SW, T9, A0, 0x1020) : 0;
    code[n++] = 0;
    code[n++] = I(LBU, T8, T4, 0x0100);
    code[n++] = 0;
    code[n++] = u ? (((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24) : 0;
    for (int i = 0; i < g; i++) code[n++] = 0;
    if (x == 2) code[n++] = I(SW, T9, T1, 0x1018);
    if (x >= 1) code[n++] = I(SW, T9, A1, 0x1020);
    if (x == 3) code[n++] = I(SW, T9, T1, 0x1018);
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23;
    code[n++] = 0;
}

static const int FV[3] = { 1, 8, 15 };
static const int GV[7] = { 0, 1, 2, 3, 4, 6, 10 };
static const char* const XN[4] = { "none", "com", "two", "rev" };
static uint16_t lo[2][3][2][2][4][7], hi[2][3][2][2][4][7];
#define RUNS 8

int main() {
    printf("\nbus/bus-float3\n");
    printf("COM_DELAY changed or not (D), a BIOS ROM byte, its value used or not (U), G no-ops, X, Timer 2: cycles for G 0 1 2 3 4 6 10, min..max over %d warm runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY);
    for (int v = 0; v < 2; v++) for (int f = 0; f < 3; f++) for (int d = 0; d < 2; d++) for (int u = 0; u < 2; u++) for (int x = 0; x < 4; x++) for (int g = 0; g < 7; g++) {
        gen(d, u, x, GV[g]); ip_flush();
        const Fn fn = (Fn)code; const uint32_t now = (v ? ((com & ~0xFFFFu) | 0x3066u) : (com & ~0xF00u)) | ((uint32_t)FV[f] << 8);
        uint16_t a = 0xFFFF, b = 0;
        write32(COM_DELAY, d ? com : now); fn(now, com);
        for (int i = 0; i < RUNS; i++) { write32(COM_DELAY, d ? com : now); const uint16_t t = (uint16_t)fn(now, com); if (t < a) a = t; if (t > b) b = t; }
        write32(COM_DELAY, com);
        lo[v][f][d][u][x][g] = a; hi[v][f][d][u][x][g] = b;
    }
    const uint32_t after = read32(COM_DELAY);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM_DELAY %08x, after %08x\n", (unsigned)com, (unsigned)after);
    for (int v = 0; v < 2; v++) for (int f = 0; f < 3; f++) for (int d = 0; d < 2; d++) for (int u = 0; u < 2; u++) for (int x = 0; x < 4; x++) {
        const uint16_t* l = lo[v][f][d][u][x]; const uint16_t* h = hi[v][f][d][u][x];
        printf("  S V%c F%d D%d U%d X %-4s ", v ? 'm' : 'k', FV[f], d, u, XN[x]);
        for (int g = 0; g < 7; g++) { if (l[g] == h[g]) printf(" %d", l[g]); else printf(" %d..%d", l[g], h[g]); }
        printf("\n");
    }
    printf("\nbus/bus-float3: Done.\n");
    for (;;) VSync(0);
}
