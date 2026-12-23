/*
 * bus/bus-coldop3 - do slow reads in COLD code pay the recovery, hold and floating times? (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. Warm, a slow read that follows another pays what COM_DELAY's fields say (hwtests/exp1-read, slow-read, mem-delay). In the core a cold read taken into the line fills' stream skips that code
 * altogether. The scoreboard's bus cases store random fields, and their cold steps read up to 12 cycles too fast; bus-coldop / coldop2 ran with the kernel's short ones.
 *
 * WHAT IT DOES. As bus-coldop2 without the store: v1 = Timer 2 at word 8; no-ops to word 17 + W; read 1, used; read 2, D words behind it, used; 2 no-ops; a3 = Timer 2. While it runs, EXP1's, the
 * BIOS's, the SPU's and the CD's delay registers have bits 8-10 cleared but for T's, and COM_DELAY's low 12 bits are 111h with T's field at Fh:
 *   T non: none, 111h; rec: bit 8, 11Fh; hld: bit 9, 1F1h; flt: bit 10, F11h. All put back after each run (written after FlushCache, which runs from the ROM).
 *   T t D d A r1 r2 : a3 - v1 for W 0 1 2 3 over 10 cold runs, the least (no refresh in it), then /the commonest if that is another; M: the same warm
 *   r: cd 1F801800h lbu, spu 1F801DAEh lhu, bio BFC00100h lbu, ex1 BF000100h lbu, non: no read 2
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldop3`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define COM_DELAY 0x1F801020u
extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[96] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(uint32_t com, uint32_t val);
enum { SW = 0x2B, LW = 0x23, LBU = 0x24, LHU = 0x25, A0 = 4, A1 = 5, A3 = 7, T0 = 8, T4 = 12, T8 = 24, T9 = 25, V0 = 2, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static const uint32_t RA[5] = { 0x1F801800u, 0x1F801DAEu, 0xBFC00100u, 0xBF000100u, 0 };
static const int RO[5] = { LBU, LHU, LBU, LBU, 0 };
static const char* const RN[5] = { "cd ", "spu", "bio", "ex1", "non" };
#define T7 15
static const uint32_t DR[4] = { 0x1F801008u, 0x1F801010u, 0x1F801014u, 0x1F801018u };
static const uint32_t TB[4] = { 0, 0x100, 0x200, 0x400 }, TC[4] = { 0x111, 0x11F, 0x1F1, 0xF11 };
static const char* const TN[4] = { "non", "rec", "hld", "flt" };
static const int DV[2] = { 3, 7 };

static void gen(int st, int d, int r1, int r2, int w) {
    int n = 0;
    code[n++] = I(0x0F, 0, T9, 0x1F80); code[n++] = I(0x0F, 0, T8, RA[r1] >> 16); code[n++] = I(0x0F, 0, T7, RA[r2] >> 16);
    while (n < 8) code[n++] = 0;
    code[n++] = I(LHU, T9, V1, 0x1120);
    while (n < 16 + w) code[n++] = 0;
    code[n++] = st ? I(SW, T9, A0, 0x1020) : 0;
    const int at = n;
    code[n++] = I(RO[r1], T8, T4, RA[r1] & 0xFFFF); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    while (n < at + d) code[n++] = 0;
    code[n++] = r2 == 4 ? 0 : I(RO[r2], T7, T4, RA[r2] & 0xFFFF); code[n++] = 0; code[n++] = ((uint32_t)T4 << 21) | ((uint32_t)T4 << 11) | 0x24;
    code[n++] = 0; code[n++] = 0;
    code[n++] = I(LHU, T9, A3, 0x1120);
    code[n++] = 0; code[n++] = 0;
    code[n++] = 0x03E00008u; code[n++] = ((uint32_t)A3 << 21) | ((uint32_t)V1 << 16) | ((uint32_t)V0 << 11) | 0x23;
    while (n < 64) code[n++] = 0;
}

static uint16_t lo[2][4][2][4][5][4], hi[2][4][2][4][5][4];
#define RUNS 10

int main() {
    printf("\nbus/bus-coldop3\n");
    printf("Two slow reads D words apart, recovery / hold / floating time at 15 for every region, cold (T) and warm (M), at word W 0 1 2 3 of the line; Timer 2, least[/commonest] of %d cold runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    const uint32_t com = read32(COM_DELAY);
    uint32_t kd[4];
    for (int i = 0; i < 4; i++) kd[i] = read32(DR[i]);
    for (int m = 0; m < 2; m++) for (int s = 0; s < 4; s++) for (int d = 0; d < 2; d++) for (int a = 0; a < 4; a++) for (int b = 0; b < 5; b++) for (int w = 0; w < 4; w++) {
        gen(0, DV[d], a, b, w);
        ip_flush();
        uint16_t l = 0xFFFF, h = 0, all[RUNS];
        for (int i = 0; i < RUNS; i++) {
            for (volatile int d = 0; d < i; d++) {}
            if (!m) ip_flush();
            else ((Fn)code)(com, com);
            for (int j = 0; j < 4; j++) write32(DR[j], (kd[j] & ~0x700u) | TB[s]);
            write32(COM_DELAY, (com & ~0xFFFu) | TC[s]);
            const uint16_t t = (uint16_t)((Fn)code)(com, com);
            write32(COM_DELAY, com);
            for (int j = 0; j < 4; j++) write32(DR[j], kd[j]);
            all[i] = t;
        }
        int best = 0;
        for (int i = 0; i < RUNS; i++) { int c = 0; for (int j = 0; j < RUNS; j++) c += all[j] == all[i]; if (all[i] < l) l = all[i]; if (c > best || (c == best && all[i] < h)) { best = c; h = all[i]; } }
        lo[m][s][d][a][b][w] = l; hi[m][s][d][a][b][w] = h;
    }
    const uint32_t c2 = read32(COM_DELAY);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("COM_DELAY %08x, after %08x\n", (unsigned)com, (unsigned)c2);
    for (int s = 0; s < 4; s++) for (int d = 0; d < 2; d++) for (int a = 0; a < 4; a++) for (int b = 0; b < 5; b++) for (int m = 0; m < 2; m++) {
        printf("  %s %s D %d A %s %s ", m ? "M" : "T", TN[s], DV[d], RN[a], RN[b]);
        for (int w = 0; w < 4; w++) { const int x = lo[m][s][d][a][b][w], z = hi[m][s][d][a][b][w]; if (x == z) printf(" %d", x); else printf(" %d/%d", x, z); }
        printf("\n");
    }
    printf("\nbus/bus-coldop3: Done.\n");
    for (;;) VSync(0);
}
