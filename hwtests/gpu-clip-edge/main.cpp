/*
 * gpu-clip-edge: SPRITES AND QUADS PARTLY OUTSIDE THE DRAWING AREA - what the hidden part costs, opaque and semi-transparent.
 *
 * WHY. The console fuzzer's replays (hwtests/gpu-replay; four new-GPU consoles agreeing): Valkyrie Profile's window 14 - two
 * semi-transparent 4-bit 16x16 sprites, the second at X 309 of a 320-wide area (11 columns drawn) - reads 378 cycles where
 * v0.377.363 reads 408, while the same sprite whole (window 13) and one cut at the top (window 17) read right; and Ridge
 * Racer's window 4, a 4-bit textured quad cut at the right edge to 58 x 1, reads 344 against 322. gpu-outside5 timed
 * rectangles and triangles cut at the LEFT edge, opaque; nothing here times the right edge, or a semi-transparent sprite cut
 * anywhere.
 *
 * WHAT. gpu-line-quad's harness (words stored in the vertical blanking from a table; bit 26's first D searched; the drawing
 * area (0,256)-(319,495), the offset (0,256); E1 = 28h: 4-bit page at X 512, semi-transparency mode 1). The texels and both
 * CLUTs are in before the timed draw (the same draw twice before each search). Six kinds:
 *   s4     a 4-bit sprite 16x16 (64h)                         s4s    the same semi-transparent (66h), its CLUT's bit 15 set
 *   s4n    66h with a CLUT whose bit 15 is clear (no pixel blends)             fs     a flat semi-transparent rectangle 16x16 (62h)
 *   q4     a 4-bit textured quad 16x16 (2Dh)                  qw     a 4-bit textured quad 64x2 (2Dh)
 * at eight places: whole at X 200; whole at the edge (X 304; qw 256); cut at the right to 11, 8 and 4 columns (qw: 44, 32,
 * 16); cut at the left by 5 and 8 (qw 20, 32); cut at the top by 5 rows (qw: by 1). Twice each. No assertions.
 *
 * READ IT. A row less "whole" is what the cut saves; the right against the left at the same columns says whether the hidden
 * part is walked; s4s against s4n what blending costs a pixel.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-clip-edge --emu`.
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

static const uint32_t MODE = 0xE1000028u;
static const int NK = 6, NP = 8;
static const char* const KIND[NK] = { "s4", "s4s", "s4n", "fs", "q4", "qw" };
static const char* const PLACE[NP] = { "whole", "edge", "r11", "r8", "r4", "l5", "l8", "top" };
static const uint32_t CLUT_S = (uint32_t)((480 << 6) | 0) << 16, CLUT_N = (uint32_t)((481 << 6) | 0) << 16;   /* (0,480): bit 15 set; (0,481): clear */
static uint32_t TAB[16]; static uint32_t g_c = 0;
static void setWay(int kind, int place) {
    uint32_t t[16]; int n = 0;
    const int wide = kind == 5, w = wide ? 64 : 16, h = wide ? 2 : 16;
    /* the left column of each place: a sprite's; the wide quad's cut four times as far */
    static const int SX[NP] = { 200, 304, 309, 312, 316, -5, -8, 200 }, WX[NP] = { 200, 256, 276, 288, 304, -20, -32, 200 };
    const int x = wide ? WX[place] : SX[place], y = place == 7 ? (wide ? -1 : -5) : 26;
    switch (kind) {
        case 0: t[n++] = 0x65808080u; t[n++] = xy(x, y); t[n++] = CLUT_N; t[n++] = xy(16, 16); break;
        case 1: t[n++] = 0x67808080u; t[n++] = xy(x, y); t[n++] = CLUT_S; t[n++] = xy(16, 16); break;
        case 2: t[n++] = 0x67808080u; t[n++] = xy(x, y); t[n++] = CLUT_N; t[n++] = xy(16, 16); break;
        case 3: t[n++] = 0x62305070u; t[n++] = xy(x, y); t[n++] = xy(16, 16); break;
        default: t[n++] = 0x2D808080u; t[n++] = xy(x, y); t[n++] = CLUT_N; t[n++] = xy(x + w, y); t[n++] = (0x0028u << 16) | (uint32_t)w;
                 t[n++] = xy(x, y + h); t[n++] = (uint32_t)h << 8; t[n++] = xy(x + w, y + h); t[n++] = ((uint32_t)h << 8) | (uint32_t)w; break;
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
    waitReady(); write32(GP0, MODE);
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

static uint16_t D[NK][NP][2];
int main() {
    printf("\ngpu/gpu-clip-edge\n");
    printf("4-bit sprites (opaque, semi-transparent, semi with no pixel blending), a flat semi rectangle and two textured quads,\n");
    printf("whole and cut by the drawing area's right, left and top edges: bit 26's first D after the last word, twice each.\n");
    printf("No assertions.\n\n");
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
    /* the CLUT at (0,480): sixteen entries with bit 15 set (a flat rectangle drawn with the mask bit forced) */
    write32(GP0, 0xE6000001u);
    write32(GP0, 0x60305070u); write32(GP0, xy(0, 480)); write32(GP0, xy(16, 1));
    waitReady();
    write32(GP0, 0xE6000000u);
    /* the game's place: the drawing area the second buffer (0,256)-(319,495), the offset (0,256) */
    write32(GP0, 0xE3000000u | (256u << 10)); write32(GP0, 0xE4000000u | (495u << 10) | 319u); write32(GP0, 0xE5000000u | (256u << 11));
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    for (int k = 0; k < NK; k++) for (int p = 0; p < NP; p++) for (int r = 0; r < 2; r++) {
        setWay(k, p);
        if (r == 0) { once(64, 9000); once(64, 9000); }   /* the code warm, the texels and the CLUT in */
        D[k][p][r] = (uint16_t)search(64, 0, 4001);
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
    printf("        ");
    for (int p = 0; p < NP; p++) printf(" %-9s", PLACE[p]);
    printf("\n");
    for (int k = 0; k < NK; k++) {
        printf("  %-4s :", KIND[k]);
        for (int p = 0; p < NP; p++) printf(" %u %u |", (unsigned)D[k][p][0], (unsigned)D[k][p][1]);
        printf("\n");
    }
    printf("\ngpu/gpu-clip-edge: Done.\n");
    for (;;) VSync(0);
}
