/*
 * gpu/gpu-rect-mix6 - A FILL OR A FLAT RECTANGLE BEHIND ANOTHER BY HOW LONG ITS WORDS HAVE WAITED (the GPU session, 2026-12-01).
 *
 * WHY. hwtests/gpu-rect-mix5 (four consoles): two fills stored back to back end 19 cycles sooner on the consoles than on
 * v0.377.392, three 45; a flat rectangle behind a fill 34, a fill behind a flat rectangle 15, two flat rectangles 2. And in
 * hwtests/gpu-bw-fill's rows, where each one's words are stored ~350 cycles into the one before, a fill is 24 sooner and a flat
 * rectangle 16. Back to back the second one's words arrive before the first has started; whether the gap between two drawings
 * goes by how long the second's words have waited is the question.
 *
 * WHAT IT DOES. gpu-rect-mix5's lock, probe and search. The first drawing's three words, G turns of a 3-cycle loop, (a
 * GP1(04h) = 0 store in the rows marked gp1, as DrawPrim does), the second's three words, then D cycles and one GPUSTAT read:
 * the first D behind the LAST word with bit 26 set. G = 0, 4, 16, 64, 128 for two fills 64 x 64 and two flat rectangles
 * 64 x 16 in the blanking; G = 128 for the mixed pairs and with GP1(04h); two fills 320 x 240 on shown lines at G = 128.
 * "cal": Timer 0 read in place of the D loop, at start 0 - where the last word went, so the two machines' CPU sides can be
 * seen to agree before their D's are compared.
 *
 * READ IT LIKE THIS. With the cal rows alike, a row's D is comparable machine to machine as it stands. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-rect-mix6.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
/* the lock wraps at the line in CPU cycles: 2,153 on the NTSC crystal. A PAL build (as hwtests/gpu-rect-mix1p; none yet) is this file with 2,172, the PAL
 * crystal's line in this (NTSC) video mode - on the SCPH-7502 a wrap at 2,153 starts 19 cycles early and one probe in ~120 spins
 * 127 seconds (STATUS "Two instrument faults of mine", 2026-11-30). */
#ifndef LOCK_LINE_S
#define LOCK_LINE_S "2153"
#define TEST_NAME "gpu/gpu-rect-mix6"
#endif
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
static uint32_t uv(int u, int v, uint32_t hi) { return (hi << 16) | ((uint32_t)(v & 0xFF) << 8) | (uint32_t)(u & 0xFF); }
static uint32_t tpage(int depth) { return (8u + 2u * (uint32_t)depth) | (1u << 4) | ((uint32_t)depth << 7); }   /* 4-bit X 512, 8-bit X 640, 15-bit X 768; Y 256 */
static uint32_t clutOf(int depth) { return (uint32_t)(480 + depth) << 6; }                             /* (0,480) / (0,481) */

/* THE LOCK: Timer 0 (cycles since hblank's reset) read once; d = phase - count, a line (2,153) more if that is negative (no branch); then
 * d cycles to the cycle - d / 4 turns of a 4-cycle loop and d & 3 single cycles through a sled. Registers only. */
#define LOCK \
        ".set noreorder\n" \
        "lui $t0, 0x1f80\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "subu $t3, %[phi], $t3\n" \
        "sra $t4, $t3, 31\n" \
        "andi $t4, $t4, " LOCK_LINE_S "\n" \
        "addu $t3, $t3, $t4\n" \
        "andi $t5, $t3, 3\n" \
        "srl $t3, $t3, 2\n" \
        "la $t6, 6f\n" \
        "sll $t5, $t5, 2\n" \
        "subu $t6, $t6, $t5\n" \
        "beqz $t3, 5f\n" \
        "nop\n" \
        "7:\n" \
        "addiu $t3, $t3, -1\n" \
        "nop\n" \
        "bnez $t3, 7b\n" \
        "nop\n" \
        "5:\n" \
        "jr $t6\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "6:\n"
/* the drawing's words at the locked start, then 3 n + k cycles and one GPUSTAT read: one probe per word count */
#define DEFPROBE(name, stores, ...) \
static uint32_t name(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k) { \
    uint32_t st; \
    __asm__ volatile( \
        ".set noreorder\n" \
        "la $t1, 2f\n" \
        "sll $t2, %[k], 2\n" \
        "subu $t1, $t1, $t2\n" \
        LOCK \
        stores \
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
        ".set reorder\n" \
        : [st] "=&r"(st), [n] "+r"(n) : __VA_ARGS__, [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory"); \
    return st; \
}
DEFPROBE(probe3, "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n", [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]))
DEFPROBE(probe4, "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n" "sw %[w3], 0x1810($t0)\n", [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]))
DEFPROBE(probe5, "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n" "sw %[w3], 0x1810($t0)\n" "sw %[w4], 0x1810($t0)\n", [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]))
DEFPROBE(probe6, "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n" "sw %[w3], 0x1810($t0)\n" "sw %[w4], 0x1810($t0)\n" "sw %[w5], 0x1810($t0)\n", [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]), [w5] "r"(w[5]))
/* three words stored three times */
DEFPROBE(probe9, "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n" "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n" "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n", [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]))
/* the first drawing's words, g turns of a 3-cycle loop, (GP1(04h) = 0,) the second's words; then the D loop and GPUSTAT, or Timer 0 at once */
static uint32_t probeG(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k, uint32_t g) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n" "la $t1, 2f\n" "sll $t2, %[k], 2\n" "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n"
        "beqz %[g], 8f\n" "nop\n" "9:\n" "addiu %[g], %[g], -1\n" "bnez %[g], 9b\n" "nop\n" "8:\n"
        "sw %[w3], 0x1810($t0)\n" "sw %[w4], 0x1810($t0)\n" "sw %[w5], 0x1810($t0)\n"
        "beqz %[n], 3f\n" "nop\n" "4:\n" "addiu %[n], %[n], -1\n" "bnez %[n], 4b\n" "nop\n" "3:\n" "jr $t1\n" "nop\n" "nop\n" "nop\n" "nop\n" "2:\n" "lw %[st], 0x1814($t0)\n" "nop\n"
        ".set reorder\n"
        : [st] "=&r"(st), [n] "+r"(n), [g] "+r"(g) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]), [w5] "r"(w[5]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "memory");
    return st;
}
static uint32_t probeGS(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k, uint32_t g) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n" "la $t1, 2f\n" "sll $t2, %[k], 2\n" "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n"
        "beqz %[g], 8f\n" "nop\n" "9:\n" "addiu %[g], %[g], -1\n" "bnez %[g], 9b\n" "nop\n" "8:\n"
        "lui $t7, 0x0400\n" "sw $t7, 0x1814($t0)\n"
        "sw %[w3], 0x1810($t0)\n" "sw %[w4], 0x1810($t0)\n" "sw %[w5], 0x1810($t0)\n"
        "beqz %[n], 3f\n" "nop\n" "4:\n" "addiu %[n], %[n], -1\n" "bnez %[n], 4b\n" "nop\n" "3:\n" "jr $t1\n" "nop\n" "nop\n" "nop\n" "nop\n" "2:\n" "lw %[st], 0x1814($t0)\n" "nop\n"
        ".set reorder\n"
        : [st] "=&r"(st), [n] "+r"(n), [g] "+r"(g) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]), [w5] "r"(w[5]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "memory");
    return st;
}
static uint32_t calG(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k, uint32_t g) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n" "la $t1, 2f\n" "sll $t2, %[k], 2\n" "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n"
        "beqz %[g], 8f\n" "nop\n" "9:\n" "addiu %[g], %[g], -1\n" "bnez %[g], 9b\n" "nop\n" "8:\n"
        "sw %[w3], 0x1810($t0)\n" "sw %[w4], 0x1810($t0)\n" "sw %[w5], 0x1810($t0)\n"
        "lhu %[st], 0x1100($t0)\n" "nop\n"
        "2:\n"
        ".set reorder\n"
        : [st] "=&r"(st), [n] "+r"(n), [g] "+r"(g) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]), [w5] "r"(w[5]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "memory");
    return st;
}
static uint32_t calGS(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k, uint32_t g) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n" "la $t1, 2f\n" "sll $t2, %[k], 2\n" "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n"
        "beqz %[g], 8f\n" "nop\n" "9:\n" "addiu %[g], %[g], -1\n" "bnez %[g], 9b\n" "nop\n" "8:\n"
        "lui $t7, 0x0400\n" "sw $t7, 0x1814($t0)\n"
        "sw %[w3], 0x1810($t0)\n" "sw %[w4], 0x1810($t0)\n" "sw %[w5], 0x1810($t0)\n"
        "lhu %[st], 0x1100($t0)\n" "nop\n"
        "2:\n"
        ".set reorder\n"
        : [st] "=&r"(st), [n] "+r"(n), [g] "+r"(g) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]), [w5] "r"(w[5]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "memory");
    return st;
}
/* the lock alone: Timer 0 read again where the first word would be stored */
static uint32_t lockRead(uint32_t phi) {
    uint32_t c;
    __asm__ volatile(
        LOCK
        "lhu %[c], 0x1100($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c] "=&r"(c) : [phi] "r"(phi) : "t0", "t3", "t4", "t5", "t6", "memory");
    return c;
}

/* a row of the table: a drawing of nw words, on shown lines or in the blanking */
struct Shape { char name[44]; uint8_t nw, blank, gp1; uint16_t gap; uint32_t wd[6]; };
#define MAXS 24
#define NJ 90
static Shape S[MAXS];
static int NS = 0;
static Shape& add(const char* kind, int w, int h, int blank, int nw) {
    Shape& s = S[NS < MAXS ? NS++ : MAXS - 1]; s.nw = (uint8_t)nw; s.blank = (uint8_t)blank;
    sprintf(s.name, "%s %3dx%-3d %s", kind, w, h, blank ? "blank" : "shown");
    return s;
}
static void rect(uint32_t c, int w, int h, int blank) {     /* 60h flat, 62h semi; 02h the fill */
    Shape& s = add(c == 0x02 ? "02 fill" : c == 0x62 ? "62 semi" : "60 flat", w, h, blank, 3);
    s.wd[0] = (c << 24) | 0x808080u; s.wd[1] = xy(0, 128); s.wd[2] = ((uint32_t)h << 16) | (uint32_t)w;
}
static void tri(uint32_t c, int w, int h, int blank) {      /* 20h / 22h: the top-left half */
    Shape& s = add(c == 0x22 ? "22 semi tri" : "20 flat tri", w, h, blank, 4);
    s.wd[0] = (c << 24) | 0x808080u; s.wd[1] = xy(0, 128); s.wd[2] = xy(w, 128); s.wd[3] = xy(0, 128 + h);
}
static void quad(uint32_t c, int w, int h, int blank) {     /* 28h */
    Shape& s = add("28 flat quad", w, h, blank, 5);
    s.wd[0] = (c << 24) | 0x808080u; s.wd[1] = xy(0, 128); s.wd[2] = xy(w, 128); s.wd[3] = xy(0, 128 + h); s.wd[4] = xy(w, 128 + h);
}
/* a 3-word drawing n times (1, 2, 3), or drawing a then drawing b (n = 0) */
static uint32_t w0of(uint32_t c) { return (c << 24) | 0x808080u; }
static void pair(uint32_t ca, uint32_t cb, int blank, int gap, int gp1, int big = 0) {
    const int wa = big ? 320 : 64, ha = big ? 240 : ca == 0x02 ? 64 : 16, wb = big ? 320 : 64, hb = big ? 240 : cb == 0x02 ? 64 : 16;
    Shape& s = S[NS < MAXS ? NS++ : MAXS - 1]; s.nw = 6; s.blank = (uint8_t)blank; s.gap = (uint16_t)gap; s.gp1 = (uint8_t)gp1;
    sprintf(s.name, "%02x %02x G%-3d%s%s %s", (unsigned)ca, (unsigned)cb, gap, gp1 ? " gp1" : "", big ? " 320x240" : "", blank ? "blank" : "shown");
    s.wd[0] = w0of(ca); s.wd[1] = xy(0, 128); s.wd[2] = ((uint32_t)ha << 16) | (uint32_t)wa;
    s.wd[3] = w0of(cb); s.wd[4] = xy(0, 128); s.wd[5] = ((uint32_t)hb << 16) | (uint32_t)wb;
}
static void defs() {
    static const int G[5] = { 0, 4, 16, 64, 128 };
    for (int i = 0; i < 5; i++) pair(0x02, 0x02, 1, G[i], 0);
    for (int i = 0; i < 5; i++) pair(0x60, 0x60, 1, G[i], 0);
    pair(0x02, 0x60, 1, 128, 0); pair(0x60, 0x02, 1, 128, 0);
    pair(0x02, 0x02, 1, 128, 1); pair(0x60, 0x60, 1, 128, 1);
    pair(0x02, 0x02, 0, 128, 1, 1);
}
static uint32_t probe(const Shape& s, uint32_t phi, uint32_t n, uint32_t k) { return s.gp1 ? probeGS(s.wd, phi, n, k, s.gap) : probeG(s.wd, phi, n, k, s.gap); }
static uint32_t cal(const Shape& s) { return s.gp1 ? calGS(s.wd, 0, 0, 0, s.gap) : calG(s.wd, 0, 0, 0, s.gap); }
static uint16_t cv[MAXS][3];

static void prime(const Shape&) { waitReady(); }
static void sync(int blank) {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); const uint32_t w = blank ? 20000u : 80000u; while (now() - t0 < w) {} }
}
static const uint32_t MAXD = 16383;
static uint32_t searchIn(const Shape& s, uint32_t phi, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2, n = mid / 3, k = mid - 3 * n;
        prime(s);
        sync(s.blank);
        const uint32_t st = probe(s, phi, n, k);
        if (st & 0x04000000u) hi = mid; else lo = mid + 1;
    }
    return lo;
}
/* about the row's first value when there is one (512 cycles: 9 probes), the whole range when the answer is at that bracket's edge */
static uint32_t search(const Shape& s, uint32_t phi, uint32_t base) {
    if (base) {
        const uint32_t lo = base > 200 ? base - 200 : 0, hi = lo + 512;
        const uint32_t x = searchIn(s, phi, lo, hi);
        if (x > lo && x < hi) return x;
    }
    return searchIn(s, phi, 0, MAXD + 1);
}

static uint16_t rv[MAXS][NJ];
static uint16_t lk[6][4];
int main() {
    printf("\n" TEST_NAME "\n");
    printf("A drawing that fetches nothing (flat rectangles, fills, flat polygons), its words stored back to back, D cycles, one\n");
    printf("GPUSTAT read: the first D with bit 26 set, at 90 start points 24 cycles apart across a line - the start locked to Timer 0\n");
    printf("(the system clock, reset by hblank). The display on (320 x 240, X1 608); shown rows ~37 lines after VBlank's IRQ, blank rows ~9.\n");
    printf("No assertions.\n\n");
    defs();
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP1, 0x08000000u | 1u);                                             /* 320 wide, 240 lines, NTSC, 15-bit */
    write32(GP1, 0x05000000u);                                                  /* the display area from (0,0) */
    write32(GP1, 0x06000000u | ((0x260u + 320u * 8u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | (256u << 10) | 16u);
    write32(GP1, 0x03000000u);                                                  /* the display on */
    write16(T0_MODE, 0x0003);                                                   /* Timer 0: the system clock, reset by hblank */
    write32(GP0, 0xE1000400u | tpage(0));
    write32(GP0, 0xE2000000u);
    write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u);
    write32(GP0, 0xE6000000u);
    waitReady();
    static const uint16_t LP[6] = { 0, 500, 1001, 1502, 2003, 2136 };
    for (int p = 0; p < 6; p++) { sync(0); lockRead(LP[p]); sync(0); lockRead(LP[p]); for (int t = 0; t < 4; t++) { sync(0); lk[p][t] = (uint16_t)lockRead(LP[p]); } }
    for (int i = 0; i < NS; i++) {
        prime(S[i]); sync(S[i].blank); probe(S[i], 0, 1000, 0); waitReady(); prime(S[i]); sync(S[i].blank); probe(S[i], 0, 1000, 0); waitReady();   /* the code warm */
        for (int t = 0; t < 3; t++) { prime(S[i]); sync(S[i].blank); cv[i][t] = (uint16_t)cal(S[i]); waitReady(); }
        uint32_t base = 0;
        for (int j = 0; j < NJ; j++) { const uint32_t x = search(S[i], 24u * (uint32_t)j, base); rv[i][j] = (uint16_t)x; if (!base || x < base) base = x; }
    }
    waitReady();
    write32(GP0, 0xE1000400u | tpage(2));
    write16(T0_MODE, m0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int p = 0; p < 6; p++) printf("lock %4u : %u %u %u %u\n", (unsigned)LP[p], (unsigned)lk[p][0], (unsigned)lk[p][1], (unsigned)lk[p][2], (unsigned)lk[p][3]);
    for (int i = 0; i < NS; i++) printf("cal %-28s : %u %u %u\n", S[i].name, (unsigned)cv[i][0], (unsigned)cv[i][1], (unsigned)cv[i][2]);
    printf("row                              D at phase 0, 24, .. 2136\n");
    for (int i = 0; i < NS; i++) {
        printf("%-32s :", S[i].name);
        for (int j = 0; j < NJ; j++) printf(" %u", (unsigned)rv[i][j]);
        printf("\n");
    }
    printf("\n" TEST_NAME ": Done.\n");
    for (;;) VSync(0);
}
