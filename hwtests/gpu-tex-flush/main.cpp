/*
 * gpu-tex-flush: WHAT EMPTIES THE TEXTURE CACHE - a cached sprite timed again behind a texture page change, a depth change,
 * another page's draws, the three VRAM transfers, a fill and GP0(01h).
 *
 * WHY. The console fuzzer's game-seeded replay of Valkyrie Profile (hwtests/gpu-replay, window 11, the second SCPH-5501 and
 * the SCPH-7502): an 8-bit 48x16 sprite drawn behind nine 4-bit sprites of ANOTHER texture page and the GP0(E1h) back to its
 * own reads 1,419 cycles where its cold cache reads 1,665 and a warm one ~1,396 - its lines, cached by the draw before,
 * outlived two texture page changes (base and depth both) and the other page's fills. v0.377.355 reads 1,666: it empties the
 * whole cache when the page's base X / Y changes or the depth goes between 4-bit and not (psx-spx "GPU Texture Caching",
 * M100), and at the three copy commands. Every game alternates texture pages; if the console keeps the lines, every sprite
 * behind a page change is dearer here by its fills.
 *
 * WHAT. One 8-bit 48x16 opaque sprite (page 12, V 96 .. 111: cache lines 0 .. 127) drawn to fill the cache, then one thing,
 * then timed exactly (its four words stored back to back in the vertical blanking, bit 26's first D):
 *   warm      nothing between                         cold      a sprite of the same page on the same lines (V + 32)
 *   E1 same   GP0(E1h) with the page's own value      E1 page   GP0(E1h) to page 13, 8-bit, and back
 *   E1 depth  GP0(E1h) to page 12, 4-bit, and back    E1 15b    GP0(E1h) to page 12, 15-bit, and back
 *   other4    GP0(E1h) to page 11 4-bit, a 4-bit 16x16 sprite there on OTHER lines (V 224), and back (the game's case)
 *   other8    GP0(E1h) to page 13 8-bit, an 8-bit 16x16 sprite there on other lines (V 16), and back
 *   poly      a textured triangle (24h) whose own texture page word is page 13 8-bit, texels on other lines; GP0(E1h) back
 *   copy      a 1x1 VRAM-to-VRAM copy (80h)          upload    a 1x1 CPU-to-VRAM transfer (A0h)
 *   read      a 1x1 VRAM-to-CPU transfer (C0h)       fill      a 16x1 fill (02h)       reset     GP0(01h)
 * Three times each. No assertions.
 *
 * READ IT. A way that reads "warm" keeps the cache; one that reads "cold" empties it (or those lines).
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-tex-flush --emu`.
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
static const char* const WAY[14] = { "warm", "cold", "E1 same", "E1 page", "E1 depth", "E1 15b", "other4", "other8", "poly", "copy", "upload", "read", "fill", "reset" };
static uint32_t W[4];
static uint32_t e1(int page, int depth) { return 0xE1000000u | (uint32_t)page | ((uint32_t)(depth & 3) << 7); }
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
    waitReady(); write32(GP0, e1(12, 1));
    for (int q = 0; q < 4; q++) write32(GP0, W[q]);   /* the sprite's lines into the cache */
    waitReady();
    switch (g_way) {
        case 0: break;
        case 1: spr(0x65808080u, 0, 32, 0, 96 + 32, 48, 16); break;
        case 2: write32(GP0, e1(12, 1)); break;
        case 3: write32(GP0, e1(13, 1)); write32(GP0, e1(12, 1)); break;
        case 4: write32(GP0, e1(12, 0)); write32(GP0, e1(12, 1)); break;
        case 5: write32(GP0, e1(12, 2)); write32(GP0, e1(12, 1)); break;
        case 6: write32(GP0, e1(11, 0)); spr(0x65808080u, 64, 32, 0, 224, 16, 16); waitReady(); write32(GP0, e1(12, 1)); break;
        case 7: write32(GP0, e1(13, 1)); spr(0x65808080u, 64, 32, 0, 16, 16, 16); waitReady(); write32(GP0, e1(12, 1)); break;
        case 8: write32(GP0, 0x24808080u); write32(GP0, xy(64, 32)); write32(GP0, 0x3c000000u | (176u << 8)); write32(GP0, xy(72, 32));
                write32(GP0, ((uint32_t)(13 | (1 << 7)) << 16) | (176u << 8) | 8u); write32(GP0, xy(64, 40)); write32(GP0, (184u << 8));
                waitReady(); write32(GP0, e1(12, 1)); break;
        case 9: write32(GP0, 0x80000000u); write32(GP0, xy(900, 500)); write32(GP0, xy(902, 500)); write32(GP0, xy(1, 1)); break;
        case 10: write32(GP0, 0xA0000000u); write32(GP0, xy(900, 500)); write32(GP0, xy(1, 1)); write32(GP0, 0x00001234u); break;
        case 11: write32(GP0, 0xC0000000u); write32(GP0, xy(900, 500)); write32(GP0, xy(1, 1));
                 { const uint32_t t0 = now(); while (!(read32(GP1) & 0x08000000u) && now() - t0 < 100000u) {} } (void)read32(GP0); break;
        case 12: write32(GP0, 0x02101010u); write32(GP0, xy(896, 496)); write32(GP0, xy(16, 1)); break;
        default: write32(GP0, 0x01000000u); break;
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

static uint16_t D[14][3];
int main() {
    printf("\ngpu/gpu-tex-flush\n");
    printf("An 8-bit 48x16 sprite cached, one thing done, the sprite timed (its words stored back to back in the vertical\n");
    printf("blanking, D cycles, one GPUSTAT read: the first D with bit 26 set), three times each way. No assertions.\n\n");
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
    for (int y = 0; y < 14; y++) for (int r = 0; r < 3; r++) {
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
    for (int y = 0; y < 14; y++) printf("  %-9s : %u %u %u\n", WAY[y], (unsigned)D[y][0], (unsigned)D[y][1], (unsigned)D[y][2]);
    printf("\ngpu/gpu-tex-flush: Done.\n");
    for (;;) VSync(0);
}
