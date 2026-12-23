/*
 * bus/bus-float2 - who waits out the floating time an external read leaves behind? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-float (SCPH-7001, 1001 and 7501, alike): behind a BIOS ROM byte with the floating bit, an I_STAT read, a DMA register
 * store, a RAM read and a coprocessor move wait for nothing, whatever COM_DELAY's floating field is. But the SCPH-7001 scoreboard's bus cases
 * are fast here by what is left of that field's time where they put a DELAY REGISTER back (1F801008h-1020h). Those registers are the external
 * bus's own. This asks them.
 *
 * WHAT IT DOES. As bus-float: warm, interrupts off: a2 = Timer 2; 6 no-ops; lbu of the BIOS ROM; G no-ops; X; a3 = Timer 2. COM_DELAY's bits 8-11
 * are set to F before each run and put back after the row.
 *   F 1 (the kernel's) 4 8 12 15;  G 0 1 2 3 4 6 8 10 12 14
 *   X none;  lcd: lw CD_DELAY 1018h;  scd: sw CD_DELAY, its own value;  sco: sw COM_DELAY, the value it holds;  skr: sw COM_DELAY, the kernel's
 *   S F f X x : a3 - a2 for each G, min..max over 8 warm runs
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. X none is bus-float's row. A row that is higher at F 15 than at F 1, and falls to it as G grows, waited for the field.
 *
 * THE RULE: run it here first: `node hwtests/run.js bus-float2`.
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
enum { SW = 0x2B, LW = 0x23, LHU = 0x25, LBU = 0x24, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T1 = 9, T3 = 11, T4 = 12, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }

static void gen(int x, int g) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, 0xBFC0);
    code[n++] = I(LW, T9, T1, 0x1018);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A2, 0x1120);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LBU, T8, T4, 0x0100);
    for (int i = 0; i < g; i++) code[n++] = 0;
    if (x == 1) code[n++] = I(LW, T9, T3, 0x1018);
    else if (x == 2) code[n++] = I(SW, T9, T1, 0x1018);
    else if (x == 3) code[n++] = I(SW, T9, A0, 0x1020);
    else if (x == 4) code[n++] = I(SW, T9, A1, 0x1020);
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23;
    code[n++] = 0;
}

static const int FV[5] = { 1, 4, 8, 12, 15 };
static const int GV[10] = { 0, 1, 2, 3, 4, 6, 8, 10, 12, 14 };
static const char* const XN[5] = { "none", "lcd", "scd", "sco", "skr" };
static uint16_t lo[5][5][10], hi[5][5][10];
#define RUNS 8

int main() {
    printf("\nbus/bus-float2\n");
    printf("A BIOS ROM byte, G no-ops, X, Timer 2, with COM_DELAY's floating field F: cycles for G 0 1 2 3 4 6 8 10 12 14, min..max over %d warm runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY);
    for (int f = 0; f < 5; f++) for (int x = 0; x < 5; x++) for (int g = 0; g < 10; g++) {
        gen(x, GV[g]); ip_flush();
        const Fn fn = (Fn)code; const uint32_t now = (com & ~0xF00u) | ((uint32_t)FV[f] << 8);
        uint16_t a = 0xFFFF, b = 0;
        write32(COM_DELAY, now); fn(now, com);
        for (int i = 0; i < RUNS; i++) { write32(COM_DELAY, now); const uint16_t d = (uint16_t)fn(now, com); if (d < a) a = d; if (d > b) b = d; }
        write32(COM_DELAY, com);
        lo[f][x][g] = a; hi[f][x][g] = b;
    }
    const uint32_t after = read32(COM_DELAY);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM_DELAY %08x, after %08x\n", (unsigned)com, (unsigned)after);
    for (int f = 0; f < 5; f++) for (int x = 0; x < 5; x++) {
        printf("  S F%d X %-4s ", FV[f], XN[x]);
        for (int g = 0; g < 10; g++) { if (lo[f][x][g] == hi[f][x][g]) printf(" %d", lo[f][x][g]); else printf(" %d..%d", lo[f][x][g], hi[f][x][g]); }
        printf("\n");
    }
    printf("\nbus/bus-float2: Done.\n");
    for (;;) VSync(0);
}
