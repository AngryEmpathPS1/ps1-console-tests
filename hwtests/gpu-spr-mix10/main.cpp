/*
 * gpu/gpu-spr-mix10 - SPRITES OF KNOWN ROWS AT 90 EXACT START POINTS ACROSS A LINE: WHERE THE SCAN-OUT'S FETCHES ARE AND WHAT EACH
 * COSTS A SPRITE (the GPU session, 2026-11-29).
 *
 * WHY. gpu-spr-mix9 timed such sprites at eight start points on shown lines, and the scan-out maps before it (gpu-shape-time12-17,
 * 46, 47, 48, 51, 66) at 32. All of them start a probe off two polling loops on Timer 2 - one for VBlank's flag, one for the wait
 * after it - and each loop's turn is ~40 cycles: a probe's start moves over 80 cycles from one step of its binary search to the
 * next (experiments/gpureach/sprpos_preload.js on gpu-spr-mix9: 449.6 .. 522.6 at one start point), wider than a 33-cycle refill.
 * A value where the cost steps inside those 80 cycles is anything between the two costs; only the plateaus are measurements. The
 * consoles' tolls on the plateaus are clean (a refill 33 cycles to a 15-bit sprite, 31 at 8 bits, 27-29 at 4; the line start
 * 83-87 / 80-83 / 65-73) and say the fetches use the bus the sprite's fills and writes use - which wants their PLACES to the cycle.
 *
 * WHAT IT DOES. As gpu-spr-mix9 (a sprite's four words stored back to back, D cycles, one GPUSTAT read, D binary-searched for bit
 * 26), with the start LOCKED to the line: Timer 0 counts the system clock and is reset by hblank (mode 0003h; its reset's place is
 * measured: hwtests/t0-hreset); after the polled wait the probe reads it once, waits what is left to the start point's phase in a
 * loop of 4 cycles a turn and 0 .. 3 single cycles, and stores the words - no RAM access and no branch that depends on anything
 * but the count between the read and the last store. 90 start points 24 cycles apart (phase 0 .. 2,136 of the line's 2,152.5).
 * The display on (320 x 240 NTSC, 15-bit, lines 16 .. 256). "shown" rows start ~37 lines after VBlank's IRQ (80,000 cycles),
 * "blank" rows ~9 lines after it (20,000), in the vertical blanking. Texels cold in every row (GP0(01h) before each probe); "warm"
 * rows have the CLUT loaded by a 1 x 1 sprite of the same CLUT whose texel is on another line of the page, "cold" rows not.
 * First: the lock itself - Timer 0 read again right after the wait instead of the stores, four times a phase.
 *
 * READ IT LIKE THIS. "lock" rows: the four reads alike and the same distance from every phase asked for, or the lock is not exact
 * on this console. Per sprite: its D at each of the 90 start points in order. A sprite's own cycles are its walk's (15 of set-up,
 * the CLUT's 24 / 271 when cold, the rows: experiments/gpureach/opqgraph4.js, semigraph4.js); what is over is the scan-out's - by
 * start point, a refill twice a line and the line start once on shown lines, the line start alone in the blanking. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-spr-mix10.exe --emu`.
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
        "andi $t4, $t4, 2153\n" \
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
/* the sprite's four words at the locked start, then 3 n + k cycles and one GPUSTAT read */
static uint32_t probe4(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "la $t1, 2f\n"
        "sll $t2, %[k], 2\n"
        "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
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
        : [st] "=&r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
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

/* a row of the table: a W x H sprite (cmd 64h or 66h), every texel drawn or none; the CLUT warm or cold; on shown lines or in the blanking */
struct Shape { char name[44]; uint8_t depth, h, warm, blank; uint16_t w, a, b; uint32_t wd[4], pre[4]; };
#define MAXS 48
#define NJ 90
static Shape S[MAXS];
static int NS = 0;
static void spr(uint32_t c, int depth, int w, int h, int drawn, int warm, int blank) {
    if (NS >= MAXS) return;
    Shape& s = S[NS++]; s.depth = (uint8_t)depth; s.w = (uint16_t)w; s.h = (uint8_t)h; s.a = 0; s.b = (uint16_t)(drawn ? w : 0); s.warm = (uint8_t)warm; s.blank = (uint8_t)blank;
    sprintf(s.name, "%d %02x %s %3dx%-2d %s %s", depth == 2 ? 15 : depth ? 8 : 4, (unsigned)c, depth == 2 ? "-" : warm ? "warm" : "cold", w, h, drawn ? "all" : "none", blank ? "blank" : "shown");
    s.wd[0] = (c << 24) | 0x808080u; s.wd[1] = xy(0, 128); s.wd[2] = uv(0, 0, clutOf(depth)); s.wd[3] = ((uint32_t)h << 16) | (uint32_t)w;
    s.pre[0] = 0x64808080u; s.pre[1] = xy(600, 100); s.pre[2] = uv(0, 40, clutOf(depth)); s.pre[3] = (1u << 16) | 1u;   /* the same CLUT, a texel 40 lines down: index 0, not drawn */
}
static void three(int depth, int w, int h, int warm, int blank) { spr(0x64, depth, w, h, 0, warm, blank); spr(0x64, depth, w, h, 1, warm, blank); spr(0x66, depth, w, h, 1, warm, blank); }
static void defs() {
    three(2, 64, 1, 0, 0); three(2, 64, 4, 0, 0); three(2, 256, 1, 0, 0);
    three(0, 64, 1, 1, 0); three(0, 64, 4, 1, 0); three(0, 256, 1, 1, 0);
    three(1, 64, 1, 1, 0); three(1, 64, 4, 1, 0);
    spr(0x64, 0, 64, 1, 1, 0, 0); spr(0x64, 1, 64, 1, 1, 0, 0);          /* the cold CLUT under the fetches */
    spr(0x64, 2, 64, 16, 1, 0, 0); spr(0x66, 0, 64, 16, 1, 1, 0);        /* longer than a line */
    three(2, 64, 2, 0, 1); three(0, 64, 2, 1, 1); spr(0x64, 1, 64, 2, 1, 1, 1);   /* the blanking's line start */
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

/* before a probe: GP0(01h), the caches empty - and for a warm row the 1 x 1 sprite that loads the CLUT, done before the probe */
static void prime(const Shape& s) {
    waitReady();
    write32(GP0, 0x01000000u);
    waitReady();
    if (s.warm) { write32(GP0, s.pre[0]); write32(GP0, s.pre[1]); write32(GP0, s.pre[2]); write32(GP0, s.pre[3]); waitReady(); }
}
static void sync(int blank) {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); const uint32_t w = blank ? 20000u : 80000u; while (now() - t0 < w) {} }
}
static const uint32_t MAXD = 4095;
static uint32_t searchIn(const Shape& s, uint32_t phi, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2, n = mid / 3, k = mid - 3 * n;
        prime(s);
        sync(s.blank);
        const uint32_t st = probe4(s.wd, phi, n, k);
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
    printf("\ngpu/gpu-spr-mix10\n");
    printf("A sprite W x H at 4, 8 and 15 bits (64h clear, 64h drawn, 66h drawn), its four words stored back to back, D cycles, one\n");
    printf("GPUSTAT read: the first D with bit 26 set, at 90 start points 24 cycles apart across a line - the start locked to Timer 0\n");
    printf("(the system clock, reset by hblank). The display on (320 x 240); shown rows ~37 lines after VBlank's IRQ, blank rows ~9.\n");
    printf("Texels cold in every row (GP0(01h)); the CLUT warm or cold. No assertions.\n\n");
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
    write32(GP0, 0x02000000u); write32(GP0, xy(512, 256)); write32(GP0, xy(512, 256));                    /* the pages: 0000h */
    write32(GP0, 0x02F8F8F8u); write32(GP0, xy(0, 480)); write32(GP0, xy(256, 2));                        /* the CLUTs: 7FFFh ... */
    waitReady();
    for (int d = 0; d < 2; d++) {                                                                         /* ... and entry 0 0000h */
        write32(GP0, 0xA0000000u); write32(GP0, xy(0, 480 + d)); write32(GP0, (1u << 16) | 2u); write32(GP0, 0x7FFF0000u); waitReady();
    }
    static const uint16_t LP[6] = { 0, 500, 1001, 1502, 2003, 2136 };
    for (int p = 0; p < 6; p++) { sync(0); lockRead(LP[p]); sync(0); lockRead(LP[p]); for (int t = 0; t < 4; t++) { sync(0); lk[p][t] = (uint16_t)lockRead(LP[p]); } }
    for (int i = 0; i < NS; i++) {
        texture(S[i]);
        waitReady(); write32(GP0, 0xE1000400u | tpage(S[i].depth)); waitReady();
        prime(S[i]); sync(S[i].blank); probe4(S[i].wd, 0, 1000, 0); waitReady(); prime(S[i]); sync(S[i].blank); probe4(S[i].wd, 0, 1000, 0); waitReady();   /* the code and the texels warm */
        uint32_t base = 0;
        for (int j = 0; j < NJ; j++) { const uint32_t x = search(S[i], 24u * (uint32_t)j, base); rv[i][j] = (uint16_t)x; if (!base || x < base) base = x; }
    }
    waitReady();
    write32(GP0, 0xE1000400u | tpage(2));
    write16(T0_MODE, m0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int p = 0; p < 6; p++) printf("lock %4u : %u %u %u %u\n", (unsigned)LP[p], (unsigned)lk[p][0], (unsigned)lk[p][1], (unsigned)lk[p][2], (unsigned)lk[p][3]);
    printf("row                              D at phase 0, 24, .. 2136\n");
    for (int i = 0; i < NS; i++) {
        printf("%-32s :", S[i].name);
        for (int j = 0; j < NJ; j++) printf(" %u", (unsigned)rv[i][j]);
        printf("\n");
    }
    printf("\ngpu/gpu-spr-mix10: Done.\n");
    for (;;) VSync(0);
}
