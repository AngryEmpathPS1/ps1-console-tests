/*
 * gpu-tri-scan: BIT 26 AT EVERY D ACROSS A LONG TRIANGLE'S END - is it monotonic?
 *
 * WHY. hwtests/gpu-tri-long (2026-11-17, two runs each): the PSone and the SCPH-7001 read its long triangles ~1 cycle a row dearer
 * (ft 384 x 16 at x 40: 1715) than the second SCPH-5501 (1700), each the same in both runs - but in hwtests/gpu-tri-wide all three
 * read that very triangle 1700. The two tests differ in their binary search's ceiling (16001 against 8001) and order. If GPUSTAT
 * bit 26 is not monotonic in D (set, then clear again, then set for good), a search lands on whichever edge its midpoints meet.
 *
 * WHAT. gpu-tri-long's harness (every word a load apart, the drawing area the whole of VRAM). Two triangles, the apex at the top
 * at x 40: flat 384 x 16 (20h) and shaded 384 x 16 (30h). For each, bit 26 after D for every D across a window round both
 * readings (flat 1660-1739, shaded 3430-3509), once each, as a string of 0 / 1 in tens. No assertions.
 *
 * READ IT. One edge (0s then 1s): bit 26 is monotonic and the two tests' readings must come from elsewhere. More: the GPU
 * reports ready inside the draw, and a binary search reads whichever edge it meets.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-tri-scan --emu`.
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

static uint32_t TA[16], TB[8]; static uint32_t g_c = 0, g_b = 0;
static void setWay(int kind) {
    uint32_t t[16]; int n = 0;
    const int W = 384, H = 16, x0 = 40;
    const uint32_t v1 = xy(x0 + W, 40), v2 = xy(x0, 40 + H), v3 = xy(x0 + W, 40 + H);
    if (kind == 0) { t[n++] = 0x20808080u; t[n++] = v1; t[n++] = v2; t[n++] = v3; }
    else { t[n++] = 0x30808080u; t[n++] = v1; t[n++] = 0x404040u; t[n++] = v2; t[n++] = 0x208020u; t[n++] = v3; }
    g_b = 0; g_c = (uint32_t)n;
    for (int i = 0; i < n; i++) TA[16 - n + i] = t[i];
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

static const int NK = 2, ND = 80;
static const uint32_t D0[NK] = { 1660, 3430 };
static char B[NK][ND + 1];
int main() {
    printf("\ngpu/gpu-tri-scan\n");
    printf("Flat and shaded 384 x 16 triangles at x 40, every word a load apart: GPUSTAT bit 26 after D for every D across their end,\n");
    printf("once each. No assertions.\n\n");
    const uint32_t stat0 = read32(GP1);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE);
    write16(T2_MODE, 0);
    write16(T0_MODE, 0x0003);   /* sysclock, sync mode 1: reset at the hblank gate's end */
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP0, 0x03000000u);   /* GP0(03h) Timing Control 0: GP1(00h) leaves it, and a test run before may have set it (2026-11-17: the
                                    PSone and the SCPH-7001 read every row ~1 cycle dear and bit 26 flickering at a long triangle's end) */
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    for (int q = 0; q < 4; q++) { waitReady(); write32(GP0, 0x02305070u); write32(GP0, xy((q & 1) * 512, (q >> 1) * 256)); write32(GP0, xy(512, 256)); }
    waitReady();
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u | (256u << 10));
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    for (int k = 0; k < NK; k++) {
        setWay(k);
        once(64, 9000); once(64, 9000);   /* the code warm */
        for (int i = 0; i < ND; i++) B[k][i] = (once(64, D0[k] + (uint32_t)i) & 0x04000000u) ? '1' : '0';
        B[k][ND] = 0;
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
    for (int k = 0; k < NK; k++) {
        printf("  %s from %u :", k ? "gt" : "ft", (unsigned)D0[k]);
        for (int i = 0; i < ND; i += 10) { char c[11]; for (int j = 0; j < 10; j++) c[j] = B[k][i + j]; c[10] = 0; printf(" %s", c); }
        printf("\n");
    }
    printf("\ngpu/gpu-tri-scan: Done.\n");
    for (;;) VSync(0);
}
