/*
 * gpu/gpu-tex-join7 - A TEXTURED QUAD'S HALVES REVERSED, AND THE QUAD MOVED ACROSS: does the time its join hides follow the first
 * half drawn, and does it follow where the quad sits? (GPU timing 2, PATH-TO-ACCURATE #2, 2026-12-11.)
 *
 * WHY. gpu-tex-join4 / -join5 on the SCPH-7001 and the PSone: a 4-bit textured quad (2Dh) hides 44 / 78 / ~125 cycles of its two
 * lone halves (25h) at first-half rows 1 / 2 / 4+, and never more than ~126 at widths 16-96 (STATUS "The quad join on the 7001").
 * A quad draws (v0,v1,v2) then (v1,v2,v3); join4 always put the M-row half first. Two questions an outside review (2026-12-11)
 * asked: if the hidden time is set by the first half's work, sending the same union with its halves swapped should move the
 * 44 / 78 / 125 with the half drawn first; and a 32-pixel block or write-back boundary would leave a mark that follows the quad's
 * x, where a width-over-rows term would not.
 *
 * WHAT IT DOES. gpu-tex-join5's harness unchanged (the words before the last four stored, the last four back to back, D from
 * the last; eight start points; bit 26 and bit 28). 4-bit opaque kites A (W/2,0), B (0,M), C (W,M), D (W/2,M+B), texels fixed:
 *   KQ ABCD with KT1 ABC and KT2 BCD (the top half first), VQ DBCA with VT1 DBC and VT2 BCA (the bottom half first), 64 wide,
 *   (M,B) = (1,8) (2,8) (4,8) (8,8) (8,1) (8,2) (8,4);
 *   KQ / KT1 / KT2 64 wide, M 4 B 8, moved right by x = 1 2 4 8 15 16 24 ("x<n>"; x 0 is the (4,8) row above), and 96 wide
 *   by x = 0 8 16 24.
 * The forecast (PREDICTED.txt) is frozen before any console runs it.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-tex-join7.exe --emu`.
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
static const uint32_t CLUT = (480u << 6) | 0u;
static uint32_t tpage(int depth) { return 8u | (1u << 4) | ((uint32_t)depth << 7); }   /* X 512, Y 256 */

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
static uint32_t probe1(const uint32_t* w, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(PROBE_HEAD
        "sw %[w0], 0x1810($t0)\n"
        PROBE_TAIL
        : [st] "=r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [k] "r"(k) : "t0", "t1", "t2", "memory");
    return st;
}
static uint32_t probe2(const uint32_t* w, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(PROBE_HEAD
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        PROBE_TAIL
        : [st] "=r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [k] "r"(k) : "t0", "t1", "t2", "memory");
    return st;
}
static uint32_t probe3(const uint32_t* w, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(PROBE_HEAD
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        PROBE_TAIL
        : [st] "=r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [k] "r"(k) : "t0", "t1", "t2", "memory");
    return st;
}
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
/* the gap: n turns of a three-cycle countdown (the probe's own loop), none at n = 0 */
static void gapw(uint32_t n) {
    __asm__ volatile(".set noreorder\n"
        "beqz %[n], 2f\n"
        "nop\n"
        "1:\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 1b\n"
        "nop\n"
        "2:\n"
        ".set reorder\n"
        : [n] "+r"(n) : : "memory");
}

struct Shape { const char* name; int depth; int n; int split; uint32_t gap; uint32_t w[12]; };
static Shape S[96];
static int NS = 0;
static Shape& add(const char* name, int depth) { Shape& s = S[NS++]; s.name = name; s.depth = depth; s.n = 0; s.split = 0; s.gap = 0; return s; }
static void W(Shape& s, uint32_t v) { s.w[s.n++] = v; }
static const uint32_t T = 0x808080u;
static uint32_t Q(int x0, int x, int y) { return xy(x0 + x, 128 + y); }
static uint32_t tpageS(int d) { return ((d & 16) ? 12u : 8u) | (1u << 4) | ((uint32_t)(d & 3) << 7); }
/* the kite (W/2,0),(0,M),(W,M),(W/2,H), texel (x, y) at each vertex: order "ABCD" the quad, "ABC" / "BCD" its halves */
static Shape& kpolyD(const char* nm, uint32_t c, int d, int w, int m, int h, const char* order, int x0) {
    Shape& s = add(nm, d);
    const int hx = w / 2 > 255 ? 255 : w / 2, u1 = w > 255 ? 255 : w;
    const int vx[4] = { w / 2, 0, w, w / 2 }, vy[4] = { 0, m, m, h }, tu[4] = { hx, 0, u1, hx }, tv[4] = { 0, m, m, h - 1 };
    W(s, (c << 24) | T);
    for (int k = 0; order[k]; k++) { const int v = order[k] - 'A'; W(s, Q(x0, vx[v], vy[v])); W(s, uv(tu[v], tv[v], k == 0 ? CLUT : k == 1 ? tpageS(d) : 0)); }
    return s;
}
static char nm[96][32];
static int K = 0;
/* the quad and its halves: "opaq tex4 KQ 64x12 m4" (rev: VQ / VT1 / VT2, the bottom half first), " x<n>" when moved right */
static void three(bool rev, int w, int m, int b, int x0) {
    static const char* const V[2][3] = { { "KQ", "KT1", "KT2" }, { "VQ", "VT1", "VT2" } };
    static const char* const O[2][3] = { { "ABCD", "ABC", "BCD" }, { "DBCA", "DBC", "BCA" } };
    for (int j = 0; j < 3; j++) {
        if (x0) sprintf(nm[K], "opaq tex4 %s %dx%d m%d x%d", V[rev][j], w, m + b, m, x0);
        else sprintf(nm[K], "opaq tex4 %s %dx%d m%d", V[rev][j], w, m + b, m);
        kpolyD(nm[K++], j ? 0x25 : 0x2D, 0, w, m, m + b, O[rev][j], x0);
    }
}
static void defs() {
    static const int MB[7][2] = { { 1, 8 }, { 2, 8 }, { 4, 8 }, { 8, 8 }, { 8, 1 }, { 8, 2 }, { 8, 4 } };
    static const int X64[7] = { 1, 2, 4, 8, 15, 16, 24 }, X96[4] = { 0, 8, 16, 24 };
    for (int a = 0; a < 7; a++) { three(false, 64, MB[a][0], MB[a][1], 0); three(true, 64, MB[a][0], MB[a][1], 0); }
    for (int a = 0; a < 7; a++) three(false, 64, 4, 8, X64[a]);
    for (int a = 0; a < 4; a++) three(false, 96, 4, 8, X96[a]);
}
/* the words before the split stored, the gap, the rest stored: all but the last four plainly, the last 1-4 back to back and timed */
static uint32_t probe(const Shape& s, uint32_t d) {
    const uint32_t n = d / 3, k = d - 3 * n;
    int i = 0;
    for (; i < s.split; i++) write32(GP0, s.w[i]);
    gapw(s.gap);
    for (; i < s.n - 4; i++) write32(GP0, s.w[i]);
    const int r = s.n - i;
    return r == 1 ? probe1(s.w + i, n, k) : r == 2 ? probe2(s.w + i, n, k) : r == 3 ? probe3(s.w + i, n, k) : probe4(s.w + i, n, k);
}
static void sync(int j) {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); const uint32_t w = 20000u + 271u * (uint32_t)j; while (now() - t0 < w) {} }
}
static const uint32_t MAXD = 65000;
static uint32_t search(const Shape& s, uint32_t bit, int j) {
    uint32_t lo = 0, hi = MAXD + 1;
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        sync(j);
        const uint32_t st = probe(s, mid);
        if (st & bit) hi = mid; else lo = mid + 1;
    }
    return lo;
}

int main() {
    printf("\ngpu/gpu-tex-join7\n");
    printf("A lone polygon's last words stored back to back, D cycles, one GPUSTAT read: the first D with bit 26 set\n");
    printf("and with bit 28 set, fastest..slowest over eight start points in the blanking. No assertions.\n\n");
    defs();
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u | tpage(2));
    write32(GP0, 0xE2000000u);
    write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u);
    write32(GP0, 0xE6000000u);
    write32(GP0, 0x027F7F7Fu | 0x00808080u); write32(GP0, xy(512, 256)); write32(GP0, xy(256, 256));
    write32(GP0, 0x02F8F8F8u); write32(GP0, xy(0, 480)); write32(GP0, xy(256, 2));
    waitReady();
    static uint32_t r26[96][2], r28[96][2];
    for (int i = 0; i < NS; i++) {
        waitReady(); write32(GP0, 0xE1000400u | tpageS(S[i].depth)); waitReady();
        probe(S[i], 6000); waitReady(); probe(S[i], 6000); waitReady();   /* the code and the texels warm */
        uint32_t a = 0xFFFFFFFFu, b = 0, c = 0xFFFFFFFFu, d = 0;
        for (int j = 0; j < 8; j++) {
            const uint32_t x = search(S[i], 0x04000000u, j), y = search(S[i], 0x10000000u, j);
            a = x < a ? x : a; b = x > b ? x : b; c = y < c ? y : c; d = y > d ? y : d;
        }
        r26[i][0] = a; r26[i][1] = b; r28[i][0] = c; r28[i][1] = d;
    }
    waitReady();
    write32(GP0, 0xE1000400u | tpage(2));
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("shape                  bit 26        bit 28\n");
    for (int i = 0; i < NS; i++)
        printf("%-26s %5u..%-5u  %5u..%-5u\n", S[i].name, (unsigned)r26[i][0], (unsigned)r26[i][1], (unsigned)r28[i][0], (unsigned)r28[i][1]);
    printf("\ngpu/gpu-tex-join7: Done.\n");
    for (;;) VSync(0);
}
