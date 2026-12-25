/*
 * gpu-quad-gap: WHEN A POLYGON'S SET-UP STARTS - at its last word, or before it.
 *
 * WHY. hwtests/gpu-quad-low and gpu-clip-edge (the PSone, the SCPH-7501, the SCPH-7001 alike), their words stored a load
 * apart (lw, nop, sw): quads read 6-22 cycles under this core from the last word - a flat 189 x 2 quad 7 (323 / 330), shaded
 * 17 (729 / 746), a textured 32 x 1 19 (250 / 269) - where the triangles alone read the core's to 1-3. One word after the
 * first triangle's (flat) ~7, two (shaded, textured) ~17-19: as if the quad's set-up began with its first triangle's words in.
 *
 * WHAT. gpu-quad-low's harness and place; the last t words of the packet stored after a wait of e x 3 cycles (e 0, 1, 2, 4,
 * 8, 16, 32, 64), bit 26's first D after the last word:
 *   fq 1   flat quad 189 x 2, its fourth vertex late          gq 2   shaded quad 189 x 2, its fourth colour and vertex late
 *   gq 4   shaded, its third and fourth colours and vertices  tq 2   textured 15-bit quad 32 x 1, its fourth vertex and UV late
 *   gt 2   a shaded triangle (its first), its third colour and vertex late
 *   ft 1   a flat triangle, its third vertex late            fq 3   flat quad, its second, third and fourth vertices late
 * Twice each. No assertions.
 *
 * READ IT. If the set-up runs from the first triangle's words, D falls by the wait until the wait covers it (fq 1, gq 2, tq 2),
 * and stays put where the late words are the first triangle's own (gt 2, ft 1, gq 4, fq 3).
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-quad-gap --emu`.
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
/* From a fresh Timer 0 reset, delay to T0 = s exactly, store the first words (the last c of sixteen slots A), wait e x 3
   cycles, store the rest (the last t of four slots B), delay D (n x 3 + k) and read GPUSTAT. */
#define SLOTA(i) \
        "lw $t7, " #i "*4(%[w])\n" \
        "nop\n" \
        "sw $t7, 0x1810($t0)\n"
#define SLOTB(i) \
        "lw $t7, " #i "*4(%[v])\n" \
        "nop\n" \
        "sw $t7, 0x1810($t0)\n"
static uint32_t probe2(const uint32_t* w, uint32_t c, const uint32_t* v, uint32_t t, uint32_t e, uint32_t s, uint32_t n, uint32_t k) {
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
        "subu $t8, $t8, $t2\n"          /* 9f - 12 x c */
        "la $t9, 11f\n"
        "sll $t2, %[t], 2\n"
        "subu $t9, $t9, $t2\n"
        "sll $t2, %[t], 3\n"
        "subu $t9, $t9, $t2\n"          /* 11f - 12 x t */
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
        "beqz %[e], 10f\n"
        "nop\n"
        "12:\n"
        "addiu %[e], %[e], -1\n"
        "bnez %[e], 12b\n"
        "nop\n"
        "10:\n"
        "jr $t9\n"
        "nop\n"
        SLOTB(0) SLOTB(1) SLOTB(2) SLOTB(3)
        "11:\n"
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
        : [st] "=r"(st), [n] "+r"(n), [e] "+r"(e) : [w] "r"(w), [c] "r"(c), [v] "r"(v), [t] "r"(t), [s] "r"(s), [k] "r"(k)
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
    return st;
}

static const uint32_t DITH = 0xE100025Cu;
static const int NK = 7, NE = 8;
static const char* const KIND[NK] = { "fq 1", "gq 2", "gq 4", "tq 2", "gt 2", "ft 1", "fq 3" };
static const uint32_t ES[NE] = { 0, 1, 2, 4, 8, 16, 32, 64 };   /* x 3 cycles */
static const uint32_t C0 = 0x00AFEBFFu, C1 = 0x0060D8FFu;
static uint32_t TA[16], TB[4]; static uint32_t g_c = 0, g_t = 0;
static void setWay(int kind) {
    uint32_t a[16]; int n = 0, tl = 0;
    const int W = kind == 3 ? 32 : 189, H = kind == 3 ? 1 : 2;
    const uint32_t v0 = xy(22, 26), v1 = xy(22 + W, 26), v2 = xy(22, 26 + H), v3 = xy(22 + W, 26 + H);
    switch (kind) {
        case 0: a[n++] = 0x28000000u | C0; a[n++] = v0; a[n++] = v1; a[n++] = v2; a[n++] = v3; tl = 1; break;
        case 1: case 2: a[n++] = 0x38000000u | C0; a[n++] = v0; a[n++] = C1; a[n++] = v1; a[n++] = C0; a[n++] = v2; a[n++] = C1; a[n++] = v3; tl = kind == 1 ? 2 : 4; break;
        case 3: a[n++] = 0x2D808080u; a[n++] = v0; a[n++] = 0; a[n++] = v1; a[n++] = (0x0108u << 16) | (uint32_t)W;
                a[n++] = v2; a[n++] = (uint32_t)H << 8; a[n++] = v3; a[n++] = ((uint32_t)H << 8) | (uint32_t)W; tl = 2; break;
        case 4: a[n++] = 0x30000000u | C0; a[n++] = v0; a[n++] = C1; a[n++] = v1; a[n++] = C0; a[n++] = v2; tl = 2; break;
        case 5: a[n++] = 0x20000000u | C0; a[n++] = v0; a[n++] = v1; a[n++] = v2; tl = 1; break;
        default: a[n++] = 0x28000000u | C0; a[n++] = v0; a[n++] = v1; a[n++] = v2; a[n++] = v3; tl = 3; break;
    }
    g_c = (uint32_t)(n - tl); g_t = (uint32_t)tl;
    for (int i = 0; i < (int)g_c; i++) TA[16 - g_c + i] = a[i];
    for (int i = 0; i < tl; i++) TB[4 - tl + i] = a[g_c + i];
}
static uint32_t g_off = 1500u, g_e = 0;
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
    return probe2(TA, g_c, TB, g_t, g_e, s, n, k);
}
static uint32_t search(uint32_t s, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (once(s, mid) & 0x04000000u) hi = mid; else lo = mid + 1;
    }
    return lo;
}

static uint16_t D[NK][NE][2];
int main() {
    printf("\ngpu/gpu-quad-gap\n");
    printf("Quads and triangles with a wait of e x 3 cycles before their last words (e 0..64): bit 26's first D after the last word,\n");
    printf("the words stored in the vertical blanking, twice each. No assertions.\n\n");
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
    write32(GP0, 0xE3000000u | (256u << 10)); write32(GP0, 0xE4000000u | (495u << 10) | 319u); write32(GP0, 0xE5000000u | (256u << 11));
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    for (int k = 0; k < NK; k++) for (int e = 0; e < NE; e++) for (int r = 0; r < 2; r++) {
        setWay(k); g_e = ES[e];
        if (r == 0) { once(64, 9000); once(64, 9000); }   /* the code warm */
        D[k][e][r] = (uint16_t)search(64, 0, 4001);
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
    printf("  e x 3 :");
    for (int e = 0; e < NE; e++) printf(" %7u  ", (unsigned)ES[e] * 3);
    printf("\n");
    for (int k = 0; k < NK; k++) {
        printf("  %-5s :", KIND[k]);
        for (int e = 0; e < NE; e++) printf(" %u %u |", (unsigned)D[k][e][0], (unsigned)D[k][e][1]);
        printf("\n");
    }
    printf("\ngpu/gpu-quad-gap: Done.\n");
    for (;;) VSync(0);
}
