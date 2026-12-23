/*
 * bus/bus-float5 - a delay register's store behind an SPU read: which of the region's times does it wait out - recovery, hold, floating?
 * (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-float2 to -float4 read the BIOS ROM, whose delay register has the floating bit alone: a delay register's store waits that time out. Six steps of the
 * SCPH-7001 scoreboard got worse with that rule, four of them where SPU_DELAY (1014h) had been changed. Its bits 8, 9 and 10 say whether COM_DELAY's recovery (bits 0-3),
 * hold (4-7) and floating (8-11) times apply to the SPU's region.
 *
 * WHAT IT DOES. Warm, interrupts off, SPU_DELAY's bits 8-10 set to B and COM_DELAY's low 12 bits to C while it runs, both put back after: a2 = Timer 2; 6 no-ops;
 * lhu SPUSTAT 1DAEh; a no-op; and t4, t4, zero; X; N no-ops; a3 = Timer 2.
 *   B 0-7: 1 recovery, 2 hold, 4 floating;  C (floating, hold, recovery): 111, 11C, 1C1, C11
 *   X non: none;  com: sw COM_DELAY, the kernel's;  dly: sw SPU_DELAY, the kernel's
 *   S C c B b X x : a3 - a2 for N 0 3 8, min..max over 8 warm runs
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. X com less X non, same C B: a time that is waited out shows as a longer row where its bit is set and its field is Ch, and only there.
 *
 * THE RULE: run it here first: `node hwtests/run.js bus-float5`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define COM_DELAY 0x1F801020u
#define SPU_DELAY 0x1F801014u
extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[64] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t com, uint32_t dly);
enum { SW = 0x2B, LHU = 0x25, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T4 = 12, T9 = 25, V0 = 2 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }

static void gen(int x, int k) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80);
    for (int i = 0; i < 7; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A2, 0x1120);
    for (int i = 0; i < 6; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, T4, 0x1DAE); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    if (x == 1) code[n++] = I(SW, T9, A0, 0x1020);
    if (x == 2) code[n++] = I(SW, T9, A1, 0x1014);
    for (int i = 0; i < k; i++) code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)A2 << 16) | ((uint32_t)V0 << 11) | 0x23;
    code[n++] = 0;
}

static const uint32_t CV[4] = { 0x111, 0x11C, 0x1C1, 0xC11 };
static const int NV[3] = { 0, 3, 8 };
static const char* const XN[3] = { "non", "com", "dly" };
static uint16_t lo[4][8][3][3], hi[4][8][3][3];
#define RUNS 8

int main() {
    printf("\nbus/bus-float5\n");
    printf("An SPU read used, a delay register's store X, N 0 3 8 no-ops, Timer 2, by SPU_DELAY's bits 8-10 (B) and COM_DELAY's fields (C): min..max over %d warm runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY), dly = read32(SPU_DELAY);
    for (int c = 0; c < 4; c++) for (int b = 0; b < 8; b++) for (int x = 0; x < 3; x++) for (int k = 0; k < 3; k++) {
        gen(x, NV[k]); ip_flush();
        const uint32_t cn = (com & ~0xFFFu) | CV[c], dn = (dly & ~0x700u) | ((uint32_t)b << 8);
        uint16_t l = 0xFFFF, h = 0;
        for (int i = 0; i <= RUNS; i++) {
            write32(SPU_DELAY, dn); write32(COM_DELAY, cn);
            const uint16_t t = (uint16_t)((Fn)code)(com, dly);
            write32(COM_DELAY, com); write32(SPU_DELAY, dly);
            if (i) { if (t < l) l = t; if (t > h) h = t; }
        }
        lo[c][b][x][k] = l; hi[c][b][x][k] = h;
    }
    const uint32_t c2 = read32(COM_DELAY), d2 = read32(SPU_DELAY);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM_DELAY %08x, after %08x; SPU_DELAY %08x, after %08x\n", (unsigned)com, (unsigned)c2, (unsigned)dly, (unsigned)d2);
    for (int c = 0; c < 4; c++) for (int b = 0; b < 8; b++) for (int x = 0; x < 3; x++) {
        printf("  S C %03X B %d X %s ", (unsigned)CV[c], b, XN[x]);
        for (int k = 0; k < 3; k++) { const int a = lo[c][b][x][k], z = hi[c][b][x][k]; if (a == z) printf(" %d", a); else printf(" %d..%d", a, z); }
        printf("\n");
    }
    printf("\nbus/bus-float5: Done.\n");
    for (;;) VSync(0);
}
