/*
 * bus/bus-coldop9 - does the ADDRESS SEGMENT decide whether a read goes ahead of the store in front of it in cold code? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-coldop8: a slow read put off by the next line's fill goes ahead of the store in front of it, for all five regions, all read through KUSEG (1Fxxxxxxh). In bus-coldop the same pair does so for the CD and the SPU
 * (read through KUSEG) and does not for BIOS and EXP1 (read there through KSEG1, BFxxxxxxh). Region or segment? This changes the segment and nothing else.
 *
 * WHAT IT DOES. Interrupts off, FlushCache before every cold run; v1 = Timer 2 at word 8; no-ops to word 16 + W; a store to a delay register; G no-ops; a byte read of the region, used; 2 no-ops;
 * a3 = Timer 2. The register is put back behind every run, before the next FlushCache.
 *   T R r A a B b V v G g : a3 - v1 for W 0 1 2 3 (the store's word) over 10 cold runs, the least, then /the commonest if that is another;  M: the same warm
 *   R cd (1F801803h, register 1F801018h), spu (1F801C0Eh, 14h), ex2 (1F802000h, 1Ch), bio (1FC00100h, 10h), die (1F801074h, I_MASK, with the CD's register stored)
 *   A the read's segment, B the store's: 0 KUSEG (0xxxxxxxh), 8 KSEG0 (8xxxxxxxh), A KSEG1 (Axxxxxxxh)
 *   V 0: the register's own value;  1: its read time field (bits 4-7) at 15
 *   G 0 1
 * READ IT. W 2 G 0, W 2 G 1 and W 3 G 0 are the cells where a read passes; V 1 - V 0 is 0 where it ran with the old value.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop9`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[96] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t val);
enum { SW = 0x2B, LBU = 0x24, LHU = 0x25, A0 = 4, A3 = 7, T4 = 12, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static const char* const RN[5] = { "cd ", "spu", "ex2", "bio", "die" };
static const char SN[3] = { '0', '8', 'A' };
static const uint32_t REG[5] = { 0x18, 0x14, 0x1C, 0x10, 0x18 }, HI[5] = { 0x1F80, 0x1F80, 0x1F80, 0x1FC0, 0x1F80 }, SEG[3] = { 0, 0x8000, 0xA000 };
static const int LOW[5] = { 0x1803, 0x1C0E, 0x2000, 0x0100, 0x1074 };

static void gen(int r, int a, int b, int g, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, (int)(HI[r] | SEG[a])); code[n++] = I(0x0F, 0, T7, (int)(0x1F80 | SEG[b]));
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = I(SW, T7, A0, 0x1000 + (int)REG[r]);
    for (int i = 0; i < g; i++) code[n++] = 0;
    code[n++] = I(LBU, T8, T4, LOW[r]); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

static uint16_t lo[2][5][3][3][2][2][4], hi[2][5][3][3][2][2][4];
#define RUNS 10

int main() {
    printf("\nbus/bus-coldop9\n");
    printf("A delay register's store (segment B), G no-ops, a read (segment A), cold (T) and warm (M), the store at word W 0 1 2 3; least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    uint32_t own[5];
    for (int r = 0; r < 5; r++) own[r] = read32(0x1F801000u + REG[r]);
    for (int m = 0; m < 2; m++) for (int r = 0; r < 5; r++) for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) for (int v = 0; v < 2; v++) for (int g = 0; g < 2; g++) for (int w = 0; w < 4; w++) {
        const uint32_t at = 0x1F801000u + REG[r], was = own[r], val = v ? (was | 0xF0u) : was;
        gen(r, a, b, g, w);
        ip_flush();
        uint16_t l = 0xFFFF, c = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int d = 0; d < i; d++) {}
            if (!m) ip_flush();
            else { ((Fn)code)(val); write32(at, was); (void)read32(at); }
            all[i] = (uint16_t)((Fn)code)(val);
            write32(at, was); (void)read32(at);
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int x = 0; for (int j = 0; j < RUNS; j++) x += all[j] == all[i]; if (all[i] < l) l = all[i]; if (x > best || (x == best && all[i] < c)) { best = x; c = all[i]; } }
        lo[m][r][a][b][v][g][w] = l; hi[m][r][a][b][v][g][w] = c;
    }
    int bad = 0;
    for (int r = 0; r < 5; r++) bad += read32(0x1F801000u + REG[r]) != own[r];
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("registers changed by the test: %d\n", bad);
    for (int m = 0; m < 2; m++) for (int r = 0; r < 5; r++) for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) for (int v = 0; v < 2; v++) for (int g = 0; g < 2; g++) {
        printf("  %s R %s A %c B %c V %d G %d ", m ? "M" : "T", RN[r], SN[a], SN[b], v, g);
        for (int w = 0; w < 4; w++) { const int x = lo[m][r][a][b][v][g][w], z = hi[m][r][a][b][v][g][w]; if (x == z) printf(" %d", x); else printf(" %d/%d", x, z); }
        printf("\n");
    }
    printf("\nbus/bus-coldop9: Done.\n");
    for (;;) VSync(0);
}
