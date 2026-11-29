/*
 * gpu/gpu-spr-mix9 - gpu-spr-mix8's SPRITES ON THE LINES THE DISPLAY SHOWS: WHAT THE SCAN-OUT COSTS A SPRITE WHOSE ROWS ARE KNOWN (the
 * GPU session, 2026-11-29).
 *
 * WHY. gpu-spr-mix8 measured, in the blanking, what one line start costs a sprite that fetches texels (17-18 cycles at 15 bits,
 * 11-23 by kind at 4 and 8). On a shown line the display's own fetch lands at the same place - one long fetch and, 320 wide, two
 * refills a line - and this core's tolls for those were fitted TOGETHER with a line hold of 13 for a wide 15-bit sprite: with the
 * hold put at the measured 17.5 (land_sprhold) gpu-tex-noscan's 256 x 256 15-bit sprite reads 0.2% over, its 64 x 64 one to the
 * cycle. Nothing times a sprite with known rows across the scan-out's fetches by its width.
 *
 * WHAT IT DOES. gpu-spr-mix8's sprites and timing, with the display on (320 x 240 NTSC, lines 16 .. 256, 15-bit) and the probe
 * started 80,000 cycles after VBlank's IRQ - ~37 lines on, inside the picture - plus 271 j for EIGHT start points across one line
 * (j 0 .. 7: 2,168 cycles, a line and a few). Every row cold: GP0(01h) before each probe.
 *
 * READ IT LIKE THIS. Per row bit 26's D: fastest..slowest, then the eight start points' values in order. Against gpu-spr-mix8's
 * row (the blanking) a value here is the scan-out's fetches the drawing met at that start. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-spr-mix9.exe --emu`.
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
/* a row of the table: a W x H sprite (cmd 64h or 66h), every texel drawn or none */
struct Shape { char name[40]; uint8_t depth, h, state; uint16_t w, a, b; uint32_t wd[4], pre[4]; };
#define MAXS 440
static Shape S[MAXS];
static int NS = 0;
static void spr(uint32_t c, int depth, int w, int h, int a, int b) {
    if (NS >= MAXS) return;
    Shape& s = S[NS++]; s.depth = (uint8_t)depth; s.w = (uint16_t)w; s.h = (uint8_t)h; s.a = (uint16_t)a; s.b = (uint16_t)b; s.state = 0;
    sprintf(s.name, "%d %02x cold %3dx%-2d a%-3d %s", depth == 2 ? 15 : depth ? 8 : 4, (unsigned)c, w, h, a, a >= b ? "none" : "all");
    s.wd[0] = (c << 24) | 0x808080u; s.wd[1] = xy(0, 128); s.wd[2] = uv(0, 0, clutOf(depth)); s.wd[3] = ((uint32_t)h << 16) | (uint32_t)w;
    s.pre[0] = s.pre[1] = s.pre[2] = s.pre[3] = 0;
}
static void defs() {
    static const int HS[12] = { 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 40, 48 };
    for (int d = 0; d < 3; d++) for (int w = 64; w <= 256; w *= 2) {
        const int cp = d == 0 ? 16 : d == 1 ? 8 : 4, fills = w / cp;
        for (int hi = 0; hi < 12; hi++) {
            const int h = HS[hi], est = 15 + h * (1 + w / 2 + 8 * fills + (w * 9) / 20 + 8);   /* the semi row's cycles, roughly */
            if (est > 3800) break;
            spr(0x64, d, w, h, 0, 0); spr(0x64, d, w, h, 0, w); spr(0x66, d, w, h, 0, w);
        }
    }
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
    { const uint32_t t0 = now(); const uint32_t w = 80000u + 271u * (uint32_t)j; while (now() - t0 < w) {} }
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

static uint16_t r26[MAXS][2], rv[MAXS][8];
int main() {
    printf("\ngpu/gpu-spr-mix9\n");
    printf("A sprite W x H at 4, 8 and 15 bits (64h clear, 64h drawn, 66h drawn), its four words stored back to back, D cycles, one\n");
    printf("GPUSTAT read: the first D with bit 26 set, fastest..slowest over eight start points on shown lines. Every row cold: after\n");
    printf("GP0(01h). The display on (320 x 240), the probe ~37 lines after VBlank's IRQ, at eight start points across a line: the\n");
    printf("fastest..slowest, then the eight in order. No assertions.\n\n");
    defs();
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP1, 0x08000000u | 1u);                                             /* 320 wide, 240 lines, NTSC, 15-bit */
    write32(GP1, 0x05000000u);                                                  /* the display area from (0,0) */
    write32(GP1, 0x06000000u | ((0x260u + 320u * 8u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | (256u << 10) | 16u);
    write32(GP1, 0x03000000u);                                                  /* the display on */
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
        for (int j = 0; j < 8; j++) { const uint32_t x = search(S[i], 0x04000000u, j); rv[i][j] = (uint16_t)x; a = x < a ? x : a; b = x > b ? x : b; }
        r26[i][0] = (uint16_t)a; r26[i][1] = (uint16_t)b;
    }
    waitReady();
    write32(GP0, 0xE1000400u | tpage(2));
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("row                              bit 26\n");
    for (int i = 0; i < NS; i++) printf("%-32s %5u..%-5u : %u %u %u %u %u %u %u %u\n", S[i].name, (unsigned)r26[i][0], (unsigned)r26[i][1], (unsigned)rv[i][0], (unsigned)rv[i][1], (unsigned)rv[i][2], (unsigned)rv[i][3], (unsigned)rv[i][4], (unsigned)rv[i][5], (unsigned)rv[i][6], (unsigned)rv[i][7]);
    printf("\ngpu/gpu-spr-mix9: Done.\n");
    for (;;) VSync(0);
}
