/*
 * gpu-tex-flush2: WHICH TEXTURE PAGE CHANGE EMPTIES THE CACHE - the game's own two page words, and one bit of them at a time.
 *
 * WHY. hwtests/gpu-tex-flush on the second SCPH-5501, the PSone and the SCPH-7501 (the same bytes): a cached 8-bit sprite of
 * page 12 is cold again behind GP0(E1h) to page 13 and back, to 4-bit and back, behind another page's sprites - this core's
 * rule row for row. But the console fuzzer's replay of Valkyrie Profile (hwtests/gpu-replay window 11 and its four variants,
 * three consoles): an 8-bit sprite of page 9 (E1 = 0089h) stays cached behind E1 = 020Bh (page 11, 4-bit, dither on), nine
 * 4-bit sprites there, and E1 = 0089h again - 1,419 cycles against 1,665 cold and 1,396 warm; this core reads it cold. The
 * two differ in the pages (9 and 11 against 12 and 13 / 11), in the dither bit, and in what is drawn between. A rule that
 * reads both is not "any change of the page's base or of 4-bit".
 *
 * WHAT. gpu-tex-flush's harness with the timed 8-bit 48x16 sprite on PAGE 9 (E1 = 0089h; V 96 .. 111), cached, then
 * GP0(E1h) with one other value and GP0(E1h) 0089h again, then timed:
 *   warm (nothing) / cold (an evicting sprite) / 020B (the game's: page 11, 4-bit, dither) / 000B (the same, no dither) /
 *   008B (page 11, 8-bit) / 0009 (page 9, 4-bit) / 0289 (page 9, 8-bit, dither) / 0088 (page 8) / 008A (page 10) /
 *   008D (page 13) / 0081 (page 1) / 0099 (page 9 + 256 down) / 0109 (page 9, 15-bit) / 0489 (page 9, bit 10)
 * and the game's whole case: 020B, a 4-bit 16x16 sprite at V 224 (other cache lines), 0089 ("020B+spr"); and the same with
 * the sprite of page 12's test ("gpu-tex-flush's other4" with page 9 as home: 008B.. no: 000B+spr). Three times each.
 * No assertions.
 *
 * READ IT. ~438 keeps the sprite's lines, ~1,379 loses them. The bits whose change loses them are the rule.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-tex-flush2 --emu`.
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
static const int NWAY = 16;
static const char* const WAY[NWAY] = { "warm", "cold", "020B", "000B", "008B", "0009", "0289", "0088", "008A", "008D", "0081", "0099", "0109", "0489", "020B+spr", "000B+spr" };
static const uint32_t VAL[NWAY] = { 0, 0, 0x020B, 0x000B, 0x008B, 0x0009, 0x0289, 0x0088, 0x008A, 0x008D, 0x0081, 0x0099, 0x0109, 0x0489, 0x020B, 0x000B };
static const uint32_t HOME = 0xE1000089u;
static uint32_t W[4];
static uint32_t g_off = 1500u;
static int g_way = 0;
static void sync() {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < g_off) {} }
}
static void spr(uint32_t cmd, int x, int y, int u, int v, int w, int h) { write32(GP0, cmd); write32(GP0, xy(x, y)); write32(GP0, 0x3c000000u | ((uint32_t)v << 8) | (uint32_t)u); write32(GP0, xy(w, h)); }
static uint32_t once(uint32_t s, uint32_t d) {
    waitReady(); write32(GP0, HOME);
    for (int q = 0; q < 4; q++) write32(GP0, W[q]);   /* the sprite's lines into the cache */
    waitReady();
    if (g_way == 1) spr(0x65808080u, 0, 32, 0, 96 + 32, 48, 16);
    else if (g_way >= 2) {
        write32(GP0, 0xE1000000u | VAL[g_way]);
        if (g_way >= 14) { spr(0x65808080u, 64, 32, 0, 224, 16, 16); waitReady(); }
        write32(GP0, HOME);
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
    printf("\ngpu/gpu-tex-flush2\n");
    printf("An 8-bit 48x16 sprite of page 9 cached, GP0(E1h) with another value and back, the sprite timed (bit 26's first D,\n");
    printf("its words stored back to back in the vertical blanking), three times each. No assertions.\n\n");
    const uint32_t stat0 = read32(GP1);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE);
    write16(T2_MODE, 0);
    write16(T0_MODE, 0x0003);   /* sysclock, sync mode 1: reset at the hblank gate's end */
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    /* every texel and every CLUT entry one non-zero colour: all pixels drawn, at any depth */
    for (int q = 0; q < 4; q++) { waitReady(); write32(GP0, 0x02305070u); write32(GP0, xy((q & 1) * 512, (q >> 1) * 256)); write32(GP0, xy(512, 256)); }
    waitReady();
    write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (239u << 10) | 319u); write32(GP0, 0xE5000000u);
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    W[0] = 0x65808080u; W[1] = xy(0, 0); W[2] = 0x3c000000u | (96u << 8); W[3] = xy(48, 16);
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
    for (int y = 0; y < NWAY; y++) printf("  %-9s : %u %u %u\n", WAY[y], (unsigned)D[y][0], (unsigned)D[y][1], (unsigned)D[y][2]);
    printf("\ngpu/gpu-tex-flush2: Done.\n");
    for (;;) VSync(0);
}
