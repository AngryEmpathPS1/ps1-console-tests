/*
 * gpu-semi-fill2: A SEMI SPRITE'S FILLS AGAINST THE FRAME BUFFER'S 16-PIXEL BLOCKS - by the sprite's X and its texture U.
 *
 * WHY. The console fuzzer's replay of Valkyrie Profile (hwtests/gpu-replay; four new-GPU consoles agreeing): a semi 4-bit 16x16
 * sprite with every texel drawn and its texels to fill (one fill a row) reads 503 cycles to bit 26 where this core reads 475;
 * the same sprite with its texels cached (hwtests/gpu-clip-edge) 314 against 316; with 78% drawn -14, with almost none drawn
 * +-2. GPU_SEMI_SPR charges 0.58 cycles a fill at 4-bit, fitted on 128- and 256-wide sprites: a 16-wide one seems to pay ~2.3.
 *
 * gpu-semi-fill (the same consoles) read the fills' semi premium 4-bit +32 / +26 / +40 at 16 / 32 / 64 wide, 8-bit -10 / +51 /
 * +135 - no cost a fill or a row fits both depths - at X 22, U 0: the screen's blocks 10 pixels off the texture's lines.
 * THIS: the same rows at W 16 and 32, X 32 (block-aligned), 22 and 24, U 0 and 8.
 * WHAT (as gpu-semi-fill). gpu-clip-edge's harness and place: a sprite W x 16 at (22,26), W 16, 32, 64, 128, every texel non-zero; 4-bit and 8-bit
 * (page at X 512), opaque (65h, a CLUT without bit 15) and semi (67h, mode 1, a CLUT with it); its texels cached (c: the same
 * sprite drawn before) or the cache emptied by a page change before the timed draw (u). Twice each. No assertions.
 *
 * READ IT. u less c is what the fills cost; the semi row's u - c less the opaque row's is a fill's semi premium, by width.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-semi-fill2 --emu`.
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

static const uint32_t MODE4 = 0xE1000028u, MODE8 = 0xE10000A8u, OTHER = 0xE1000029u;   /* 4-bit / 8-bit page at X 512; OTHER: the next page (a flush) */
static const int NK = 8, NW = 2, NX = 3, NU = 2;
static const char* const KIND[NK] = { "o4 c", "o4 u", "s4 c", "s4 u", "o8 c", "o8 u", "s8 c", "s8 u" };
static const int WS[NW] = { 16, 32 }, XS[NX] = { 32, 22, 24 }, US[NU] = { 0, 8 };
static const uint32_t CLUT_S = (uint32_t)((480 << 6) | 0) << 16, CLUT_N = (uint32_t)((481 << 6) | 0) << 16;   /* (0,480): 256 entries, bit 15 set; (0,481): clear */
static uint32_t TAB[16]; static uint32_t g_c = 0, g_mode = MODE4; static int g_flush = 0;
static void setWay(int kind, int w, int x, int u) {
    const int semi = (kind >> 1) & 1;
    g_mode = kind >= 4 ? MODE8 : MODE4; g_flush = kind & 1;
    TAB[12] = semi ? 0x67808080u : 0x65808080u; TAB[13] = xy(x, 26); TAB[14] = (semi ? CLUT_S : CLUT_N) | (uint32_t)u; TAB[15] = xy(w, 16);
    g_c = 4;
}
static uint32_t g_off = 1500u;
static void sync() {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < g_off) {} }
}
static uint32_t once(uint32_t s, uint32_t d) {
    waitReady();
    if (g_flush) write32(GP0, OTHER);   /* a page change empties the texel cache (hwtests/gpu-tex-flush) */
    write32(GP0, g_mode);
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

static uint16_t D[NK][NW][NX][NU][2];
int main() {
    printf("\ngpu/gpu-semi-fill2\n");
    printf("4- and 8-bit sprites W x 16 (W 16, 32, 64, 128), opaque and semi-transparent, their texels cached (c) or the cache\n");
    printf("emptied by a page change (u): bit 26's first D after the last word, twice each. No assertions.\n\n");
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
    /* the CLUT at (0,480): 256 entries with bit 15 set (a rectangle drawn with the mask bit forced) */
    write32(GP0, 0xE6000001u);
    write32(GP0, 0x60305070u); write32(GP0, xy(0, 480)); write32(GP0, xy(256, 1));
    waitReady();
    write32(GP0, 0xE6000000u);
    write32(GP0, 0xE3000000u | (256u << 10)); write32(GP0, 0xE4000000u | (495u << 10) | 319u); write32(GP0, 0xE5000000u | (256u << 11));
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    for (int k = 0; k < NK; k++) for (int w = 0; w < NW; w++) for (int x = 0; x < NX; x++) for (int u = 0; u < NU; u++) for (int r = 0; r < 2; r++) {
        setWay(k, WS[w], XS[x], US[u]);
        if (r == 0) { once(64, 9000); once(64, 9000); }   /* the code warm, the CLUT in (and the texels, for c) */
        D[k][w][x][u][r] = (uint16_t)search(64, 0, 4001);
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
    printf("  kind W  :  x32 u0    x32 u8    x22 u0    x22 u8    x24 u0    x24 u8\n");
    for (int k = 0; k < NK; k++) for (int w = 0; w < NW; w++) {
        printf("  %-4s %2d :", KIND[k], WS[w]);
        for (int x = 0; x < NX; x++) for (int u = 0; u < NU; u++) printf(" %u %u |", (unsigned)D[k][w][x][u][0], (unsigned)D[k][w][x][u][1]);
        printf("\n");
    }
    printf("\ngpu/gpu-semi-fill2: Done.\n");
    for (;;) VSync(0);
}
