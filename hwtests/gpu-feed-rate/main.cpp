/*
 * gpu-feed-rate: THE GPU'S WORD INTAKE FED FASTER THAN IT TAKES - a polygon's last N words stored back to back.
 *
 * WHY. hwtests/gpu-degen-feed (the PSone, the SCPH-7501, the SCPH-7001 alike): a polygon's last four words back to back read 3
 * (triangles) to 5 (quads) cycles dearer from the last word than two nops apart, with area or without; this core the same
 * either way. Ridge Racer's replay stores its last four words back to back.
 *
 * WHAT. gpu-degen-feed's harness: the packet's last N words (N 0-8, up to its length) stored back to back from registers
 * loaded before the wait, the earlier ones a load apart; bit 26's first D after the last word. A flat triangle (20h, 4 words),
 * a shaded one (30h, 6), a 4-bit textured one (24h, 7), a 4-bit textured quad (2Ch, 9) - all with area - and a 4-bit sprite
 * 32 x 16 (65h, 4). Twice each. No assertions.
 *
 * READ IT. D(N) - D(0) is what N words back to back cost: a rate if it grows with N, a constant if not.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-feed-rate --emu`.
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
   the last b back to back from s0-s7 (loaded before the wait), delay D, read GPUSTAT. */
#define SLOTA(i) \
        "lw $t7, " #i "*4(%[w])\n" \
        "nop\n" \
        "sw $t7, 0x1810($t0)\n"
static uint32_t probeB(const uint32_t* w, uint32_t c, const uint32_t* v, uint32_t b, uint32_t s, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lw $s0, 0(%[v])\n" "lw $s1, 4(%[v])\n" "lw $s2, 8(%[v])\n" "lw $s3, 12(%[v])\n"
        "lw $s4, 16(%[v])\n" "lw $s5, 20(%[v])\n" "lw $s6, 24(%[v])\n" "lw $s7, 28(%[v])\n"
        "la $t9, 14f\n"
        "sll $t2, %[b], 2\n"
        "subu $t9, $t9, $t2\n"          /* 14f - 4 x b: the last b of the eight stores */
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
        "jr $t9\n"
        "nop\n"
        "sw $s0, 0x1810($t0)\n"
        "sw $s1, 0x1810($t0)\n"
        "sw $s2, 0x1810($t0)\n"
        "sw $s3, 0x1810($t0)\n"
        "sw $s4, 0x1810($t0)\n"
        "sw $s5, 0x1810($t0)\n"
        "sw $s6, 0x1810($t0)\n"
        "sw $s7, 0x1810($t0)\n"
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
        : [st] "=r"(st), [n] "+r"(n) : [w] "r"(w), [c] "r"(c), [b] "r"(b), [v] "r"(v), [s] "r"(s), [k] "r"(k)
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "memory");
    return st;
}

static const int NK = 5, NN = 9;
static const char* const KIND[NK] = { "ft", "gt", "tt", "tq", "spr" };
static const int LEN[NK] = { 4, 6, 7, 9, 4 };
static uint32_t TA[16], TB[8]; static uint32_t g_c = 0, g_b = 0;
static const uint32_t CL = (uint32_t)((480 << 6) | 0) << 16, PG = 0x0008u << 16;
static void setWay(int kind, int nb) {
    uint32_t t[16]; int n = 0;
    const uint32_t v0 = xy(262, 120), v1 = xy(341, 120), v2 = xy(273, 136), v3 = xy(360, 136);
    switch (kind) {
        case 0: t[n++] = 0x20808080u; t[n++] = v0; t[n++] = v1; t[n++] = v2; break;
        case 1: t[n++] = 0x30808080u; t[n++] = v0; t[n++] = 0x404040u; t[n++] = v1; t[n++] = 0x208020u; t[n++] = v2; break;
        case 2: t[n++] = 0x24808080u; t[n++] = v0; t[n++] = CL | 0x1010u; t[n++] = v1; t[n++] = PG | 0x1050u; t[n++] = v2; t[n++] = 0x2018u; break;
        case 3: t[n++] = 0x2C808080u; t[n++] = v0; t[n++] = CL | 0x1010u; t[n++] = v1; t[n++] = PG | 0x1050u; t[n++] = v2; t[n++] = 0x2018u; t[n++] = v3; t[n++] = 0x2058u; break;
        default: t[n++] = 0x65808080u; t[n++] = xy(100, 100); t[n++] = CL; t[n++] = xy(32, 16); break;
    }
    if (nb > n) nb = n;
    g_b = (uint32_t)nb; g_c = (uint32_t)(n - nb);
    for (int i = 0; i < (int)g_c; i++) TA[16 - g_c + i] = t[i];
    for (int i = 0; i < nb; i++) TB[8 - nb + i] = t[g_c + i];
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

static uint16_t D[NK][NN][2];
int main() {
    printf("\ngpu/gpu-feed-rate\n");
    printf("Polygons with area and a sprite, their last N words stored back to back (N 0-8), the rest a load apart: bit 26's first\n");
    printf("D after the last word, twice each. No assertions.\n\n");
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
    for (int k = 0; k < NK; k++) for (int nb = 0; nb < NN; nb++) for (int r = 0; r < 2; r++) {
        if (nb > LEN[k]) { D[k][nb][r] = 0; continue; }
        setWay(k, nb);
        if (r == 0) { once(64, 9000); once(64, 9000); }   /* the code warm, the CLUT and texels in */
        D[k][nb][r] = (uint16_t)search(64, 0, 4001);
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
    printf("  N     :    0        1        2        3        4        5        6        7        8\n");
    for (int k = 0; k < NK; k++) {
        printf("  %-4s  :", KIND[k]);
        for (int nb = 0; nb < NN; nb++) printf(" %u %u |", (unsigned)D[k][nb][0], (unsigned)D[k][nb][1]);
        printf("\n");
    }
    printf("\ngpu/gpu-feed-rate: Done.\n");
    for (;;) VSync(0);
}
