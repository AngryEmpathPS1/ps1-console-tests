/*
 * bus/bus-float4 - a delay register's store waits out the floating time behind an external read: what does the CPU do meanwhile?
 * (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-float2 / -float3 read the timer right behind the store, where a CPU stopped at the store and a store waiting in the write queue look
 * alike. The SCPH-7001 scoreboard's steps have a jump and its slot between the two and hide them in the wait: one cycle a store. So the CPU seems to
 * run on. This puts something between the store and the timer read: no-ops, RAM loads and stores, other reads and stores.
 *
 * WHAT IT DOES. Warm, interrupts off: a2 = Timer 2; 6 no-ops; lbu of the BIOS ROM; a no-op; and t4, t4, zero; X; Y; N no-ops; a3 = Timer 2. COM_DELAY's bits 8-11
 * are F while it runs, the kernel's again afterwards.
 *   F 1 8 15;  X non: none;  com: sw COM_DELAY, the kernel's;  two: sw CD_DELAY 1018h, its own value, then com
 *   Y non;  lwr: lw of RAM;  lwu: lw of RAM and its use;  swr / sw2 / sw4: 1, 2, 4 sw to RAM;  ist: lhu I_STAT 1070h;  ims: sh I_MASK, its own value;  bio: lbu of the BIOS ROM
 *   S F f X x Y y : a3 - a2 for N 0 1 2 3 4 6 9 14, min..max over 12 warm runs
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. X com less X non, same Y: flat in N until the no-ops outlast the wait means the CPU ran on. A Y that waited keeps a cost of its own.
 *
 * THE RULE: run it here first: `node hwtests/run.js bus-float4`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define COM_DELAY 0x1F801020u
extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[80] __attribute__((aligned(64)));
static uint32_t ram[16] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t* ram, uint32_t kernel);
enum { SW = 0x2B, SH = 0x29, LW = 0x23, LHU = 0x25, LBU = 0x24, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T8 = 24, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t USE(int r) { return ((uint32_t)r << 21) | ((uint32_t)r << 11) | 0x24; }

static void gen(int x, int y, int k) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, 0xBFC0);
    code[n++] = I(LW, T9, T1, 0x1018); code[n++] = I(LHU, T9, T2, 0x1074);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A2, 0x1120);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LBU, T8, T4, 0x0100); code[n++] = 0; code[n++] = USE(T4);
    if (x == 2) code[n++] = I(SW, T9, T1, 0x1018);
    if (x >= 1) code[n++] = I(SW, T9, A1, 0x1020);
    if (y == 1 || y == 2) code[n++] = I(LW, A0, T3, 0);
    if (y == 2) { code[n++] = 0; code[n++] = USE(T3); }
    for (int i = 0; i < (y == 3 ? 1 : y == 4 ? 2 : y == 5 ? 4 : 0); i++) code[n++] = I(SW, A0, 0, 16 + 4 * i);
    if (y == 6) code[n++] = I(LHU, T9, T3, 0x1070);
    if (y == 7) code[n++] = I(SH, T9, T2, 0x1074);
    if (y == 8) code[n++] = I(LBU, T8, T3, 0x0104);
    for (int i = 0; i < k; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23;
    code[n++] = 0;
}

static const int FV[3] = { 1, 8, 15 };
static const int NV[8] = { 0, 1, 2, 3, 4, 6, 9, 14 };
static const char* const XN[3] = { "non", "com", "two" };
static const char* const YN[9] = { "non", "lwr", "lwu", "swr", "sw2", "sw4", "ist", "ims", "bio" };
static uint16_t lo[3][3][9][8], hi[3][3][9][8];
#define RUNS 12

int main() {
    printf("\nbus/bus-float4\n");
    printf("A BIOS ROM byte used, a delay register's store X, Y, N no-ops, Timer 2: cycles for N 0 1 2 3 4 6 9 14, min..max over %d warm runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY);
    for (int f = 0; f < 3; f++) for (int x = 0; x < 3; x++) for (int y = 0; y < 9; y++) for (int k = 0; k < 8; k++) {
        gen(x, y, NV[k]); ip_flush();
        const Fn fn = (Fn)code; const uint32_t now = (com & ~0xF00u) | ((uint32_t)FV[f] << 8);
        uint16_t a = 0xFFFF, b = 0;
        write32(COM_DELAY, now); fn(ram, com);
        for (int i = 0; i < RUNS; i++) { write32(COM_DELAY, now); const uint16_t t = (uint16_t)fn(ram, com); if (t < a) a = t; if (t > b) b = t; }
        write32(COM_DELAY, com);
        lo[f][x][y][k] = a; hi[f][x][y][k] = b;
    }
    const uint32_t after = read32(COM_DELAY);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM_DELAY %08x, after %08x\n", (unsigned)com, (unsigned)after);
    for (int f = 0; f < 3; f++) for (int y = 0; y < 9; y++) for (int x = 0; x < 3; x++) {
        const uint16_t* l = lo[f][x][y]; const uint16_t* h = hi[f][x][y];
        printf("  S F%d Y %s X %s ", FV[f], YN[y], XN[x]);
        for (int k = 0; k < 8; k++) { if (l[k] == h[k]) printf(" %d", l[k]); else printf(" %d..%d", l[k], h[k]); }
        printf("\n");
    }
    printf("\nbus/bus-float4: Done.\n");
    for (;;) VSync(0);
}
