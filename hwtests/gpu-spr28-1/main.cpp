/*
 * gpu/gpu-spr28-1 - A TEXTURED SPRITE'S BIT 28 WHEN ITS FOUR WORDS ARRIVE APART: which word the hold follows (GPU timing 2,
 * PATH-TO-ACCURATE #2 "sprite bit 28", 2026-12-12).
 *
 * WHY. hwtests/gpu-replay's Valkyrie Profile windows (experiments/fuzz-all/gpuseedscore.js vp, v0.377.455) read bit 28 low here
 * on nearly every sprite: 0 where the four new-GPU consoles read 5 (a 4- or 8-bit sprite whose CLUT is the one before's), 20
 * against 22 (a 4-bit CLUT reload), 264 against 274 (8-bit) - the old-GPU SCPH-1001 reads 5 / 20 / 263. hwtests/gpu-spr-mix, the
 * same probe (probe4, four register stores back to back), reads within 1 of the consoles (8 / 31 / 278 against 8 / 32 / 279). A
 * traced core (scratch/_cores/b28t: every GPUSTAT read within 40 cycles of a GP0 store, with what holds bit 28) shows why: in the
 * replay the four stores reach GP0 15 cycles from the first to the last (its probe's code fetched cold behind the DMA list and the
 * sync loops), in gpu-spr-mix 3. This core holds a sprite's bit 28 from its COMMAND word (taken 5 after its store, + 12:
 * GPU_CMD28_HOLD), so spread words end the hold before the last word lands (0); the consoles read 5 there and 8 in gpu-spr-mix -
 * the last word's store + 14 in both. The reloads move with the spread on the consoles and here alike, the 8-bit one less so.
 *
 * WHAT IT DOES. gpu-spr-mix's timing (interrupts off, D cycles in a 3-cycle loop after the sprite's LAST store, one GPUSTAT read, D
 * binary-searched for bit 26 and for bit 28, four start points in the vertical blanking, one probe a frame). A 16x16 sprite 64h
 * (modulated 808080h) at (0,128), every texel drawn, its four stores with N nops between them (A before the second word, B before
 * the third - the CLUT's - C before the fourth):
 *   gaps  0/0/0  1/1/1  2/2/2  4/4/4  8/8/8 (all apart)  0/0/4  0/0/8  0/0/16 (the last late)  0/4/0  0/8/0 (the CLUT's late)
 *         4/0/0  8/0/0  16/0/0 (the command early)
 *   kinds 4 prev (4-bit, the same sprite drawn before: no reload), 4 cold (after GP0(01h): a 16-entry reload), 8 prev, 8 cold
 *         (256 entries), 15 prev (15-bit: no CLUT)
 *
 * READ IT LIKE THIS. Per row bit 26's D and bit 28's, fastest..slowest. If bit 28 follows the last word, a kind's prev rows read
 * one D whatever the gaps; if it follows the command word, they fall by the gaps before the last word (A + B + C), as this core
 * has them. The cold rows: how the reload's end moves with each gap. PREDICTED.txt has this core's rows, written before any
 * console ran it. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-spr28-1 --emu`.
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
static uint32_t tpage(int depth) { return (uint32_t)(8 + 2 * depth) | (1u << 4) | ((uint32_t)depth << 7); }   /* X 512 / 640 / 768, Y 256 */
static uint32_t clutOf(int depth) { return depth < 2 ? (uint32_t)(480 + depth) << 6 : 0; }                 /* (0,480) / (0,481) */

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
template <int A, int B, int C> static uint32_t pg(const uint32_t* w, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(PROBE_HEAD
        "sw %[w0], 0x1810($t0)\n"
        ".rept %[a]\n nop\n .endr\n"
        "sw %[w1], 0x1810($t0)\n"
        ".rept %[b]\n nop\n .endr\n"
        "sw %[w2], 0x1810($t0)\n"
        ".rept %[c]\n nop\n .endr\n"
        "sw %[w3], 0x1810($t0)\n"
        PROBE_TAIL
        : [st] "=r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [k] "r"(k), [a] "i"(A), [b] "i"(B), [c] "i"(C)
        : "t0", "t1", "t2", "memory");
    return st;
}
typedef uint32_t (*Probe)(const uint32_t*, uint32_t, uint32_t);
#define NG 13
static const Probe PG[NG] = { pg<0, 0, 0>, pg<1, 1, 1>, pg<2, 2, 2>, pg<4, 4, 4>, pg<8, 8, 8>, pg<0, 0, 4>, pg<0, 0, 8>, pg<0, 0, 16>,
    pg<0, 4, 0>, pg<0, 8, 0>, pg<4, 0, 0>, pg<8, 0, 0>, pg<16, 0, 0> };
static const char* const GN[NG] = { "0/0/0", "1/1/1", "2/2/2", "4/4/4", "8/8/8", "0/0/4", "0/0/8", "0/0/16", "0/4/0", "0/8/0", "4/0/0",
    "8/0/0", "16/0/0" };

struct Shape { char name[26]; uint8_t depth, prev, g; uint32_t w[4]; };
#define MAXS 80
static Shape S[MAXS];
static int NS = 0;
static void spr(int depth, int prev, int g) {
    Shape& s = S[NS++]; s.depth = (uint8_t)depth; s.prev = (uint8_t)prev; s.g = (uint8_t)g;
    sprintf(s.name, "%d %s %s", depth == 2 ? 15 : depth ? 8 : 4, prev ? "prev" : "cold", GN[g]);
    s.w[0] = 0x64808080u; s.w[1] = xy(0, 128); s.w[2] = clutOf(depth) << 16; s.w[3] = (16u << 16) | 16u;
}
static void defs() {
    static const int K[5][2] = { { 0, 1 }, { 0, 0 }, { 1, 1 }, { 1, 0 }, { 2, 1 } };
    for (int i = 0; i < 5; i++) for (int g = 0; g < NG; g++) spr(K[i][0], K[i][1], g);
}

static uint32_t probe(const Shape& s, uint32_t d) { const uint32_t n = d / 3, k = d - 3 * n; return PG[s.g](s.w, n, k); }
/* before a probe: "prev" - the same sprite drawn and finished; "cold" - GP0(01h), the caches empty */
static void prime(const Shape& s) {
    waitReady();
    if (s.prev) { for (int i = 0; i < 4; i++) write32(GP0, s.w[i]); } else write32(GP0, 0x01000000u);
    waitReady();
}
static void sync(int j) {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); const uint32_t w = 20000u + 271u * (uint32_t)j; while (now() - t0 < w) {} }
}
static const uint32_t MAXD = 1023;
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

static uint16_t r26[MAXS][2], r28[MAXS][2];
int main() {
    printf("\ngpu/gpu-spr28-1\n");
    printf("A 16x16 textured sprite (64h, 4- / 8- / 15-bit, every texel drawn), its four words stored with A / B / C nops between them,\n");
    printf("D cycles after the last, one GPUSTAT read: the first D with bit 26 set and with bit 28 set, fastest..slowest over four start\n");
    printf("points in the blanking. prev: after the same sprite, finished (no CLUT reload). cold: after GP0(01h). No assertions.\n\n");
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
    write32(GP0, 0x02000000u); write32(GP0, xy(512, 256)); write32(GP0, xy(256, 256));                    /* the 4- and 8-bit pages ... */
    write32(GP0, 0x02F8F8F8u); write32(GP0, xy(0, 480)); write32(GP0, xy(256, 2));                        /* the CLUTs: 7FFFh ... */
    waitReady();
    for (int d = 0; d < 2; d++) {                                                                         /* ... and entry 0 0000h */
        write32(GP0, 0xA0000000u); write32(GP0, xy(0, 480 + d)); write32(GP0, (1u << 16) | 2u); write32(GP0, 0x7FFF0000u); waitReady();
    }
    write32(GP0, 0x02F8F8F8u); write32(GP0, xy(768, 256)); write32(GP0, xy(16, 16));                      /* the 15-bit texels: 7FFFh */
    waitReady();
    for (int d = 0; d < 2; d++) {                                                                         /* index 1 everywhere: drawn */
        const int per = d ? 2 : 4, x = d ? 640 : 512;
        write32(GP0, 0xA0000000u); write32(GP0, xy(x, 256)); write32(GP0, (16u << 16) | (uint32_t)(16 / per));
        const uint32_t h = d ? 0x0101u : 0x1111u;
        for (int i = 0; i < 16 * 16 / per / 2; i++) write32(GP0, h | (h << 16));
        waitReady();
    }
    for (int i = 0; i < NS; i++) {
        waitReady(); write32(GP0, 0xE1000400u | tpage(S[i].depth)); waitReady();
        prime(S[i]); probe(S[i], 600); waitReady(); prime(S[i]); probe(S[i], 600); waitReady();   /* the code and the texels warm */
        uint32_t a = 0xFFFFFFFFu, b = 0, c = 0xFFFFFFFFu, d = 0;
        for (int j = 0; j < 4; j++) {
            const uint32_t x = search(S[i], 0x04000000u, j), y = search(S[i], 0x10000000u, j);
            a = x < a ? x : a; b = x > b ? x : b; c = y < c ? y : c; d = y > d ? y : d;
        }
        r26[i][0] = (uint16_t)a; r26[i][1] = (uint16_t)b; r28[i][0] = (uint16_t)c; r28[i][1] = (uint16_t)d;
    }
    waitReady();
    write32(GP0, 0xE1000400u | tpage(0));
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("row                         bit 26        bit 28\n");
    for (int i = 0; i < NS; i++)
        printf("%-26s %5u..%-5u  %5u..%-5u\n", S[i].name, (unsigned)r26[i][0], (unsigned)r26[i][1], (unsigned)r28[i][0], (unsigned)r28[i][1]);
    printf("\ngpu/gpu-spr28-1: Done.\n");
    for (;;) VSync(0);
}
