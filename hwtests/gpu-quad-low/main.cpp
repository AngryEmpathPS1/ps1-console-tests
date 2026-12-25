/*
 * gpu-quad-low: WIDE, LOW QUADS - what the second triangle of a quad a few rows high costs.
 *
 * WHY. hwtests/gpu-line-quad (the PSone, the SCPH-7501, the SCPH-7001 the same; 2026-11-15): Valkyrie Profile's shaded quad
 * 189 x 2 reads 729 cycles to bit 26's first D where v0.377.360 reads 660, the same quad flat 323 against 291, and its first
 * triangle alone 461 against 462. So the 69 is the second triangle's, in a shape no test here has timed: the quads measured
 * are W x 16 and a few squares (gpu-shape-time42 / 43). The replays' thin textured quads (15-27 fast here) may be the same.
 *
 * WHAT. gpu-line-quad's harness (words stored in the vertical blanking from a table; bit 26's first D searched) at the
 * game's place (the offset (0,256), E1 = 25Ch). A quad (0,0),(W,0),(0,H),(W,H) at (22,26), W 32, 96, 189 and H 1, 2, 3, 6, 16:
 *   fq    flat (28h)                   gq    shaded (38h, the game's colours)      tq    textured 15-bit raw (2Dh)
 *   ft2   its second triangle alone, flat (20h: v1, v2, v3)                         gt2   the same shaded (30h)
 *   gt1   its first triangle alone, shaded (30h: v0, v1, v2)
 * Twice each. No assertions.
 *
 * READ IT. A quad less its first triangle is what the second costs behind it; against the second alone, what the pair saves
 * or adds. By H at one W: a row's cost; by W at one H: a pixel's.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-quad-low --emu`.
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
#define SLOT(i) \
        "lw $t7, " #i "*4(%[w])\n" \
        "nop\n" \
        "sw $t7, 0x1810($t0)\n"
static uint32_t probe(const uint32_t* w, uint32_t c, uint32_t s, uint32_t n, uint32_t k) {
    uint32_t st;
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
        "subu $t8, $t8, $t2\n"          /* 9f - 12 x c: the first of the last c slots */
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
        SLOT(0) SLOT(1) SLOT(2) SLOT(3) SLOT(4) SLOT(5) SLOT(6) SLOT(7)
        SLOT(8) SLOT(9) SLOT(10) SLOT(11) SLOT(12) SLOT(13) SLOT(14) SLOT(15)
        "9:\n"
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
        : [st] "=r"(st), [n] "+r"(n) : [w] "r"(w), [c] "r"(c), [s] "r"(s), [k] "r"(k)
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "memory");
    return st;
}

static const uint32_t DITH = 0xE100025Cu;
static const int NK = 6, NW = 3, NH = 5;
static const char* const KIND[NK] = { "fq", "gq", "tq", "ft2", "gt2", "gt1" };
static const int WS[NW] = { 32, 96, 189 }, HS[NH] = { 1, 2, 3, 6, 16 };
static const uint32_t C0 = 0x00AFEBFFu, C1 = 0x0060D8FFu;
static uint32_t TAB[16]; static uint32_t g_c = 0;
static void setWay(int kind, int w, int h) {
    uint32_t t[16]; int n = 0;
    const uint32_t v0 = xy(22, 26), v1 = xy(22 + w, 26), v2 = xy(22, 26 + h), v3 = xy(22 + w, 26 + h);
    switch (kind) {
        case 0: t[n++] = 0x28000000u | C0; t[n++] = v0; t[n++] = v1; t[n++] = v2; t[n++] = v3; break;
        case 1: t[n++] = 0x38000000u | C0; t[n++] = v0; t[n++] = C1; t[n++] = v1; t[n++] = C0; t[n++] = v2; t[n++] = C1; t[n++] = v3; break;
        case 2: t[n++] = 0x2D808080u; t[n++] = v0; t[n++] = 0; t[n++] = v1; t[n++] = (0x0108u << 16) | (uint32_t)w;   /* page (512,0), 15-bit */
                t[n++] = v2; t[n++] = (uint32_t)h << 8; t[n++] = v3; t[n++] = ((uint32_t)h << 8) | (uint32_t)w; break;
        case 3: t[n++] = 0x20000000u | C0; t[n++] = v1; t[n++] = v2; t[n++] = v3; break;
        case 4: t[n++] = 0x30000000u | C1; t[n++] = v1; t[n++] = C0; t[n++] = v2; t[n++] = C1; t[n++] = v3; break;
        default: t[n++] = 0x30000000u | C0; t[n++] = v0; t[n++] = C1; t[n++] = v1; t[n++] = C0; t[n++] = v2; break;
    }
    g_c = (uint32_t)n;
    for (int i = 0; i < n; i++) TAB[16 - n + i] = t[i];   /* the words at the table's END: probe() runs its last g_c slots */
}
static uint32_t g_off = 1500u;
static void sync() {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < g_off) {} }
}
static uint32_t once(uint32_t s, uint32_t d) {
    waitReady(); write32(GP0, DITH);
    sync();
    const uint32_t n = d / 3, k = d - 3 * n;
    return probe(TAB, g_c, s, n, k);
}
static uint32_t search(uint32_t s, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (once(s, mid) & 0x04000000u) hi = mid; else lo = mid + 1;
    }
    return lo;
}

static uint16_t D[NK][NW][NH][2];
int main() {
    printf("\ngpu/gpu-quad-low\n");
    printf("Quads W x H (W 32, 96, 189; H 1, 2, 3, 6, 16) flat, shaded and textured, and their triangles alone: bit 26's first D\n");
    printf("after the last word, the words stored in the vertical blanking, twice each. No assertions.\n\n");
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
    /* the game's place: the drawing area the second buffer (0,256)-(319,495), the offset (0,256) */
    write32(GP0, 0xE3000000u | (256u << 10)); write32(GP0, 0xE4000000u | (495u << 10) | 319u); write32(GP0, 0xE5000000u | (256u << 11));
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    for (int k = 0; k < NK; k++) for (int w = 0; w < NW; w++) for (int h = 0; h < NH; h++) for (int r = 0; r < 2; r++) {
        setWay(k, WS[w], HS[h]);
        if (r == 0) { once(64, 15000); once(64, 15000); }   /* the code warm */
        D[k][w][h][r] = (uint16_t)search(64, 0, 14001);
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
    for (int k = 0; k < NK; k++) for (int w = 0; w < NW; w++) {
        printf("  %-3s %3d :", KIND[k], WS[w]);
        for (int h = 0; h < NH; h++) printf(" %u %u |", (unsigned)D[k][w][h][0], (unsigned)D[k][w][h][1]);
        printf("\n");
    }
    printf("\ngpu/gpu-quad-low: Done.\n");
    for (;;) VSync(0);
}
