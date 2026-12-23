/*
 * bus/bus-coldslot2 - an access in a jump's delay slot: f entered at every word of its line, by jalr, j and a taken branch, cold and cached. (2026-12-23, the clock-map session, AngryEmpath's project.)
 *
 * WHY. hwtests/bus-coldslot (SCPH-1001 = 7001 = 7501-u2): f not cached, entered at word 2, an I/O read in the slot: 1 cycle more than at word 0 (a short fill), a RAM read not. And with f cached a store in the slot
 * holds the timer read behind it a cycle less than the same store in straight code does.
 *
 * WHAT IT DOES. As bus-coldslot without X and without the reader, but run once whole; then (H 0) code 4,096 bytes on throws f out of the cache, the caller stays: Timer 2, no-ops, the jump, K in its slot, f from word W: D no-ops, Timer 2.
 *   G: jr = jalr, j = j, br = a taken beq.   S: the jump's word (0, or 2: the slot is the line's last word).   H 0: f never run, H 1: f cached.
 *   K: --, ist = lw 1F801070h, ram = lw, cd = lbu 1F801803h, sw = sw to RAM, swt = sw to Timer 2's target.
 *   A row: K H G S, then for W 0 1 2 3 the cycles at D 0 1 2 3 4 over 8 runs, each started later against the DRAM refresh: the least, then /the commonest if that is another.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-coldslot2`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t pool[1152] __attribute__((aligned(2048)));   /* f at 0, the caller at 400h, the data at 600h: apart in the cache; at 1000h what throws f out */
static uint32_t* const code = pool;
static uint32_t* const call = pool + 0x100;
static uint32_t* const evict = pool + 0x400;
enum { LW = 0x23, LBU = 0x24, LHU = 0x25, SW = 0x2B, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T3 = 11, T5 = 13, T7 = 15, T8 = 24, T9 = 25, V0 = 2, V1 = 3, RA = 31 };
typedef uint32_t (*Fn)(void* f, void* two, void* own);
static uint32_t I(int op, int rs, int rt, int im) { return ((uint32_t)op << 26) | ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | (uint32_t)(im & 0xFFFF); }
static uint32_t R(int rs, int rt, int rd, int f) { return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) | ((uint32_t)rd << 11) | (uint32_t)f; }
#define RUNS 8
#define KS 6
#define DS 5
#define GS 3
static const char* const KN[KS] = { "-- ", "ist", "ram", "cd ", "sw ", "swt" };
static const char* const GN[GS] = { "jr", "j ", "br" };

static uint32_t genK(int k) {
    switch (k) {
        case 1: return I(LW, T8, T0, 0x1070);
        case 2: return I(LW, T7, T0, 128);
        case 3: return I(LBU, T8, T0, 0x1803);
        case 4: return I(SW, T7, 0, 128);
        case 5: return I(SW, T8, 0, 0x1128);
    }
    return 0;
}
static void genF(int d, int w) {
    for (int i = 0; i < 64; i++) code[i] = 0;
    int n = w + d;
    code[n++] = I(LHU, T8, A3, 0x1120);
    code[n++] = 0; code[n++] = R(RA, 0, 0, 0x08);
}
static void genCall(int k, int g, int s, int w) {
    for (int i = 0; i < 64; i++) call[i] = 0;
    const int j = 12 + s; const uint32_t back = (uint32_t)(call + j + 2);
    call[0] = R(RA, 0, T3, 0x25); call[1] = R(A2, 0, T7, 0x25); call[2] = I(0x0F, 0, T8, 0x1F80); call[3] = 0;
    call[4] = I(LHU, T8, V1, 0x1120);
    call[8] = I(0x0F, 0, RA, back >> 16); call[9] = I(0x0D, RA, RA, back);
    call[j] = g == 0 ? R(A0, 0, RA, 0x09) : g == 1 ? (((uint32_t)2 << 26) | (((uint32_t)(code + w) >> 2) & 0x3FFFFFF)) : I(0x04, 0, 0, (int)(code + w - call) - j - 1);
    call[j + 1] = genK(k);
    call[20] = R(T3, 0, 0, 0x08); call[21] = R(A3, V1, V0, 0x23);
    for (int i = 0; i < 32; i++) evict[i] = 0;
    evict[24] = R(RA, 0, 0, 0x08);
}

int main() {
    printf("\nbus/bus-coldslot2\n");
    printf("A jump G at word S with K in its slot, f (H 0: not in the cache, H 1: cached) from word W: D no-ops, Timer 2. For W 0 1 2 3: cycles at D 0 1 2 3 4, least[/commonest] of %d runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    for (int h = 0; h < 2; h++) for (int k = 0; k < KS; k++) for (int g = 0; g < GS; g++) for (int s = 0; s < 4; s += 2) {
        printf("  K %s H %d G %s S %d", KN[k], h, GN[g], s);
        for (int w = 0; w < 4; w++) { printf("  W%d", w); for (int di = 0; di < DS; di++) {
            uint16_t all[RUNS], lo = 0xFFFF, c = 0;
            EnterCriticalSection();
            genF(di, w); genCall(k, g, s, w);
            for (int i = 0; i < RUNS; i++) {
                for (volatile int z = 0; z < i; z++) {}
                ip_flush();
                ((Fn)call)(code + w, 0, pool + 0x180);
                if (!h) ((Fn)evict)(0, 0, 0);
                all[i] = (uint16_t)((Fn)call)(code + w, 0, pool + 0x180);
            }
            ExitCriticalSection();
            int best = 0;
            for (int i = 0; i < RUNS; i++) { int n = 0; for (int j = 0; j < RUNS; j++) n += all[j] == all[i]; if (all[i] < lo) lo = all[i]; if (n > best || (n == best && all[i] < c)) { best = n; c = all[i]; } }
            printf(" %d", lo); if (lo != c) printf("/%d", c);
        } }
        printf("\n");
    }
    restoreTimer(2, prevT2);
    printf("\nbus/bus-coldslot2: Done.\n");
    for (;;) VSync(0);
}
