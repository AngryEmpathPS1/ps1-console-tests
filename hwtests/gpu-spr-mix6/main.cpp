/*
 * gpu/gpu-spr-mix6 - A 15-BIT SPRITE'S ROWS AFTER GP0(01h), A ROW AT A TIME: FOUR TEXELS A FILL (the GPU session, 2026-11-26).
 *
 * WHY. On 24 sprite-heavy discs the semi sprites' pixels are 57% 15-bit rows wider than 16 (experiments/gpureach/semicount2.js:
 * Armored Core's four discs draw the whole screen through two 15-bit semi sprites every frame), and no test times a 15-bit sprite
 * row by row: hwtests/gpu-semi-shape has 16 / 64 / 256 wide at 256 rows only (its 64 x 256 semi sprite reads 1-3% off here).
 * gpu-spr-mix3 / -mix4 / -mix5 gave the paletted sprite's rows as a walk on one bus - a fill at each line of texels (16 at 4 bits,
 * 8 at 8), the drawn pairs written in blocks of 16 from the first drawn one (experiments/gpureach/opqgraph3.js: every one-row
 * 4-bit opaque sprite to the cycle). At 15 bits a line is FOUR texels - a fill every 2 pairs, 8 cycles of fill to 2 of pairs -
 * and there is no CLUT: whether the same walk holds with the bus that busy is the question.
 *
 * WHAT IT DOES. gpu-spr-mix6's exact timing (a W x H sprite at (0,128); bit 26's D at four start points in the blanking), every
 * row cold: GP0(01h) before each probe. The texture 15-bit at (768,256): 0001h where drawn, 0000h (clear) elsewhere. 64h and 66h:
 *   16 wide   a 0 2 4 .. 14, H 1 2 3 4 8
 *   32 wide   a 0 2 4 .. 30, H 1 2 4
 *   64 wide   a 0 4 8 .. 60 62, H 1 2 4
 *   stp       the drawn texels 8001h (bit 15 set: the ones 66h blends; every other row's are 0001h, which 66h writes plain) -
 *             16 x 1, 16 x 4 from 0 and from 8, 64 x 1, 64 x 2 from 16: does the blend itself cost
 *   none      every size, nothing drawn
 *
 * READ IT LIKE THIS. Per row bit 26's D, fastest..slowest; the drawn sprite less "none" of its size is what the writes cost.
 * none(H) - none(H - 1): the clear row (1 + W / 2 + 8 a fill if the paletted rule holds: 73 a row at 16 wide). No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-spr-mix6.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() { const uint32_t t0 = now(); while ((read32(GP1) & 0x14000000u) != 0x14000000u && now() - t0 < 4000000u) {} }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }
static uint32_t uv(int u, int v, uint32_t hi) { return (hi << 16) | ((uint32_t)(v & 0xFF) << 8) | (uint32_t)(u & 0xFF); }
static uint32_t tpage(int depth) { return (8u + 2u * (uint32_t)depth) | (1u << 4) | ((uint32_t)depth << 7); }   /* 4-bit X 512, 8-bit X 640, 15-bit X 768; Y 256 */
static uint32_t clutOf(int depth) { return (uint32_t)(480 + depth) << 6; }                             /* (0,480) / (0,481) */

#define PROBE_HEAD \
        ".set noreorder\n" \
        "lui $t0, 0x1f80\n" \
        "la $t1, 2f\n" \
        "sll $t2, %[k], 2\n" \
        "subu $t1, $t1, $t2\n"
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
static uint32_t probe4(const uint32_t* w, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(PROBE_HEAD
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        PROBE_TAIL
        : [st] "=r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [k] "r"(k) : "t0", "t1", "t2", "memory");
    return st;
}


/* a row of the table: a W x H sprite, every row drawn from pixel a to pixel b - 1 (nothing where a >= b) */
struct Shape { char name[40]; uint8_t depth, w, h, a, b, stp; uint32_t wd[4]; };
#define MAXS 440
static Shape S[MAXS];
static int NS = 0;
static void spr(uint32_t c, int depth, int w, int h, int a, int b, int stp = 0) {
    if (NS >= MAXS) return;
    Shape& s = S[NS++]; s.depth = (uint8_t)depth; s.w = (uint8_t)w; s.h = (uint8_t)h; s.a = (uint8_t)a; s.b = (uint8_t)b; s.stp = (uint8_t)stp;
    char rname[12];
    if (a >= b) sprintf(rname, "none"); else if (stp) sprintf(rname, "stp"); else if (b >= w) sprintf(rname, "all"); else sprintf(rname, "to%d", b);
    sprintf(s.name, "%d %02x cold %3dx%-2d a%-3d %s", depth == 2 ? 15 : depth ? 8 : 4, (unsigned)c, w, h, a, rname);
    s.wd[0] = (c << 24) | 0x808080u; s.wd[1] = xy(0, 128); s.wd[2] = uv(0, 0, clutOf(depth)); s.wd[3] = ((uint32_t)h << 16) | (uint32_t)w;
}
static void defs() {
    static const uint32_t CM[2] = { 0x64, 0x66 };
    static const int H16[5] = { 1, 2, 3, 4, 8 }, HW[3] = { 1, 2, 4 };
    const int d = 2;
    for (int hi = 0; hi < 5; hi++) {
        spr(0x64, d, 16, H16[hi], 0, 0);
        for (int c = 0; c < 2; c++) for (int a = 0; a < 16; a += 2) spr(CM[c], d, 16, H16[hi], a, 16);
    }
    for (int hi = 0; hi < 3; hi++) {
        spr(0x64, d, 32, HW[hi], 0, 0);
        for (int c = 0; c < 2; c++) for (int a = 0; a < 32; a += 2) spr(CM[c], d, 32, HW[hi], a, 32);
    }
    for (int hi = 0; hi < 3; hi++) {
        spr(0x64, d, 64, HW[hi], 0, 0);
        for (int c = 0; c < 2; c++) { for (int a = 0; a < 64; a += 4) spr(CM[c], d, 64, HW[hi], a, 64); spr(CM[c], d, 64, HW[hi], 62, 64); }
    }
    /* the drawn texels 8001h: bit 15 set, the texels a semi sprite BLENDS (0001h is written plain by 66h too) */
    for (int c = 0; c < 2; c++) { spr(CM[c], d, 16, 1, 0, 16, 1); spr(CM[c], d, 16, 4, 0, 16, 1); spr(CM[c], d, 16, 4, 8, 16, 1); spr(CM[c], d, 64, 1, 0, 64, 1); spr(CM[c], d, 64, 2, 16, 64, 1); }
}

/* the shape's texture at its depth's slot (u 0, v 0): index 1 where drawn, 0 elsewhere (by the CPU, the GPU idle around it) */
static void texture(const Shape& s) {
    const int per = s.depth == 2 ? 1 : s.depth ? 2 : 4, wHalf = s.w / per, x = 512 + 128 * s.depth, y = 256;
    waitReady();
    write32(GP0, 0xA0000000u); write32(GP0, xy(x, y)); write32(GP0, ((uint32_t)s.h << 16) | (uint32_t)wHalf);
    uint32_t word = 0; int half = 0;
    for (int r = 0; r < s.h; r++) for (int k = 0; k < wHalf; k++) {
        uint32_t h = 0;
        for (int t = 0; t < per; t++) if (k * per + t >= s.a && k * per + t < s.b) h |= (s.stp ? 0x8001u : 1u) << (t * (16 / per));
        if (half) { write32(GP0, word | (h << 16)); half = 0; } else { word = h; half = 1; }
    }
    if (half) write32(GP0, word);
    waitReady();
}

static uint32_t probe(const Shape& s, uint32_t d) { const uint32_t n = d / 3, k = d - 3 * n; return probe4(s.wd, n, k); }
/* before a probe: GP0(01h), the caches empty */
static void prime(const Shape& s) {
    (void)s;
    waitReady();
    write32(GP0, 0x01000000u);
    waitReady();
}
static void sync(int j) {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); const uint32_t w = 20000u + 271u * (uint32_t)j; while (now() - t0 < w) {} }
}
static const uint32_t MAXD = 4095;
static uint32_t search(const Shape& s, uint32_t bit, int j) {
    uint32_t lo = 0, hi = MAXD + 1;
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        prime(s);
        sync(j);
        const uint32_t st = probe(s, mid);
        if (st & bit) hi = mid; else lo = mid + 1;
    }
    return lo;
}

static uint16_t r26[MAXS][2];
int main() {
    printf("\ngpu/gpu-spr-mix6\n");
    printf("A 15-bit sprite W x H (64h, its semi twin 66h), its four words stored back to back, D cycles, one GPUSTAT read: the first\n");
    printf("D with bit 26 set, fastest..slowest over four start points in the blanking. A drawn row draws pixels a .. W-1 (none:\n");
    printf("nothing). Every row cold: after GP0(01h). No assertions.\n\n");
    defs();
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u | tpage(0));
    write32(GP0, 0xE2000000u);
    write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u);
    write32(GP0, 0xE6000000u);
    write32(GP0, 0x02000000u); write32(GP0, xy(512, 256)); write32(GP0, xy(512, 256));                    /* the pages: 0000h */
    write32(GP0, 0x02F8F8F8u); write32(GP0, xy(0, 480)); write32(GP0, xy(256, 2));                        /* the CLUTs: 7FFFh ... */
    waitReady();
    for (int d = 0; d < 2; d++) {                                                                         /* ... and entry 0 0000h */
        write32(GP0, 0xA0000000u); write32(GP0, xy(0, 480 + d)); write32(GP0, (1u << 16) | 2u); write32(GP0, 0x7FFF0000u); waitReady();
    }
    for (int i = 0; i < NS; i++) {
        texture(S[i]);
        waitReady(); write32(GP0, 0xE1000400u | tpage(S[i].depth)); waitReady();
        prime(S[i]); probe(S[i], 3000); waitReady(); prime(S[i]); probe(S[i], 3000); waitReady();   /* the code and the texels warm */
        uint32_t a = 0xFFFFFFFFu, b = 0;
        for (int j = 0; j < 4; j++) { const uint32_t x = search(S[i], 0x04000000u, j); a = x < a ? x : a; b = x > b ? x : b; }
        r26[i][0] = (uint16_t)a; r26[i][1] = (uint16_t)b;
    }
    waitReady();
    write32(GP0, 0xE1000400u | tpage(2));
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("row                              bit 26\n");
    for (int i = 0; i < NS; i++) printf("%-32s %5u..%-5u\n", S[i].name, (unsigned)r26[i][0], (unsigned)r26[i][1]);
    printf("\ngpu/gpu-spr-mix6: Done.\n");
    for (;;) VSync(0);
}
