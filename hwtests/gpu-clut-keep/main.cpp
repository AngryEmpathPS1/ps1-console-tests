/*
 * gpu-clut-keep: WHAT AN 8-BIT SPRITE'S CLUT COSTS AGAIN behind sprites that used other CLUTs - 4-bit ones and 8-bit ones.
 *
 * WHY. The console fuzzer's replay of Valkyrie Profile (hwtests/gpu-replay window 11 and its variants; the second SCPH-5501,
 * the PSone, the SCPH-7501): an 8-bit 48x16 sprite (CLUT 7870h) behind nine 4-bit sprites of other CLUTs reads 1,419 cycles,
 * 23 over the same sprite with nothing between (1,396) and 247 under it behind GP0(01h) (1,665). hwtests/gpu-tex-flush / -2 /
 * -3 (the same consoles) say the texture page change between them empties the texel cache every time, as this core does, so
 * the replay's sprite is refilling its texels in all three - and the 247-270 between its rows is the size of a 256-entry CLUT
 * load (gpu-tex-flush's GP0(01h) row: 1,650 against 1,379). This core reloads the whole 8-bit CLUT behind any other CLUT
 * (1,666 = the cold row); the consoles pay 23.
 *
 * WHAT. gpu-tex-flush2's harness: an 8-bit 48x16 sprite of page 9 with CLUT A (0,240) drawn, then one thing, then the SAME
 * sprite timed (bit 26's exact D in the vertical blanking). Every way changes the page's depth and back, so the texels
 * refill in all of them (gpu-tex-flush2's 0009 row is the base):
 *   depth        GP0(E1h) to 4-bit and back, nothing drawn (the base: texels refill, the CLUT untouched)
 *   4b clutB     a 4-bit 16x16 sprite with CLUT B (0,241) between
 *   4b clutA     a 4-bit 16x16 sprite with CLUT A's own address between
 *   4b x9        nine 4-bit sprites with nine CLUTs (0,241 .. 0,249) between (the game's shape)
 *   8b clutB     an 8-bit 16x16 sprite with CLUT B between (no depth change: the base for it is "warm")
 *   8b clutB+d   the same and the depth change
 *   4b B, 8b A16 a 4-bit sprite with CLUT B, then the timed sprite's CLUT but only its first 16 entries could differ: (same as
 *                4b clutB; here for a second reading at another start)
 *   reset        GP0(01h) (texels and CLUT both)
 *   warm         nothing between
 * Three times each. No assertions.
 *
 * READ IT. A row less "depth" (or less "warm" for 8b clutB) is what the CLUT costs to have back: ~270 a whole 256-entry
 * load, ~20 sixteen entries, 0 kept.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-clut-keep --emu`.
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
   the words, delay D (n x 3 + k) and read GPUSTAT. */
#define SYNC_HEAD \
        ".set noreorder\n" \
        "lui $t0, 0x1f80\n" \
        "la $t1, 2f\n" \
        "sll $t2, %[k], 2\n" \
        "subu $t1, $t1, $t2\n" \
        "5:\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "sltiu $t5, $t3, 200\n" \
        "bnez $t5, 5b\n" \
        "nop\n" \
        "6:\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "sltiu $t5, $t3, 64\n" \
        "beqz $t5, 6b\n" \
        "nop\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "subu $t4, %[s], $t3\n" \
        "7:\n" \
        "addiu $t4, $t4, -3\n" \
        "bgtz $t4, 7b\n" \
        "nop\n" \
        "la $t6, 8f\n" \
        "sll $t5, $t4, 2\n" \
        "addiu $t6, $t6, -8\n" \
        "subu $t6, $t6, $t5\n" \
        "jr $t6\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "8:\n"
#define PROBE_TAIL \
        "beqz %[n], 3f\n" \
        "nop\n" \
        "4:\n" \
        "addiu %[n], %[n], -1\n" \
        "bnez %[n], 4b\n" \
        "nop\n" \
        "3:\n" \
        "jr $t1\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "2:\n" \
        "lw %[st], 0x1814($t0)\n" \
        "nop\n" \
        ".set reorder\n"
static uint32_t probe4(const uint32_t* w, uint32_t s, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(SYNC_HEAD
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        PROBE_TAIL
        : [st] "=r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [s] "r"(s), [k] "r"(k)
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    return st;
}
static const int NWAY = 9;
static const char* const WAY[NWAY] = { "warm", "depth", "4b clutB", "4b clutA", "4b x9", "8b clutB", "8b clutB+d", "4b B again", "reset" };
static const uint32_t HOME = 0xE1000089u, FOUR = 0xE1000009u;
static uint32_t W[4];
static uint32_t g_off = 1500u;
static int g_way = 0;
static void sync() {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < g_off) {} }
}
static uint32_t clut(int y) { return (uint32_t)(y << 6) << 16; }   /* CLUT at (0, y) */
static void spr(int x, int y, int v, uint32_t cl, int w, int h) { write32(GP0, 0x65808080u); write32(GP0, xy(x, y)); write32(GP0, cl | ((uint32_t)v << 8)); write32(GP0, xy(w, h)); }
static uint32_t once(uint32_t s, uint32_t d) {
    waitReady(); write32(GP0, HOME);
    for (int q = 0; q < 4; q++) write32(GP0, W[q]);   /* the sprite's texels and its CLUT in */
    waitReady();
    switch (g_way) {
        case 1: write32(GP0, FOUR); write32(GP0, HOME); break;
        case 2: case 7: write32(GP0, FOUR); spr(64, 32, 224, clut(241), 16, 16); waitReady(); write32(GP0, HOME); break;
        case 3: write32(GP0, FOUR); spr(64, 32, 224, clut(240), 16, 16); waitReady(); write32(GP0, HOME); break;
        case 4: write32(GP0, FOUR); for (int i = 0; i < 9; i++) { spr(64, 32, 224, clut(241 + i), 16, 16); waitReady(); } write32(GP0, HOME); break;
        case 5: spr(64, 32, 16, clut(241), 16, 16); break;
        case 6: spr(64, 32, 16, clut(241), 16, 16); waitReady(); write32(GP0, FOUR); write32(GP0, HOME); break;
        case 8: write32(GP0, 0x01000000u); break;
        default: break;
    }
    sync();
    const uint32_t n = d / 3, k = d - 3 * n;
    return probe4(W, s, n, k);
}
static uint32_t search(uint32_t s, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (once(s, mid) & 0x04000000u) hi = mid; else lo = mid + 1;
    }
    return lo;
}

static uint16_t D[NWAY][3];
int main() {
    printf("\ngpu/gpu-clut-keep\n");
    printf("An 8-bit 48x16 sprite drawn, sprites of other CLUTs between, the sprite timed again (bit 26's first D, its words\n");
    printf("stored back to back in the vertical blanking), three times each. No assertions.\n\n");
    const uint32_t stat0 = read32(GP1);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE);
    write16(T2_MODE, 0);
    write16(T0_MODE, 0x0003);   /* sysclock, sync mode 1: reset at the hblank gate's end */
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    /* every texel and every CLUT entry one non-zero colour: all pixels drawn, at any depth, with any CLUT row */
    for (int q = 0; q < 4; q++) { waitReady(); write32(GP0, 0x02305070u); write32(GP0, xy((q & 1) * 512, (q >> 1) * 256)); write32(GP0, xy(512, 256)); }
    waitReady();
    write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (239u << 10) | 319u); write32(GP0, 0xE5000000u);
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    W[0] = 0x65808080u; W[1] = xy(0, 0); W[2] = clut(240) | (96u << 8); W[3] = xy(48, 16);
    for (int y = 0; y < NWAY; y++) for (int r = 0; r < 3; r++) {
        g_way = y;
        once(64, 9000); once(64, 9000);   /* the code warm */
        D[y][r] = (uint16_t)search(64, 0, 4001);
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
    for (int y = 0; y < NWAY; y++) printf("  %-11s : %u %u %u\n", WAY[y], (unsigned)D[y][0], (unsigned)D[y][1], (unsigned)D[y][2]);
    printf("\ngpu/gpu-clut-keep: Done.\n");
    for (;;) VSync(0);
}
