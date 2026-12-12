/*
 * gpu/gpu-tex-join9 - WHAT MAKES A QUAD'S JOIN "REVERSED", AND ITS LAW OVER WIDTH (GPU timing 2, PATH-TO-ACCURATE #2, 2026-12-12).
 *
 * WHY. gpu-tex-join8 on the SCPH-7001 and the PSone (two runs each, alike; STATUS "gpu-tex-join8: the reversed quad's join"): the
 * kite sent DBCA (its bottom half first) hides 128 + 16 / B at 64 wide (136 .. 129 at B 2 .. 16), 126 / 125 at 32 wide (as ABCD
 * does) and 136 / 130 / 136 / 134 / 131 / 129 at 96 wide, B 1 .. 16 - where v0.377.455 caps every order at 126, which reads the
 * quad's own time 9.3 cycles RMS against 454's 3.0. Two questions before a model: what the consoles count as the reversed order
 * - the first vertex below the last, or the first half below the edge the halves share, or the shared edge's direction - and how
 * the hidden time goes with the width.
 *
 * WHAT IT DOES. gpu-tex-join8's harness unchanged (the last four words back to back, D from the last; eight start points; bit 26
 * and bit 28). 4-bit opaque kites A (W/2,0), B (0,M), C (W,M), D (W/2,M+B), texels fixed; a quad "<order>Q" with its lone halves
 * "<order>1" (its first three vertices) and "<order>2" (its last three):
 *   the four orders ABCD ACBD DBCA DCBA at 64 wide, M 8, B 2 and 8 (the shared edge BC either way, either half first);
 *   the same four on the kite turned on its side ("s": A (0,W/2), B (M,0), C (M,W), D (M+B,W/2); the shared edge upright, the
 *   first and last vertices at one height);
 *   DBCA at 24 / 48 / 80 / 128 wide, M 8, B 2 / 4 / 16 (the width);
 *   DBCA 64 wide B 8 at M 4 and 32 (the top half's rows).
 * The forecast (PREDICTED.txt) is frozen before any console runs it.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-tex-join9.exe --emu`.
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
static Shape& kpolyD(const char* nm, uint32_t c, int d, int w, int m, int h, const char* order, bool side) {
    Shape& s = add(nm, d);
    const int hx = w / 2 > 255 ? 255 : w / 2, u1 = w > 255 ? 255 : w;
    const int vx[4] = { w / 2, 0, w, w / 2 }, vy[4] = { 0, m, m, h }, tu[4] = { hx, 0, u1, hx }, tv[4] = { 0, m, m, h - 1 };
    W(s, (c << 24) | T);
    for (int k = 0; order[k]; k++) { const int v = order[k] - 'A';
        W(s, side ? Q(0, vy[v], vx[v]) : Q(0, vx[v], vy[v])); W(s, uv(side ? tv[v] : tu[v], side ? tu[v] : tv[v], k == 0 ? CLUT : k == 1 ? tpageS(d) : 0)); }
    return s;
}
static char nm[96][32];
static int K = 0;
/* the quad and its halves of one order: "opaq tex4 DBCAQ 64x16 m8" (its first three vertices "DBCA1", its last three "DBCA2"; on its side "sDBCAQ") */
static void three(const char* ord, bool side, int w, int m, int b) {
    for (int j = 0; j < 3; j++) {
        char o[5]; if (j == 0) { for (int k = 0; k < 4; k++) o[k] = ord[k]; o[4] = 0; } else { for (int k = 0; k < 3; k++) o[k] = ord[j - 1 + k]; o[3] = 0; }
        sprintf(nm[K], "opaq tex4 %s%s%c %dx%d m%d", side ? "s" : "", ord, j == 0 ? 'Q' : (char)('0' + j), w, m + b, m);
        kpolyD(nm[K++], j ? 0x25 : 0x2D, 0, w, m, m + b, o, side);
    }
}
static void defs() {
    static const char* const ORD[4] = { "ABCD", "ACBD", "DBCA", "DCBA" };
    static const int B2[2] = { 2, 8 }, W4[4] = { 24, 48, 80, 128 }, B3[3] = { 2, 4, 16 };
    for (int s = 0; s < 2; s++) for (int o = 0; o < 4; o++) for (int b = 0; b < 2; b++) three(ORD[o], s != 0, 64, 8, B2[b]);
    for (int a = 0; a < 4; a++) for (int b = 0; b < 3; b++) three("DBCA", false, W4[a], 8, B3[b]);
    three("DBCA", false, 64, 4, 8); three("DBCA", false, 64, 32, 8);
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
    printf("\ngpu/gpu-tex-join9\n");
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
    printf("\ngpu/gpu-tex-join9: Done.\n");
    for (;;) VSync(0);
}
