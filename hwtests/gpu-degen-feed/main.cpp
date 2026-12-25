/*
 * gpu-degen-feed: A ZERO-AREA QUAD FED FAST - its last four words back to back against two nops apart.
 *
 * WHY. Ridge Racer's zero-height 4-bit quad (the fuzzer's replay, window 4; X 341, 262, 360, 273 at Y 120) reads 344 cycles on
 * every console with its last four words stored back to back (the replay's probe), and 329 with every word a load apart
 * (hwtests/gpu-degen-quad); this core 322 and 326 - the consoles 15 dearer fed fast, this core 4 cheaper.
 *
 * WHAT. gpu-degen-quad's harness; the packet's earlier words a load apart, its last four either two nops apart (apart) or back to
 * back from registers (bb): Ridge Racer's 4-bit quad (tq0), a flat (fq0) and a shaded (gq0) one on the same row, the same 4-bit
 * quad 16 rows tall (tq: area), a 4-bit triangle on one row (tt0) and one with area (tt). Twice each. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-degen-feed --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T0_COUNT 0x1F801100u
#define T0_MODE  0x1F801104u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() { const uint32_t t0 = now(); while ((read32(GP1) & 0x14000000u) != 0x14000000u && now() - t0 < 4000000u) {} }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }

/* From a fresh Timer 0 reset (T0 >= 200, then < 64), delay to T0 = s exactly (3-cycle loop, its remainder in nops), store
   the words (the last c of the sixteen slots: the jump into them is computed before the wait), delay D (n x 3 + k) and read
   GPUSTAT. */
/* From a fresh Timer 0 reset, delay to T0 = s exactly, store the first words (the last c of sixteen slots, a load apart), then
   the last four back to back from registers (b = 1) or a load apart too (b = 0: the same four through slots), delay D, read GPUSTAT. */
#define SLOTA(i) \
        "lw $t7, " #i "*4(%[w])\n" \
        "nop\n" \
        "sw $t7, 0x1810($t0)\n"
static uint32_t probeB(const uint32_t* w, uint32_t c, const uint32_t* v, uint32_t b, uint32_t s, uint32_t n, uint32_t k) {
    uint32_t st;
    const uint32_t v0 = v[0], v1 = v[1], v2 = v[2], v3 = v[3];
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "la $t1, 2f\n"
        "sll $t2, %[k], 2\n"
        "subu $t1, $t1, $t2\n"
        "la $t8, 9f\n"
        "sll $t2, %[c], 2\n"
        "subu $t8, $t8, $t2\n"
        "sll $t2, %[c], 3\n"
        "subu $t8, $t8, $t2\n"
        "5:\n"
        "lhu $t3, 0x1100($t0)\n"
        "nop\n"
        "sltiu $t5, $t3, 200\n"
        "bnez $t5, 5b\n"
        "nop\n"
        "6:\n"
        "lhu $t3, 0x1100($t0)\n"
        "nop\n"
        "sltiu $t5, $t3, 64\n"
        "beqz $t5, 6b\n"
        "nop\n"
        "lhu $t3, 0x1100($t0)\n"
        "nop\n"
        "subu $t4, %[s], $t3\n"
        "7:\n"
        "addiu $t4, $t4, -3\n"
        "bgtz $t4, 7b\n"
        "nop\n"
        "la $t6, 8f\n"
        "sll $t5, $t4, 2\n"
        "addiu $t6, $t6, -8\n"
        "subu $t6, $t6, $t5\n"
        "jr $t6\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "8:\n"
        "jr $t8\n"
        "nop\n"
        SLOTA(0) SLOTA(1) SLOTA(2) SLOTA(3) SLOTA(4) SLOTA(5) SLOTA(6) SLOTA(7)
        SLOTA(8) SLOTA(9) SLOTA(10) SLOTA(11) SLOTA(12) SLOTA(13) SLOTA(14) SLOTA(15)
        "9:\n"
        "beqz %[b], 13f\n"
        "nop\n"
        "sw %[v0], 0x1810($t0)\n"
        "sw %[v1], 0x1810($t0)\n"
        "sw %[v2], 0x1810($t0)\n"
        "sw %[v3], 0x1810($t0)\n"
        "b 14f\n"
        "nop\n"
        "13:\n"
        "sw %[v0], 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "sw %[v1], 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "sw %[v2], 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "sw %[v3], 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "14:\n"
        "beqz %[n], 3f\n"
        "nop\n"
        "4:\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "3:\n"
        "jr $t1\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "2:\n"
        "lw %[st], 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [st] "=r"(st), [n] "+r"(n) : [w] "r"(w), [c] "r"(c), [b] "r"(b), [v0] "r"(v0), [v1] "r"(v1), [v2] "r"(v2), [v3] "r"(v3), [s] "r"(s), [k] "r"(k)
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "memory");
    return st;
}

static const int NK = 6, NB = 2;
static const char* const KIND[NK] = { "tq0", "fq0", "gq0", "tq", "tt0", "tt" };
static uint32_t TA[16], TB[4]; static uint32_t g_c = 0, g_b = 0;
static const uint32_t CL = (uint32_t)((480 << 6) | 0) << 16, PG = 0x0008u << 16;
static void setWay(int kind) {
    uint32_t t[16]; int n = 0;
    const int area = kind == 3 || kind == 5;
    const uint32_t v0 = xy(341, 120), v1 = xy(262, 120), v2 = xy(360, area ? 136 : 120), v3 = xy(273, area ? 136 : 120);
    switch (kind) {
        case 0: case 3: t[n++] = 0x2C808080u; t[n++] = v0; t[n++] = CL | 0x1010u; t[n++] = v1; t[n++] = PG | 0x1050u; t[n++] = v2; t[n++] = 0x1018u; t[n++] = v3; t[n++] = 0x1058u; break;
        case 1: t[n++] = 0x28808080u; t[n++] = v0; t[n++] = v1; t[n++] = v2; t[n++] = v3; break;
        case 2: t[n++] = 0x38808080u; t[n++] = v0; t[n++] = 0x404040u; t[n++] = v1; t[n++] = 0x208020u; t[n++] = v2; t[n++] = 0x802020u; t[n++] = v3; break;
        default: t[n++] = 0x24808080u; t[n++] = v0; t[n++] = CL | 0x1010u; t[n++] = v1; t[n++] = PG | 0x1050u; t[n++] = v2; t[n++] = 0x1018u; break;
    }
    g_c = (uint32_t)(n - 4);
    for (int i = 0; i < (int)g_c; i++) TA[16 - g_c + i] = t[i];
    for (int i = 0; i < 4; i++) TB[i] = t[g_c + i];
}
static uint32_t g_off = 1500u;
static void sync() {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < g_off) {} }
}
static uint32_t once(uint32_t s, uint32_t d) {
    waitReady(); write32(GP0, 0xE1000008u);
    sync();
    const uint32_t n = d / 3, k = d - 3 * n;
    return probeB(TA, g_c, TB, g_b, s, n, k);
}
static uint32_t search(uint32_t s, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (once(s, mid) & 0x04000000u) hi = mid; else lo = mid + 1;
    }
    return lo;
}

static uint16_t D[NK][NB][2];
int main() {
    printf("\ngpu/gpu-degen-feed\n");
    printf("Ridge Racer's zero-height quad and its kin, the last four words two nops apart or back to back: bit 26's first D after the\n");
    printf("last word, twice each. No assertions.\n\n");
    const uint32_t stat0 = read32(GP1);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE);
    write16(T2_MODE, 0);
    write16(T0_MODE, 0x0003);   /* sysclock, sync mode 1: reset at the hblank gate's end */
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    for (int q = 0; q < 4; q++) { waitReady(); write32(GP0, 0x02305070u); write32(GP0, xy((q & 1) * 512, (q >> 1) * 256)); write32(GP0, xy(512, 256)); }
    waitReady();
    write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (239u << 10) | 319u); write32(GP0, 0xE5000000u);
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u | (256u << 10));
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    for (int k = 0; k < NK; k++) for (int b = 0; b < NB; b++) for (int r = 0; r < 2; r++) {
        setWay(k); g_b = (uint32_t)b;
        if (r == 0) { once(64, 9000); once(64, 9000); }   /* the code warm, the CLUT in */
        D[k][b][r] = (uint16_t)search(64, 0, 4001);
    }
    waitReady();
    write32(GP0, 0xE1000400u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u);
    write32(GP0, 0x02000000u); write32(GP0, xy(0, 0)); write32(GP0, xy(1023, 511));
    waitReady();
    write32(GP1, 0x08000000u | ((stat0 >> 17) & 0x3F) | (((stat0 >> 16) & 1) << 6) | (((stat0 >> 14) & 1) << 7));
    write32(GP1, 0x03000000u | ((stat0 >> 23) & 1));
    waitReady();
    write16(T0_MODE, m0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("        :  apart    back to back\n");
    for (int k = 0; k < NK; k++) {
        printf("  %-4s  :", KIND[k]);
        for (int b = 0; b < NB; b++) printf(" %u %u |", (unsigned)D[k][b][0], (unsigned)D[k][b][1]);
        printf("\n");
    }
    printf("\ngpu/gpu-degen-feed: Done.\n");
    for (;;) VSync(0);
}
