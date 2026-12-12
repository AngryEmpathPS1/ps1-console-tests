/*
 * gpu/gpu-tex-join8 - A TEXTURED QUAD SENT BOTTOM HALF FIRST, SWEPT: what sets the 130-136 its join hides, where the top-half-
 * first quad hides 125? (GPU timing 2, PATH-TO-ACCURATE #2, 2026-12-12.)
 *
 * WHY. gpu-tex-join7 on the SCPH-7001 and the PSone (STATUS "A quad's first half draws before its fourth vertex"): the kite sent
 * DBCA (the B-row bottom half DBC first, then the M-row top half BCA) hides 130 at B 8 for every M 1-8, 136 / 132 at B 2 / 4,
 * and 86 at B 1 (the below-the-cap sum), where ABCD hides 44 / 78 / 125-126. v0.377.455's cap (200 ticks, 126 cycles) is
 * the normal order's; the reversed order is its KNOWN-OPEN. One width (64) and four B were measured: too few to fit. This sweeps
 * the reversed kites as join5 swept the normal ones, and repeats join6's held-back fourth vertex and join7's move across on them.
 *
 * WHAT IT DOES. gpu-tex-join5's harness unchanged (the words before the last four stored, the last four back to back, D from
 * the last; eight start points; bit 26 and bit 28). 4-bit opaque kites A (W/2,0), B (0,M), C (W,M), D (W/2,M+B), texels fixed;
 * VQ DBCA with its lone halves VT1 DBC (B rows) and VT2 BCA (M rows); KQ ABCD with KT1 ABC and KT2 BCD:
 *   VQ / VT1 / VT2 at M 8, B 1 2 3 4 8 16, 32 / 64 / 96 wide; 16 wide at B 2 and 8;
 *   the same at 64 wide, B 2, M 2 and 16 (does the top half's size matter where B is short?);
 *   KQ / KT1 / KT2 64 wide M 8 B 8 (this run's own normal-order anchor);
 *   VQ 64 wide M 8 B 8 with its fourth vertex (A) held back g = 15 63 129 255 513 cycles, and B 2 at g 63 / 513 (join6's split:
 *   the first seven words stored, a countdown of g cycles, the rest; "g<g>");
 *   VQ / VT1 / VT2 64 wide M 8 B 8 moved right x = 8 and 24, VQ alone at x = 4 and 16 ("x<n>").
 * The forecast (PREDICTED.txt) is frozen before any console runs it.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-tex-join8.exe --emu`.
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
static const char* const V[2][3] = { { "KQ", "KT1", "KT2" }, { "VQ", "VT1", "VT2" } };
static const char* const O[2][3] = { { "ABCD", "ABC", "BCD" }, { "DBCA", "DBC", "BCA" } };
/* one polygon j (0 the quad, 1 / 2 its halves) of the kite; the quad's words from the fourth vertex on held back n turns */
static void one(bool rev, int j, int w, int m, int b, int x0, uint32_t n) {
    if (x0) sprintf(nm[K], "opaq tex4 %s %dx%d m%d x%d", V[rev][j], w, m + b, m, x0);
    else if (n) sprintf(nm[K], "opaq tex4 %s %dx%d m%d g%u", V[rev][j], w, m + b, m, (unsigned)(3 * n));
    else sprintf(nm[K], "opaq tex4 %s %dx%d m%d", V[rev][j], w, m + b, m);
    Shape& s = kpolyD(nm[K++], j ? 0x25 : 0x2D, 0, w, m, m + b, O[rev][j], x0);
    if (n) { s.split = 7; s.gap = n; }
}
static void three(bool rev, int w, int m, int b, int x0) { for (int j = 0; j < 3; j++) one(rev, j, w, m, b, x0, 0); }
static void defs() {
    static const int B6[6] = { 1, 2, 3, 4, 8, 16 }, W3[3] = { 32, 64, 96 };
    static const uint32_t G5[5] = { 5, 21, 43, 85, 171 };
    for (int a = 0; a < 3; a++) for (int c = 0; c < 6; c++) three(true, W3[a], 8, B6[c], 0);
    three(true, 16, 8, 2, 0); three(true, 16, 8, 8, 0);
    three(true, 64, 2, 2, 0); three(true, 64, 16, 2, 0);
    three(false, 64, 8, 8, 0);
    for (int g = 0; g < 5; g++) one(true, 0, 64, 8, 8, 0, G5[g]);
    one(true, 0, 64, 8, 2, 0, 21); one(true, 0, 64, 8, 2, 0, 171);
    three(true, 64, 8, 8, 8); three(true, 64, 8, 8, 24);
    one(true, 0, 64, 8, 8, 4, 0); one(true, 0, 64, 8, 8, 16, 0);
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
    printf("\ngpu/gpu-tex-join8\n");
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
    printf("\ngpu/gpu-tex-join8: Done.\n");
    for (;;) VSync(0);
}
