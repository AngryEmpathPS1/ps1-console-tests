/*
 * cpu/io-stnrdc2 - how long does each queued on-die store hold the bus in COLD code, by its register block? (2026-12-23, the clock-map session
 * for cold-io, AngryEmpath's project.)
 *
 * WHY. hwtests/io-stnrdc (SCPH-1001, 7001, 7501, alike): a cold on-die read waits for the queued stores to its own 64-byte block, 2 cycles a store.
 * This core spaces cold stores to OTHER blocks 3 apart. A read that passes them cannot show it; a store of its own block queued LAST can: the
 * read waits for that one, which waits for all of them.
 *
 * WHAT IT DOES. As io-stnrdc. A block built in RAM, the I-cache flushed before every run, interrupts off, Timer 2 at the system clock. Lines of four words:
 * a2 = Timer 2 at a line's word 0; no-ops; K stores back to back; the READ, lhu Timer 2, at word W of a line; no-ops to the line's end; the next
 * line: a3 = Timer 2. With N 1 that next line and the ones behind it are run once after the flush, so they are cached.
 *   S  own: Timer 1's target 1118h, the read's block, every store;  dmo: DMA0 MADR 1080h, the last store own;  meo: CD_DELAY 1018h, the last own;
 *      odm: the first own, then DMA0 MADR - each register's own value put back
 *   N  0 the next line not cached, 1 cached;  W 0-3;  K 0-3
 *   S s N n W w  s <read - a2 for K 0 1 2 3>  e <a3 - a2 for K 0 1 2 3>      the commonest of 24 runs; a * where it is under half of them
 * No assertions - compare against your emulator.
 *
 * READ IT LIKE THIS. dmo and meo as own: every store holds the bus alike. Later by one a store ahead: those hold it a cycle longer.
 *
 * THE RULE: run it here first: `node hwtests/run.js io-stnrdc2`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[80] __attribute__((aligned(64)));
typedef uint32_t (*Fn)(void);
enum { SW = 0x2B, SH = 0x29, LW = 0x23, LHU = 0x25, T0 = 8, T1 = 9, T2 = 10, T3 = 11, A2 = 6, A3 = 7, T9 = 25, V0 = 2, V1 = 3 };
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int fn, int rs, int rt, int rd, int sa) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | ((uint32_t)sa << 6) | (uint32_t)fn; }
#define START 16      /* a2's word: a line's word 0 */
#define LINE  28      /* the read's line */
#define TAIL  32      /* the line behind it */
#define STUB  64      /* lui t9; j TAIL: runs the tail alone, so its lines are cached (the tail reads through t9) */

static void gen(int s, int w, int k) {
    for (int i = 0; i < 80; i++) code[i] = 0;
    code[0] = I(0x0F, 0, T9, 0x1F80);
    code[1] = I(LW, T9, T0, 0x1018); code[2] = I(LW, T9, T1, 0x1080); code[3] = I(LHU, T9, T2, 0x1118);
    code[START] = I(LHU, T9, A2, 0x1120);
    for (int i = 0; i < k; i++) {
        const int own = s == 0 || (s == 3 ? i == k - 1 : i == 0);   /* i 0 is the store right before the read */
        code[LINE + w - 1 - i] = own ? I(SH, T9, T2, 0x1118) : s == 2 ? I(SW, T9, T0, 0x1018) : I(SW, T9, T1, 0x1080);
    }
    code[LINE + w] = I(LHU, T9, T3, 0x1120);
    code[STUB] = I(0x0F, 0, T9, 0x1F80); code[STUB + 1] = 0x08000000u | ((((uint32_t)&code[TAIL]) >> 2) & 0x03FFFFFFu); code[STUB + 2] = 0;
    int n = TAIL;
    code[n++] = I(LHU, T9, A3, 0x1120); code[n++] = 0; code[n++] = 0;
    code[n++] = R(0x23, T3, A2, T3, 0); code[n++] = R(0x23, A3, A2, A3, 0);      /* subu t3, t3, a2; subu a3, a3, a2 */
    code[n++] = I(0x0C, T3, T3, 0xFFFF); code[n++] = I(0x0C, A3, A3, 0xFFFF);    /* andi */
    code[n++] = R(0x00, 0, T3, V0, 16);                                          /* sll v0, t3, 16 */
    code[n++] = 0x03E00008u; code[n++] = R(0x25, V0, A3, V0, 0);                 /* jr ra; or v0, v0, a3 */
}

#define RUNS 24
static uint16_t vs[RUNS], ve[RUNS];
static int mode(const uint16_t* v, int* cnt) {
    int best = 0, bc = 0;
    for (int i = 0; i < RUNS; i++) { int c = 0; for (int j = 0; j < RUNS; j++) if (v[j] == v[i]) c++; if (c > bc || (c == bc && v[i] < best)) { bc = c; best = v[i]; } }
    *cnt = bc; return best;
}
static const char* const SN[4] = { "own", "dmo", "meo", "odm" };
static uint16_t rs[4][2][4][4], re[4][2][4][4]; static uint8_t cs[4][2][4][4], ce[4][2][4][4];

int main() {
    printf("\ncpu/io-stnrdc2\n");
    printf("K on-die stores S, then a Timer 2 read at word W, cold; N 1: the next line cached. s: the read, e: the next line's read, K 0 1 2 3.\n");
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (int s = 0; s < 4; s++) for (int nx = 0; nx < 2; nx++) for (int w = 0; w < 4; w++) for (int k = 0; k < 4; k++) {
        gen(s, w, k);
        for (int i = 0; i < RUNS; i++) {
            ip_flush();
            if (nx) ((Fn)&code[STUB])();
            const uint32_t v = ((Fn)code)();
            vs[i] = (uint16_t)(v >> 16); ve[i] = (uint16_t)v;
        }
        int c; rs[s][nx][w][k] = (uint16_t)mode(vs, &c); cs[s][nx][w][k] = (uint8_t)c; re[s][nx][w][k] = (uint16_t)mode(ve, &c); ce[s][nx][w][k] = (uint8_t)c;
    }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    for (int s = 0; s < 4; s++) for (int nx = 0; nx < 2; nx++) for (int w = 0; w < 4; w++) {
        printf("  S %s N %d W %d  s", SN[s], nx, w);
        for (int k = 0; k < 4; k++) printf(" %d%s", rs[s][nx][w][k], cs[s][nx][w][k] * 2 < RUNS ? "*" : "");
        printf("  e");
        for (int k = 0; k < 4; k++) printf(" %d%s", re[s][nx][w][k], ce[s][nx][w][k] * 2 < RUNS ? "*" : "");
        printf("\n");
    }
    printf("\ncpu/io-stnrdc2: Done.\n");
    for (;;) VSync(0);
}
