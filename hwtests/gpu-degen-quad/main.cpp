/*
 * gpu-degen-quad: WHAT A POLYGON OF ZERO HEIGHT COSTS - quads and triangles that draw no pixel because every vertex is on one row.
 *
 * WHY. The console fuzzer's replay of Ridge Racer (hwtests/gpu-replay, window 4): a 4-bit textured quad with every vertex at Y
 * 120 (X 341, 262, 360, 273: it draws nothing) reads 344 cycles to bit 26 and to bit 28 on every console - the PSone, both
 * SCPH-5501s, the SCPH-7001, the SCPH-7501, the SCPH-1001 and the PAL SCPH-7502 - after the game's packets and after GP0(01h)
 * alike. v0.377.365 reads 322, and 333 after GP0(01h) (a CLUT reload the consoles do not pay).
 *
 * WHAT. gpu-quad-low's harness (words stored a load apart, bit 26's first D searched), the drawing area (0,0)-(319,239), every
 * vertex at Y 120: a flat quad (28h), a shaded one (38h), a 4-bit textured one (2Ch; its CLUT in, and behind GP0(01h)), a shaded
 * textured one (3Ch), a flat triangle (20h) and a 4-bit textured one (24h; and behind GP0(01h)) - at Ridge Racer's X and at X 22
 * to 80 and 22 to 250. Twice each. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-degen-quad --emu`.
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

static const int NK = 8, NS = 3;
static const char* const KIND[NK] = { "fq", "gq", "tq", "tq rst", "gtq", "ft", "tt", "tt rst" };
static const char* const SHAPE[NS] = { "game", "22-80", "22-250" };
static uint32_t TAB[16]; static uint32_t g_c = 0; static int g_rst = 0;
static const uint32_t CL = (uint32_t)((480 << 6) | 0) << 16, PG = 0x0008u << 16;   /* CLUT (0,480); page X 512, 4-bit */
static void setWay(int kind, int shape) {
    uint32_t t[16]; int n = 0;
    int x0, x1, x2, x3;
    if (shape == 0) { x0 = 341; x1 = 262; x2 = 360; x3 = 273; }   /* Ridge Racer's (the replay's window 4), Y 120 */
    else if (shape == 1) { x0 = 22; x1 = 80; x2 = 22; x3 = 80; } else { x0 = 22; x1 = 250; x2 = 22; x3 = 250; }
    const uint32_t v0 = xy(x0, 120), v1 = xy(x1, 120), v2 = xy(x2, 120), v3 = xy(x3, 120);
    g_rst = kind == 3 || kind == 7;
    switch (kind) {
        case 0: t[n++] = 0x28808080u; t[n++] = v0; t[n++] = v1; t[n++] = v2; t[n++] = v3; break;
        case 1: t[n++] = 0x38808080u; t[n++] = v0; t[n++] = 0x404040u; t[n++] = v1; t[n++] = 0x208020u; t[n++] = v2; t[n++] = 0x802020u; t[n++] = v3; break;
        case 2: case 3: t[n++] = 0x2C808080u; t[n++] = v0; t[n++] = CL | 0x1010u; t[n++] = v1; t[n++] = PG | 0x1050u; t[n++] = v2; t[n++] = 0x1018u; t[n++] = v3; t[n++] = 0x1058u; break;
        case 4: t[n++] = 0x3C808080u; t[n++] = v0; t[n++] = CL | 0x1010u; t[n++] = 0x404040u; t[n++] = v1; t[n++] = PG | 0x1050u; t[n++] = 0x208020u; t[n++] = v2; t[n++] = 0x1018u;
                t[n++] = 0x802020u; t[n++] = v3; t[n++] = 0x1058u; break;
        case 5: t[n++] = 0x20808080u; t[n++] = v0; t[n++] = v1; t[n++] = v2; break;
        default: t[n++] = 0x24808080u; t[n++] = v0; t[n++] = CL | 0x1010u; t[n++] = v1; t[n++] = PG | 0x1050u; t[n++] = v2; t[n++] = 0x1018u; break;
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
    waitReady();
    if (g_rst) { write32(GP0, 0x01000000u); waitReady(); }   /* GP0(01h): the CLUT and the texels to load again */
    write32(GP0, 0xE1000008u);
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

static uint16_t D[NK][NS][2];
int main() {
    printf("\ngpu/gpu-degen-quad\n");
    printf("Polygons of zero height (every vertex at Y 120): flat, shaded, 4-bit textured (its CLUT in, or after GP0(01h)), shaded\n");
    printf("textured, and triangles; Ridge Racer's own X and two others. Bit 26's first D after the last word, twice each. No assertions.\n\n");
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
    /* the replay's place: the drawing area (0,0)-(319,239), no offset */
    write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (239u << 10) | 319u); write32(GP0, 0xE5000000u);
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u | (256u << 10));
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    for (int k = 0; k < NK; k++) for (int sh = 0; sh < NS; sh++) for (int r = 0; r < 2; r++) {
        setWay(k, sh);
        if (r == 0) { once(64, 9000); once(64, 9000); }   /* the code warm */
        D[k][sh][r] = (uint16_t)search(64, 0, 4001);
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
    printf("           :   game      22-80     22-250\n");
    for (int k = 0; k < NK; k++) {
        printf("  %-7s  :", KIND[k]);
        for (int sh = 0; sh < NS; sh++) printf(" %u %u |", (unsigned)D[k][sh][0], (unsigned)D[k][sh][1]);
        printf("\n");
    }
    printf("\ngpu/gpu-degen-quad: Done.\n");
    for (;;) VSync(0);
}
