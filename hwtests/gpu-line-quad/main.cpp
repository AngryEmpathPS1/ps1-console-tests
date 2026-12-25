/*
 * gpu-line-quad: A LINE AND A THIN SHADED QUAD BEHIND IT - which of the two, or their meeting, is 88 cycles.
 *
 * WHY. The console fuzzer's replay of Valkyrie Profile (hwtests/gpu-replay, window 24; four new-GPU consoles the same): a flat
 * 190-pixel horizontal line (GP0(40h)) and then a shaded quad 189 x 2 under it (GP0(38h)), dither on, read 748 cycles from the
 * last word to bit 26's first D; v0.377.360 reads 660. It is the replay's largest window left, and its only line.
 *
 * WHAT. gpu-clut-keep's harness (words stored in the vertical blanking from a table, a load and a nop between stores; bit 26's
 * first D searched). The game's own words at the game's own place (the offset (0,256), E1 = 25Ch: dither on), in thirteen ways:
 *   line            the line alone                       quad            the quad alone
 *   line quad       the game's                           quad line       the other order
 *   flatq           the quad flat (28h)                  line flatq      the line and the flat quad
 *   line line       the line twice                       quad quad       the quad twice
 *   quad nd         the quad, dither off                 line quad nd    the game's, dither off
 *   short quad      an 8-pixel line, then the quad       tri             the quad's first triangle alone (30h)
 *   line tri        the line and that triangle
 * Three times each. No assertions.
 *
 * READ IT. "line quad" less "line" less "quad" is what their meeting costs; "quad" against "flatq" the shading; "quad" against
 * "quad nd" the dither; "quad quad" less twice "quad" a polygon behind a polygon; "short quad" whether the line's length counts.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-line-quad --emu`.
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

/* the game's words (Valkyrie Profile, the replay's window 24) */
static const uint32_t LINE[3] = { 0x400C425Au, 0x00190016u, 0x001900D3u };
static const uint32_t SHORT[3] = { 0x400C425Au, 0x00190016u, 0x0019001Eu };
static const uint32_t QUAD[8] = { 0x38AFEBFFu, 0x001A0016u, 0x0060D8FFu, 0x001A00D3u, 0x00AFEBFFu, 0x001C0016u, 0x0060D8FFu, 0x001C00D3u };
static const uint32_t FLAT[5] = { 0x28AFEBFFu, 0x001A0016u, 0x001A00D3u, 0x001C0016u, 0x001C00D3u };
static const uint32_t TRI[6] = { 0x30AFEBFFu, 0x001A0016u, 0x0060D8FFu, 0x001A00D3u, 0x00AFEBFFu, 0x001C0016u };
static const uint32_t DITH = 0xE100025Cu, NODITH = 0xE100005Cu;

static const int NWAY = 13;
static const char* const WAY[NWAY] = { "line", "quad", "line quad", "quad line", "flatq", "line flatq", "line line", "quad quad",
    "quad nd", "line quad nd", "short quad", "tri", "line tri" };
static uint32_t TAB[16]; static uint32_t g_c = 0, g_e1 = DITH;
static void put(const uint32_t* w, int n) { for (int i = 0; i < n; i++) TAB[g_c++] = w[i]; }
static void setWay(int y) {
    g_c = 0; g_e1 = (y == 8 || y == 9) ? NODITH : DITH;
    switch (y) {
        case 0: put(LINE, 3); break;
        case 1: case 8: put(QUAD, 8); break;
        case 2: case 9: put(LINE, 3); put(QUAD, 8); break;
        case 3: put(QUAD, 8); put(LINE, 3); break;
        case 4: put(FLAT, 5); break;
        case 5: put(LINE, 3); put(FLAT, 5); break;
        case 6: put(LINE, 3); put(LINE, 3); break;
        case 7: put(QUAD, 8); put(QUAD, 8); break;
        case 10: put(SHORT, 3); put(QUAD, 8); break;
        case 11: put(TRI, 6); break;
        default: put(LINE, 3); put(TRI, 6); break;
    }
    /* the words at the table's END: probe() runs its last g_c slots */
    for (int i = (int)g_c - 1; i >= 0; i--) TAB[16 - g_c + i] = TAB[i];
}
static uint32_t g_off = 1500u;
static void sync() {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < g_off) {} }
}
static uint32_t once(uint32_t s, uint32_t d) {
    waitReady(); write32(GP0, g_e1);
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

static uint16_t D[NWAY][3];
int main() {
    printf("\ngpu/gpu-line-quad\n");
    printf("A flat 190-pixel line and a shaded 189 x 2 quad (Valkyrie Profile's words), alone and together: bit 26's first D after\n");
    printf("the last word, the words stored in the vertical blanking, three times each. No assertions.\n\n");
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
    for (int y = 0; y < NWAY; y++) for (int r = 0; r < 3; r++) {
        setWay(y);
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
    for (int y = 0; y < NWAY; y++) printf("  %-12s : %u %u %u\n", WAY[y], (unsigned)D[y][0], (unsigned)D[y][1], (unsigned)D[y][2]);
    printf("\ngpu/gpu-line-quad: Done.\n");
    for (;;) VSync(0);
}
