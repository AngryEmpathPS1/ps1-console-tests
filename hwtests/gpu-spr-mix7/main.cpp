/*
 * gpu/gpu-spr-mix7 - AN OPAQUE SPRITE'S ROWS WHERE NO LOG TIMES THEM: NARROW ONES OVER SEVERAL ROWS, 15-BIT ROWS 128 AND 256 WIDE,
 * ROWS ALREADY IN THE CACHE AMONG ROWS THAT ARE NOT, AND A WARM CLUT (the GPU session, 2026-11-28).
 *
 * WHY. gpu-spr-mix3 .. -mix6 gave the opaque sprite's rows as a walk on one bus (experiments/gpureach/opqgraph3.js: fills, blocks
 * of 16 pairs from the first drawn pair), measured from 16 wide up and to 64 wide at 15 bits. land_sprq's check on every sprite
 * program found what those logs do not hold:
 *  - hwtests/gpu-shape-time58's 15-bit 4 x 48 sprite, drawn again and again (a third of its rows still cached): the consoles 512,
 *    the walk 467, the model before it 555 - a narrow row over several rows, and cached rows among fetched ones, both unmeasured
 *    (gpu-spr-w1 has every width at ONE row; a game's 8 x 8 and 16 x 16 4-bit sprites are 4 and 8 pairs a row);
 *  - a 15-bit block that fills at the row's last pair costs 2 more when a row follows (gpu-spr-mix6's 32 and 64 wide rows): a row
 *    of 4 or 8 blocks is every fully drawn 128- and 256-wide row, and gpu-tex-noscan's 256 x 256 (its texture not ours to read)
 *    cannot say whether that is 2 a row or 2 a block;
 *  - every cold paletted sprite reads 2 under here where a sprite whose CLUT is cached is exact (gpu-spr-w1): the CLUT's reload,
 *    or the texels'?
 *
 * WHAT IT DOES. gpu-spr-mix6's exact timing (a W x H sprite at (0,128); bit 26's D at four start points in the blanking). 64h
 * only. The textures at (512,256) 4-bit, (640,256) 8-bit, (768,256) 15-bit: index 1 / 0001h where drawn, 0 (clear) elsewhere.
 *   cold      GP0(01h) before each probe, as before:
 *             W 2 4 6 8 12 16 x H 1 2 3 4 8 16, nothing drawn and all drawn, at 4, 8 and 15 bits; 8 and 12 wide from pixel 4;
 *             15 bits 128 and 256 wide, H 1 2 4: nothing, all, from the middle, the last 64 pixels, the last 32;
 *             4 bits 256 wide, H 1 2 4: nothing, all, from the middle;
 *             15 bits 4 and 16 wide x 48 rows (gpu-shape-time58's two sprites, cold)
 *   half      GP0(01h), then the sprite's first H / 2 rows drawn (at (0,200)) and done, then the probe: its first half cached,
 *             the CLUT with it - W 4 8 16 x H 4 8, 4 and 15 bits
 *   re        GP0(01h), then the whole sprite drawn and done, then the probe: gpu-shape-time58's state (a 15-bit sprite of 48
 *             rows leaves the cache holding its last 32) - 15 bits 4 and 16 wide x 48
 *   clut      GP0(01h), then a 16 x 1 sprite of clear texels from row 100 of the page (other lines of the cache, the same
 *             CLUT), then the probe: every texel fetched, the CLUT warm - 4 bits 16 and 64 wide, 8 bits 16 wide, H 1 and 4
 *
 * READ IT LIKE THIS. Per row bit 26's D, fastest..slowest; a drawn sprite less "none" of its size and state is what the writes
 * cost; "clut" less "cold" of the same sprite is what the CLUT's reload costs the sprite. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-spr-mix7.exe --emu`.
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
/* state: 0 cold, 1 half (its first h / 2 rows drawn before), 2 re (all of it drawn before), 3 clut (a clear 16 x 1 from row 100 before) */
struct Shape { char name[40]; uint8_t depth, h, state; uint16_t w, a, b; uint32_t wd[4], pre[4]; };
#define MAXS 440
static Shape S[MAXS];
static int NS = 0;
static void spr(int depth, int w, int h, int a, int b, int state = 0) {
    if (NS >= MAXS) return;
    static const char* const SN[4] = { "cold", "half", "re", "clut" };
    Shape& s = S[NS++]; s.depth = (uint8_t)depth; s.w = (uint16_t)w; s.h = (uint8_t)h; s.a = (uint16_t)a; s.b = (uint16_t)b; s.state = (uint8_t)state;
    sprintf(s.name, "%d 64 %s %3dx%-2d a%-3d %s", depth == 2 ? 15 : depth ? 8 : 4, SN[state], w, h, a, a >= b ? "none" : "all");
    s.wd[0] = 0x64808080u; s.wd[1] = xy(0, 128); s.wd[2] = uv(0, 0, clutOf(depth)); s.wd[3] = ((uint32_t)h << 16) | (uint32_t)w;
    s.pre[0] = 0x64808080u; s.pre[1] = xy(0, 200);
    s.pre[2] = uv(0, state == 3 ? 100 : 0, clutOf(depth));
    s.pre[3] = state == 3 ? ((1u << 16) | 16u) : (((uint32_t)(state == 1 ? h / 2 : h) << 16) | (uint32_t)w);
}
static void both(int depth, int w, int h, int state = 0) { spr(depth, w, h, 0, 0, state); spr(depth, w, h, 0, w, state); }
static void defs() {
    static const int WN[6] = { 2, 4, 6, 8, 12, 16 }, HN[6] = { 1, 2, 3, 4, 8, 16 }, HW[3] = { 1, 2, 4 };
    for (int d = 0; d < 3; d++) {
        for (int wi = 0; wi < 6; wi++) for (int hi = 0; hi < 6; hi++) both(d, WN[wi], HN[hi]);
        for (int w = 8; w <= 12; w += 4) for (int hi = 0; hi < 3; hi++) spr(d, w, HW[hi], 4, w);
    }
    for (int w = 128; w <= 256; w += 128) for (int hi = 0; hi < 3; hi++) {
        both(2, w, HW[hi]); spr(2, w, HW[hi], w / 2, w); spr(2, w, HW[hi], w - 64, w); spr(2, w, HW[hi], w - 32, w);
    }
    for (int hi = 0; hi < 3; hi++) { both(0, 256, HW[hi]); spr(0, 256, HW[hi], 128, 256); }
    both(2, 4, 48); both(2, 16, 48);
    for (int d = 0; d < 3; d += 2) for (int w = 4; w <= 16; w *= 2) for (int h = 4; h <= 8; h *= 2) both(d, w, h, 1);
    both(2, 4, 48, 2); both(2, 16, 48, 2);
    for (int h = 1; h <= 4; h += 3) { both(0, 16, h, 3); both(0, 64, h, 3); both(1, 16, h, 3); both(0, 64, h); both(1, 64, h); }
}

/* the shape's texture at its depth's slot (u 0, v 0): index 1 where drawn, 0 elsewhere (by the CPU, the GPU idle around it) */
static void texture(const Shape& s) {
    const int per = s.depth == 2 ? 1 : s.depth ? 2 : 4, wHalf = (s.w + per - 1) / per, x = 512 + 128 * s.depth, y = 256;
    waitReady();
    write32(GP0, 0xA0000000u); write32(GP0, xy(x, y)); write32(GP0, ((uint32_t)s.h << 16) | (uint32_t)wHalf);
    uint32_t word = 0; int half = 0;
    for (int r = 0; r < s.h; r++) for (int k = 0; k < wHalf; k++) {
        uint32_t h = 0;
        for (int t = 0; t < per; t++) if (k * per + t >= s.a && k * per + t < s.b) h |= 1u << (t * (16 / per));
        if (half) { write32(GP0, word | (h << 16)); half = 0; } else { word = h; half = 1; }
    }
    if (half) write32(GP0, word);
    waitReady();
}

static uint32_t probe(const Shape& s, uint32_t d) { const uint32_t n = d / 3, k = d - 3 * n; return probe4(s.wd, n, k); }
/* before a probe: GP0(01h), the caches empty - and for the warm states the sprite that fills them, done before the probe */
static void prime(const Shape& s) {
    waitReady();
    write32(GP0, 0x01000000u);
    waitReady();
    if (s.state) { write32(GP0, s.pre[0]); write32(GP0, s.pre[1]); write32(GP0, s.pre[2]); write32(GP0, s.pre[3]); waitReady(); }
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
    printf("\ngpu/gpu-spr-mix7\n");
    printf("An opaque sprite W x H (64h) at 4, 8 and 15 bits, its four words stored back to back, D cycles, one GPUSTAT read: the first\n");
    printf("D with bit 26 set, fastest..slowest over four start points in the blanking. A drawn row draws pixels a .. W-1 (none:\n");
    printf("nothing). cold: after GP0(01h). half / re: after GP0(01h) and the sprite's first half / the whole of it drawn and done.\n");
    printf("clut: after GP0(01h) and a clear 16 x 1 sprite from row 100 of the page (the CLUT warm, the texels not). No assertions.\n\n");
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
    printf("\ngpu/gpu-spr-mix7: Done.\n");
    for (;;) VSync(0);
}
