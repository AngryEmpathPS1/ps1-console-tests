/*
 * gpu/gpu-tq-pair1 - A TEXTURED QUAD QUEUED BEHIND ANOTHER POLYGON, FROM LOCKED STARTS (the GPU session, 2026-12-01).
 *
 * WHY. Over 105 discs (experiments/gpureach/polyshape.js) textured quads are 36.5% of the GPU's busy time and 26.4% is a textured
 * quad whose words arrive while a textured polygon still draws, 16-64 rows, in 512x240 and 320x240. Nothing measured has that
 * case: the game replays (hwtests/gpu-replay) time their quad on an IDLE GPU in the blanking; hwtests/gpu-dmastream has textured
 * triangles only, in the blanking, unlocked; every row-level test (gpu-tex-fill*, -join1, -walk1) draws one polygon with the
 * display a line tall. The causes this test is built to part: a fixed cost a quad, a cost a row / a fetch, how much of the set-up
 * runs under the polygon before, what the polygon before leaves in the texel cache and the CLUT, and the display's fetches.
 *
 * WHAT IT DOES. gpu-rect-mix6's lock, probe and search. After GP0(01h) (and, in the rows marked warm, an untimed twin of T): the
 * polygon before, P - its words a load apart, from a locked start, the GPU idle - G turns of a 3-cycle loop (G chosen so T's
 * words arrive after P's have left the FIFO and while P draws), then the timed quad T, 2Ch, its nine words back to back from
 * registers, D cycles, one GPUSTAT read: the first D behind T's LAST word with bit 26 set, at NJ start points STEP cycles apart
 * across a line. P is: none; "same" (T's own texels, CLUT and page: 32 x 48 from u 0 v 0); "texl" (the page and CLUT, other
 * texels: u 128 v 128); "clut" (as texl, another CLUT); "page" (the page above: Y 0, T's at Y 256); "flat" (28h, 64 x 96).
 * "+G" rows: the same pair, T's words 192 cycles later. "dma" rows: the pair as a DMA2 linked list of two packets, D from the
 * CHCR store. "P alone" rows time P itself; those and T alone also search bit 28 at four starts (the b28 lines).
 * "cal": Timer 0 read in place of the D loop at start 500 - where T's last word went - so the CPU sides are seen to agree first.
 * The display on, HRES wide (this build: see the first line printed) x 240; GP1(04h) = 2 as games leave it; shown rows ~37 lines
 * after VBlank's IRQ, blank rows ~9. Texels: 4-bit 1111h, 8-bit 0101h, 15-bit 1234h - every texel drawn, opaque.
 *
 * READ IT LIKE THIS. With the cal rows alike, a row's D is comparable machine to machine. T's own cost behind P is (cal + D of
 * the pair) less (cal + D of P alone). HELD BACK (named before any console run; not used to choose a model): the rows marked "hb".
 * No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-tq-pair1.exe --emu --lock=0 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
/* the lock wraps at the line in CPU cycles: 2,153 on the NTSC crystal, 2,172 on the SCPH-7502's in this (NTSC) video mode. HRES: GP1(08h)'s 1 = 320, 2 = 512. */
#ifndef LOCK_LINE_S
#define LOCK_LINE_S "2153"
#endif
#ifndef HRES
#define HRES 1
#endif
#ifndef TEST_NAME
#define TEST_NAME "gpu/gpu-tq-pair1"
#endif
#define T0_COUNT 0x1F801100u
#define T0_MODE  0x1F801104u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define D2_MADR 0x1F8010A0u
#define D2_BCR  0x1F8010A4u
#define D2_CHCR 0x1F8010A8u
#define DPCR    0x1F8010F0u

/* PACK (hwtests/gpu-tq-pair2*, 2026-12-02): pair1's exe is 36 KB against the 4 KB instruction cache, and its cal and probe functions
 * shared cache lines with waitReady / prime - P's stores came 11 and 16 cycles apart in the P-alone rows, lines refilling inside the
 * timed sequence (STATUS "gpu-tq-pair1's cal rows"). The twelve timed functions come to 4 KB by themselves, so with PACK:
 *   - each timed function (TIMEDF) starts on a 4 KB boundary - cache position 000h, under 200h long;
 *   - everything else that runs from a row's warm-up call to its last read (TIMED: prime / sync / waitReady / now, the search, the
 *     dispatch and the row loop) is one section that starts 200h past a 4 KB boundary and ends before the next: positions
 *     200h-FFFh, never a timed function's;
 *   - a row's probe and cal functions do share positions, so each is called (and thrown away) before it is used: the cal once
 *     before its three reads, the probe twice after them;
 *   - the I/O accesses are inline (libcommon's read32 / write32 are calls to code outside all this).
 * The layout is checked on the built ELF (nm), and the program prints the helpers' start and the timed functions' positions. */
#ifdef PACK
__asm__(".section .text.timed,\"ax\",@progbits\n.balign 4096\n.space 0x200\n.globl tq_timed_start\ntq_timed_start:\n.text\n");
extern "C" { extern const char tq_timed_start[]; }
#define TIMED __attribute__((section(".text.timed"), noinline))
#define TIMEDF __attribute__((section(".text.tq"), noinline, aligned(4096)))
#define read32(a) (*(volatile uint32_t*)(a))
#define read16(a) (*(volatile uint16_t*)(a))
#define write32(a, v) (*(volatile uint32_t*)(a) = (v))
#define write16(a, v) (*(volatile uint16_t*)(a) = (v))
#else
#define TIMED
#define TIMEDF
#endif
static uint32_t clk; static uint16_t lastT;
static TIMED uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static TIMED void waitReady() { const uint32_t t0 = now(); while ((read32(GP1) & 0x14000000u) != 0x14000000u && now() - t0 < 4000000u) {} }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }

/* THE LOCK (gpu-rect-mix6's): Timer 0 read once; d = phase - count, a line more if negative; then d cycles to the cycle. */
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
/* P's words from memory, a load apart (two registers in turn: a load's value is not there for the next instruction) */
#define PW(r, o) "lw " r ", " #o "(%[p])\n"
#define PS(r) "sw " r ", 0x1810($t0)\n"
#define P_NONE ""
#define P_FIVE PW("$t7", 0) PW("$t8", 4) PS("$t7") PW("$t7", 8) PS("$t8") PW("$t8", 12) PS("$t7") PW("$t7", 16) PS("$t8") PS("$t7")
#define P_NINE PW("$t7", 0) PW("$t8", 4) PS("$t7") PW("$t7", 8) PS("$t8") PW("$t8", 12) PS("$t7") PW("$t7", 16) PS("$t8") PW("$t8", 20) PS("$t7") \
               PW("$t7", 24) PS("$t8") PW("$t8", 28) PS("$t7") PW("$t7", 32) PS("$t8") PS("$t7")
/* the DMA2 list's start: CHCR */
#define P_DMA  "lui $t7, 0x0100\n" "ori $t7, $t7, 0x0401\n" "sw $t7, 0x10A8($t0)\n"
#define GLOOP  "beqz %[g], 8f\n" "nop\n" "9:\n" "addiu %[g], %[g], -1\n" "bnez %[g], 9b\n" "nop\n" "8:\n"
#define T_NONE ""
#define T_NINE "sw %[w0], 0x1810($t0)\n" "sw %[w1], 0x1810($t0)\n" "sw %[w2], 0x1810($t0)\n" "sw %[w3], 0x1810($t0)\n" "sw %[w4], 0x1810($t0)\n" \
               "sw %[w5], 0x1810($t0)\n" "sw %[w6], 0x1810($t0)\n" "sw %[w7], 0x1810($t0)\n" "sw %[w8], 0x1810($t0)\n"
#define END_D  "beqz %[n], 3f\n" "nop\n" "4:\n" "addiu %[n], %[n], -1\n" "bnez %[n], 4b\n" "nop\n" "3:\n" "jr $t1\n" "nop\n" "nop\n" "nop\n" "nop\n" "2:\n" "lw %[st], 0x1814($t0)\n" "nop\n"
#define END_C  "lhu %[st], 0x1100($t0)\n" "nop\n" "2:\n"
#define DEFPROBE(name, PST, TST, END) \
static TIMEDF uint32_t name(const uint32_t* p, const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k, uint32_t g) { \
    uint32_t st; \
    __asm__ volatile( \
        ".set noreorder\n" "la $t1, 2f\n" "sll $t2, %[k], 2\n" "subu $t1, $t1, $t2\n" \
        LOCK PST GLOOP TST END \
        ".set reorder\n" \
        : [st] "=&r"(st), [n] "+r"(n), [g] "+r"(g) \
        : [p] "r"(p), [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]), [w5] "r"(w[5]), [w6] "r"(w[6]), [w7] "r"(w[7]), [w8] "r"(w[8]), [k] "r"(k), [phi] "r"(phi) \
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "memory"); \
    return st; \
}
DEFPROBE(prT,   P_NONE, T_NINE, END_D) DEFPROBE(caT,   P_NONE, T_NINE, END_C)
DEFPROBE(pr9T,  P_NINE, T_NINE, END_D) DEFPROBE(ca9T,  P_NINE, T_NINE, END_C)
DEFPROBE(pr5T,  P_FIVE, T_NINE, END_D) DEFPROBE(ca5T,  P_FIVE, T_NINE, END_C)
DEFPROBE(pr9,   P_NINE, T_NONE, END_D) DEFPROBE(ca9,   P_NINE, T_NONE, END_C)
DEFPROBE(pr5,   P_FIVE, T_NONE, END_D) DEFPROBE(ca5,   P_FIVE, T_NONE, END_C)
DEFPROBE(prDma, P_DMA,  T_NONE, END_D) DEFPROBE(caDma, P_DMA,  T_NONE, END_C)
static TIMED uint32_t lockRead(uint32_t phi) {
    uint32_t c;
    __asm__ volatile(LOCK "lhu %[c], 0x1100($t0)\n" "nop\n" ".set reorder\n" : [c] "=&r"(c) : [phi] "r"(phi) : "t0", "t3", "t4", "t5", "t6", "memory");
    return c;
}

/* texture pages: 4-bit at X 512, 8-bit at X 640, 15-bit at X 768; Y 256, "the page above" Y 0. CLUTs at (0, 480 + row). */
static uint32_t tpageOf(int depth, int above) { return (8u + 2u * (uint32_t)depth) | (above ? 0u : (1u << 4)) | ((uint32_t)depth << 7); }
static uint32_t clutOf(int row) { return (uint32_t)(480 + row) << 6; }
/* a 2Ch quad's nine words: W x H at (x, y), its lower edge sh pixels right; texels from (u, v), du a pixel in sixteenths-free form: uw texels across */
static void tq(uint32_t* d, int depth, int x, int y, int w, int h, int sh, int u, int v, int uw, int above, int clutRow) {
    const uint32_t cl = clutOf(clutRow + (depth == 1 ? 1 : 0)) << 16, tp = tpageOf(depth, above) << 16;
    d[0] = 0x2C808080u;
    d[1] = xy(x, y);          d[2] = cl | ((uint32_t)v << 8) | (uint32_t)u;
    d[3] = xy(x + w, y);      d[4] = tp | ((uint32_t)v << 8) | (uint32_t)(u + uw);
    d[5] = xy(x + sh, y + h); d[6] = ((uint32_t)(v + h) << 8) | (uint32_t)u;
    d[7] = xy(x + sh + w, y + h); d[8] = ((uint32_t)(v + h) << 8) | (uint32_t)(u + uw);
}
static void fq(uint32_t* d, int x, int y, int w, int h) {
    d[0] = 0x28808080u; d[1] = xy(x, y); d[2] = xy(x + w, y); d[3] = xy(x, y + h); d[4] = xy(x + w, y + h);
}

/* P kinds */
enum { PN = 0, PSAME, PTEXL, PCLUT, PPAGE, PFLAT, PALONE, PALONEF };
static const char* const PNAME[8] = { "none", "same", "texl", "clut", "page", "flat", "P alone", "P alone" };
/* G: turns of the 3-cycle loop between P's last word and T's first - T's words arrive after P's have left the FIFO (its second
 * triangle drawing: bit 28 back, this emulator's v0.377.393 as the SCPH-5501 + 150 cycles) and while P still draws. */
#ifndef GAP4
#define GAP4 603
#define GAP8 836
#define GAP15 1071
#define GAPF 677
#endif
struct Shape { char name[48]; uint8_t pk, blank, dma, warm, hb, both; uint16_t gap; uint32_t p[9], t[9], pre[9]; };
#ifdef WIN
#define MAXS 8
#elif defined(ONE)
#define MAXS 72
#else
#define MAXS 64
#endif
#ifndef NJ
#define NJ 36
#define STEP 60u
#endif
static Shape S[MAXS];
static int NS = 0;
static const char* DN(int depth) { return depth == 2 ? "15" : depth ? " 8" : " 4"; }
/* T: depth, W x H, shear, uw (texels across; W = 1:1); behind P of kind pk */
static void row(int depth, int w, int h, int sh, int uw, int pk, int blank, int extraG = 0, int warm = 0, int dma = 0, int hb = 0) {
    if (NS >= MAXS) return;
    Shape& s = S[NS++]; s.pk = (uint8_t)pk; s.blank = (uint8_t)blank; s.dma = (uint8_t)dma; s.warm = (uint8_t)warm; s.hb = (uint8_t)hb;
    const int g0 = pk == PN ? 0 : pk == PFLAT ? GAPF : depth == 2 ? GAP15 : depth ? GAP8 : GAP4;
    s.gap = (uint16_t)(dma ? 0 : g0 + extraG);
    s.both = (uint8_t)(pk == PN);
    tq(s.t, depth, 192, 128, w, h, sh, 0, 0, uw, 0, 0);
    tq(s.pre, depth, 192, 16, w, h, sh, 0, 0, uw, 0, 0);
    if (pk == PFLAT) fq(s.p, 16, 16, 64, 96);
    else if (pk != PN) tq(s.p, depth, 16, 16, 32, 48, 0, pk == PSAME ? 0 : 128, pk == PSAME ? 0 : 128, 32, pk == PPAGE, pk == PCLUT ? 2 : 0);
    sprintf(s.name, "T%s %2dx%-2d%s%s %s%s%s%s %s%s", DN(depth), w, h, sh ? " sh" : "", uw != w ? " min" : "", PNAME[pk], extraG ? " +G" : "", warm ? " warm" : "", dma ? " dma" : "",
        blank ? "blank" : "shown", hb ? " hb" : "");
}
static void palone(int depth, int blank) {      /* P itself, timed: the textured 32 x 32 at each depth (u 128 v 128), and the flat 64 x 32 */
    if (NS >= MAXS) return;
    Shape& s = S[NS++]; s.pk = (uint8_t)(depth < 0 ? PALONEF : PALONE); s.blank = (uint8_t)blank; s.dma = 0; s.warm = 0; s.hb = 0; s.gap = 0; s.both = 1;
    if (depth < 0) fq(s.p, 16, 16, 64, 96); else tq(s.p, depth, 16, 16, 32, 48, 0, 128, 128, 32, 0, 0);
    for (int i = 0; i < 9; i++) s.t[i] = s.pre[i] = 0;
    sprintf(s.name, "P alone %s %s", depth < 0 ? "flat 64x96" : depth == 2 ? "15 32x48" : depth ? " 8 32x48" : " 4 32x48", blank ? "blank" : "shown");
}
#ifdef ONE
/* ONE (hwtests/gpu-tex-one1, 2026-12-02): ONE textured quad after GP0(01h), a factor at a time from the base 4-bit 32 x 16 - rows,
 * width, depth, minified, warm (its twin drawn first), and its words a load apart instead of back to back ("spaced": pair1's
 * P-alone form). No pair, no gap. The rows marked hb are held back for the model that comes after. */
static void spaced(int depth, int w, int h, int blank) {
    if (NS >= MAXS) return;
    Shape& s = S[NS++]; s.pk = (uint8_t)PALONE; s.blank = (uint8_t)blank; s.dma = 0; s.warm = 0; s.hb = 0; s.gap = 0; s.both = 1;
    tq(s.p, depth, 16, 16, w, h, 0, 128, 128, w, 0, 0);
    for (int i = 0; i < 9; i++) s.t[i] = s.pre[i] = 0;
    sprintf(s.name, "S%s %2dx%-2d spaced %s", DN(depth), w, h, blank ? "blank" : "shown");
}
static void after(int depth, int w, int h, int kind, int blank) {
    row(depth, w, h, 0, w, PN, blank, 0, 1);
    Shape& s = S[NS - 1];
    tq(s.pre, depth, 192, 16, w, h, 0, 0, 0, w, kind == 1, kind == 2 ? 2 : 0);
    sprintf(s.name, "T%s %2dx%-2d none %s %s", DN(depth), w, h, kind == 1 ? "pg" : "cl", blank ? "blank" : "shown");
}
#ifdef WIN
/* WIN (hwtests/gpu-tex-win1, 2026-12-02): THE SMALLEST QUADS, STARTED EVERY 2 CYCLES ACROSS THE WHOLE LINE (NJ 1077, STEP 2), on shown
 * lines - where in the line a single texel fetch is held by the display and where it runs on:
 *   one fetch, the CLUT already in (4-bit 8 x 1 behind its twin from another page); no fetch at all (the same quad warm: the
 *   control); one fetch and no CLUT (15-bit 4 x 1 behind its twin from another page); the CLUT's load and a fetch (the 4-bit
 *   8 x 1 after GP0(01h)). No row is held back: it is a map, and the rule written from it is judged on gpu-tex-shown1's hb rows. */
#ifdef WIN7
/* WIN7 (hwtests/gpu-flat-win2, 2026-12-03; PATH-TO-ACCURATE #3): gpu-flat-win1's flat polygons IN THE VERTICAL BLANKING - no fetch, the line
 * hold alone: the drawing's own time (the quiet value) and the hold's staircase. The three ~1,024-pixel shapes (tri 128 x 16, quads 64 x 16 and
 * 128 x 8) and two short ones (tri 32 x 16, 16 x 32). */
static void fw(uint32_t* d, int x, int y, int w, int h, int quad) {
    int k = 0;
    for (int i = 0; i < (quad ? 4 : 5); i++) d[k++] = 0;
    d[k++] = quad ? 0x28808080u : 0x20808080u;
    d[k++] = xy(x, y); d[k++] = xy(x + w, y); d[k++] = xy(x, y + h);
    if (quad) d[k++] = xy(x + w, y + h);
}
static void frow(int w, int h, int quad) {
    row(0, w, h, 0, w, PN, 1, 0, 1);
    Shape& s = S[NS - 1];
    fw(s.t, 192, 128, w, h, quad); fw(s.pre, 192, 16, w, h, quad);
    sprintf(s.name, "F %s %3dx%-2d blank", quad ? "quad" : "tri ", w, h);
}
static void defs() {
    frow(128, 16, 0); frow(64, 16, 1); frow(128, 8, 1); frow(32, 16, 0); frow(16, 32, 0);
}
#elif defined(WIN6)
/* WIN6 (hwtests/gpu-flat-win1, 2026-12-03; PATH-TO-ACCURATE #3): FLAT OPAQUE POLYGONS AT 2-CYCLE STARTS - no texel, no fill: what the display
 * costs a polygon that only writes. Triangles (20h, five GP0 NOP words first) 32 x 16, 64 x 16, 128 x 16 and 16 x 32, the right angle at the
 * top left; quads (28h, four NOP words first) 32 x 16, 64 x 16, 128 x 8. Each behind its twin, as win5's. */
static void fw(uint32_t* d, int x, int y, int w, int h, int quad) {
    int k = 0;
    for (int i = 0; i < (quad ? 4 : 5); i++) d[k++] = 0;
    d[k++] = quad ? 0x28808080u : 0x20808080u;
    d[k++] = xy(x, y); d[k++] = xy(x + w, y); d[k++] = xy(x, y + h);
    if (quad) d[k++] = xy(x + w, y + h);
}
static void frow(int w, int h, int quad) {
    row(0, w, h, 0, w, PN, 0, 0, 1);
    Shape& s = S[NS - 1];
    fw(s.t, 192, 128, w, h, quad); fw(s.pre, 192, 16, w, h, quad);
    sprintf(s.name, "F %s %3dx%-2d shown", quad ? "quad" : "tri ", w, h);
}
static void defs() {
    frow(32, 16, 0); frow(64, 16, 0); frow(128, 16, 0); frow(16, 32, 0);
    frow(32, 16, 1); frow(64, 16, 1); frow(128, 8, 1);
}
#elif defined(WIN5)
/* WIN5 (hwtests/gpu-tex-win5): SINGLE WARM TEXTURED TRIANGLES (24h; two GP0 NOP words first, so the nine-word probe carries its seven):
 * a quad is two triangles with a wait between them, which hides the rows of the first half; a triangle's rows lie one after
 * another to its end. 32 x 16, 8 x 8, 64 x 8 and 16 x 32, the right angle at the top left, each behind its twin (every texel
 * cached). */
static void tw(uint32_t* d, int x, int y, int w, int h) {
    d[0] = 0; d[1] = 0; d[2] = 0x24808080u;
    d[3] = xy(x, y);     d[4] = (clutOf(0) << 16);
    d[5] = xy(x + w, y); d[6] = (tpageOf(0, 0) << 16) | (uint32_t)w;
    d[7] = xy(x, y + h); d[8] = ((uint32_t)h << 8);
}
static void trow(int w, int h) {
    row(0, w, h, 0, w, PN, 0, 0, 1);
    Shape& s = S[NS - 1];
    tw(s.t, 192, 128, w, h); tw(s.pre, 192, 16, w, h);
    sprintf(s.name, "R 4 %2dx%-2d tri warm shown", w, h);
}
static void defs() {
    trow(32, 16);
    trow(8, 8);
    trow(64, 8);
    trow(16, 32);
}
#elif defined(WIN4)
/* WIN4 (hwtests/gpu-tex-win4): WHEN DOES A CACHED DRAW START TO PAY THE DISPLAY? win1's one-row quad pays nothing at any start,
 * win2's 32 x 16 a whole window where one meets its end. Four warm 4-bit quads between them: 8 x 2, 8 x 8, 32 x 2, 32 x 6. */
static void defs() {
    row(0, 8, 2, 0, 8, PN, 0, 0, 1);
    row(0, 8, 8, 0, 8, PN, 0, 0, 1);
    row(0, 32, 2, 0, 32, PN, 0, 0, 1);
    row(0, 32, 6, 0, 32, PN, 0, 0, 1);
}
#elif defined(WIN3)
/* WIN3 (hwtests/gpu-tex-win3): the map for an 8-BIT CLUT's load - the 8-bit 8 x 1 after GP0(01h), and the 4-bit one beside it
 * (win1's own row) for the place. C1 held an 8-bit load a start late on gpu-tex-shown1 and C2 (sixteen reads) far too often. */
static void defs() {
    row(1, 8, 1, 0, 8, PN, 0);
    row(0, 8, 1, 0, 8, PN, 0);
}
#elif defined(WIN2)
/* WIN2 (hwtests/gpu-tex-win2): the same map for LONGER draws, the CLUT already in on every row (win1: the display holds the CLUT's
 * load and not a one-row quad) - a warm 4-bit 32 x 16 (writes only), the same behind its twin from another page (fills), a warm
 * 4-bit 128 x 4 (wide rows, writes only), a 15-bit 32 x 16 behind another page (a fill every four pixels). */
static void defs() {
    row(0, 32, 16, 0, 32, PN, 0, 0, 1);
    after(0, 32, 16, 1, 0);
    row(0, 128, 4, 0, 128, PN, 0, 0, 1);
    after(2, 32, 16, 1, 0);
}
#else
static void defs() {
    after(0, 8, 1, 1, 0);
    row(0, 8, 1, 0, 8, PN, 0, 0, 1);
    after(2, 4, 1, 1, 0);
    row(0, 8, 1, 0, 8, PN, 0);
}
#endif
#elif defined(SHOWN)
/* SHOWN (hwtests/gpu-tex-shown1, 2026-12-02): single quads ON SHOWN LINES ONLY, their shapes drawn from a fixed seed - 40 textured
 * (4 / 8 / 15 bits; 8 .. 128 wide; 1 .. 64 rows; cold after GP0(01h), warm, or behind its twin from another page; one in five
 * minified) and 16 flat (8 .. 160 wide, 1 .. 96 rows, their words a load apart). The same seed marks about half of them hb: the
 * check rows, split here in the source before any console value exists. */
/* SHOWN2 (hwtests/gpu-tex-shown2, 2026-12-02): another seed, and ONLY palettised quads after GP0(01h) - the rows a rule for the CLUT's
 * load can move (C2) - 32 of them, 4 and 8 bits, about half marked hb by the seed; no flat rows. */
/* SHOWN4 (hwtests/gpu-tex-shown4, 2026-12-03): SHOWN3 from a fourth seed - fresh rows for tq8models.js W7. */
#ifdef SHOWN4
#define SH_SEED 0x5EED0C04u
#define SH_NT 40
#define SH_NF 40
#elif defined(SHOWN3)
#define SH_SEED 0x5EED0C03u
#define SH_NT 40
#define SH_NF 40
#elif defined(SHOWN2)
#define SH_SEED 0x5EED0C02u
#define SH_NT 32
#define SH_NF 32
#else
#define SH_SEED 0x2C0DE5EDu
#define SH_NT 40
#define SH_NF 56
#endif
static uint32_t sd = SH_SEED;
static uint32_t rnd() { sd = sd * 1664525u + 1013904223u; return sd >> 8; }
static int dup() { for (int i = 0; i < NS - 1; i++) { const char* a = S[i].name; const char* b = S[NS - 1].name; int j = 0; while (a[j] && a[j] == b[j]) j++; if (!a[j] && !b[j]) return 1; } return 0; }
static void defs() {
#ifdef SHOWN3
    /* SHOWN3 (hwtests/gpu-tex-shown3, 2026-12-03): 40 WARM 4-bit shapes on shown lines, every texel cached (behind its twin; 8-64 wide,
     * 1-32 rows, so no texel line is used twice) - about half quads, half single triangles (GP0(24h), two NOP words first) -
     * and about half marked hb by the seed. The rows the write walk (tq7models.js W5) can move. */
    while (NS < SH_NT) {
        const int w = 8 + 8 * (int)(rnd() % 8), h = 1 + (int)(rnd() % 32), tr = (int)(rnd() & 1), hb = (int)(rnd() & 1);
        row(0, w, h, 0, w, PN, 0, 0, 1, 0, 0);
        Shape& s = S[NS - 1];
        if (tr) {
            for (int z = 0; z < 2; z++) { uint32_t* d = z ? s.pre : s.t; const int x = 192, y = z ? 16 : 128;
                d[0] = 0; d[1] = 0; d[2] = 0x24808080u; d[3] = xy(x, y); d[4] = (clutOf(0) << 16); d[5] = xy(x + w, y); d[6] = (tpageOf(0, 0) << 16) | (uint32_t)w; d[7] = xy(x, y + h); d[8] = ((uint32_t)h << 8); }
            sprintf(s.name, "R 4 %2dx%-2d tri warm shown", w, h);
        }
        if (hb) { s.hb = 1; int j = 0; while (s.name[j]) j++; s.name[j] = ' '; s.name[j + 1] = 'h'; s.name[j + 2] = 'b'; s.name[j + 3] = 0; }
        if (dup()) NS--;
    }
#endif
    while (NS < SH_NT) {
#ifdef SHOWN2
        const int depth = (int)(rnd() % 2), w = 8 + 8 * (int)(rnd() % 16), h = 1 + (int)(rnd() % 64), k = 0, mn = (rnd() % 5) == 0, hb = (int)(rnd() & 1);
#else
        const int depth = (int)(rnd() % 3), w = 8 + 8 * (int)(rnd() % 16), h = 1 + (int)(rnd() % 64), k = (int)(rnd() % 10), mn = (rnd() % 5) == 0, hb = (int)(rnd() & 1);
#endif
        if (k < 5) row(depth, w, h, 0, mn ? 2 * w : w, PN, 0, 0, 0, 0, 0);
        else if (k < 7) row(depth, w, h, 0, mn ? 2 * w : w, PN, 0, 0, 1, 0, 0);
        else after(depth, w, h, 1, 0);
        Shape& s = S[NS - 1];
        if (hb) { s.hb = 1; int j = 0; while (s.name[j]) j++; s.name[j] = ' '; s.name[j + 1] = 'h'; s.name[j + 2] = 'b'; s.name[j + 3] = 0; }
        if (dup()) NS--;
    }
    while (NS < SH_NF) {
        const int w = 8 + 8 * (int)(rnd() % 20), h = 1 + (int)(rnd() % 96), hb = (int)(rnd() & 1);
        Shape& s = S[NS++]; s.pk = (uint8_t)PALONEF; s.blank = 0; s.dma = 0; s.warm = 0; s.hb = (uint8_t)hb; s.gap = 0; s.both = 1;
        fq(s.p, 16, 16, w, h);
        for (int i = 0; i < 9; i++) s.t[i] = s.pre[i] = 0;
        sprintf(s.name, "F %3dx%-2d flat shown%s", w, h, hb ? " hb" : "");
        if (dup()) NS--;
    }
}
#else
static void defs() {
    for (int b = 1; b >= 0; b--) {
        /* rows: one, and the first few */
        row(0, 32, 1, 0, 32, PN, b); row(0, 32, 2, 0, 32, PN, b); row(0, 32, 3, 0, 32, PN, b); row(0, 32, 4, 0, 32, PN, b);
        row(0, 32, 8, 0, 32, PN, b); row(0, 32, 16, 0, 32, PN, b); row(0, 32, 32, 0, 32, PN, b); row(0, 32, 64, 0, 32, PN, b);
        /* width */
        row(0, 8, 16, 0, 8, PN, b); row(0, 16, 16, 0, 16, PN, b); row(0, 64, 16, 0, 64, PN, b); row(0, 128, 16, 0, 128, PN, b);
        /* depth */
        row(1, 32, 16, 0, 32, PN, b); row(2, 32, 16, 0, 32, PN, b); row(1, 32, 64, 0, 32, PN, b); row(2, 32, 64, 0, 32, PN, b);
        /* minified: a texel every two pixels' worth */
        row(0, 32, 16, 0, 64, PN, b); row(2, 32, 16, 0, 64, PN, b);
        /* warm: the same quad drawn first, above */
        row(0, 32, 16, 0, 32, PN, b, 0, 1); row(2, 32, 16, 0, 32, PN, b, 0, 1); row(0, 32, 64, 0, 32, PN, b, 0, 1);
        /* behind a quad from ANOTHER PAGE (pg: the page above, the same CLUT) or with ANOTHER CLUT (cl: the same page), no GP0(01h)
         * between: where the games are (experiments/gpureach/polycold.js: a textured polygon whose page differs from the one
         * before is 27% of them and 21% of GPU busy time; first after GP0(01h) 0.3% and 0.5%) */
        after(0, 32, 16, 1, b); after(0, 32, 16, 2, b); after(2, 32, 16, 1, b); after(0, 32, 64, 1, b);
        /* the words a load apart */
        spaced(0, 32, 16, b); spaced(0, 32, 48, b); spaced(2, 32, 48, b);
        /* the flat quad, for the CPU side */
        palone(-1, b);
        /* held back */
        row(1, 48, 24, 0, 48, PN, b, 0, 0, 0, 1); row(2, 16, 48, 0, 16, PN, b, 0, 0, 0, 1); row(0, 24, 40, 6, 24, PN, b, 0, 0, 0, 1); row(1, 40, 12, 0, 80, PN, b, 0, 1, 0, 1);
    }
}
#endif
#else
static void defs() {
    for (int b = 1; b >= 0; b--) {
        /* A: the polygon before, T = 4-bit 32 x 16 */
        row(0, 32, 16, 0, 32, PN, b); row(0, 32, 16, 0, 32, PN, b, 0, 1);
        row(0, 32, 16, 0, 32, PSAME, b); row(0, 32, 16, 0, 32, PTEXL, b); row(0, 32, 16, 0, 32, PCLUT, b); row(0, 32, 16, 0, 32, PPAGE, b); row(0, 32, 16, 0, 32, PFLAT, b);
        row(0, 32, 16, 0, 32, PTEXL, b, 64);
        /* B: rows, behind texl */
        row(0, 32, 1, 0, 32, PTEXL, b); row(0, 32, 2, 0, 32, PTEXL, b); row(0, 32, 3, 0, 32, PTEXL, b); row(0, 32, 4, 0, 32, PTEXL, b); row(0, 32, 64, 0, 32, PTEXL, b);
        /* C: width, depth, slope, minified - behind texl */
        row(0, 64, 16, 0, 64, PTEXL, b); row(1, 32, 16, 0, 32, PTEXL, b); row(2, 32, 16, 0, 32, PTEXL, b); row(2, 64, 32, 0, 64, PTEXL, b);
        row(0, 32, 16, 8, 32, PTEXL, b); row(0, 32, 16, 0, 64, PTEXL, b); row(2, 32, 16, 0, 64, PTEXL, b);   /* the last: a fill every two pixels */
        /* D: held back */
        row(1, 48, 24, 0, 48, PSAME, b, 0, 0, 0, 1); row(0, 24, 40, 6, 24, PFLAT, b, 0, 0, 0, 1); row(2, 16, 48, 0, 16, PPAGE, b, 0, 0, 0, 1); row(1, 40, 12, 0, 80, PTEXL, b, 0, 0, 0, 1);
        /* E: P alone */
        palone(0, b); palone(1, b); palone(2, b); palone(-1, b);
        /* F: the pair by a DMA2 linked list */
        row(0, 32, 16, 0, 32, PSAME, b, 0, 0, 1); row(0, 32, 16, 0, 32, PTEXL, b, 0, 0, 1);
    }
}
#endif
/* the DMA2 list of a dma row: two packets of nine words */
static uint32_t LIST[20];
static TIMED void listOf(const Shape& s) {
    LIST[0] = 0x09000000u | ((uint32_t)&LIST[10] & 0x00FFFFFFu); for (int i = 0; i < 9; i++) LIST[1 + i] = s.p[i];
    LIST[10] = 0x09FFFFFFu; for (int i = 0; i < 9; i++) LIST[11 + i] = s.t[i];
}
static TIMED uint32_t probe(const Shape& s, uint32_t phi, uint32_t n, uint32_t k) {
    if (s.dma) return prDma(s.p, s.t, phi, n, k, 0);
    switch (s.pk) {
        case PN: return prT(s.p, s.t, phi, n, k, 0);
        case PFLAT: return pr5T(s.p, s.t, phi, n, k, s.gap);
        case PALONE: return pr9(s.p, s.t, phi, n, k, 0);
        case PALONEF: return pr5(s.p, s.t, phi, n, k, 0);
        default: return pr9T(s.p, s.t, phi, n, k, s.gap);
    }
}
static TIMED uint32_t cal(const Shape& s) {
    if (s.dma) return caDma(s.p, s.t, 500, 0, 0, 0);          /* at start 500: start 0 sits on the lock's wrap */
    switch (s.pk) {
        case PN: return caT(s.p, s.t, 500, 0, 0, 0);
        case PFLAT: return ca5T(s.p, s.t, 500, 0, 0, s.gap);
        case PALONE: return ca9(s.p, s.t, 500, 0, 0, 0);
        case PALONEF: return ca5(s.p, s.t, 500, 0, 0, 0);
        default: return ca9T(s.p, s.t, 500, 0, 0, s.gap);
    }
}
/* before a probe: GP0(01h) - the texel cache and the CLUT empty - then, warm rows, T's twin above it, done before the probe */
static TIMED void prime(const Shape& s) {
    waitReady();
    write32(GP0, 0x01000000u);
    waitReady();
    if (s.warm) { for (int i = 0; i < 9; i++) write32(GP0, s.pre[i]); waitReady(); }
    if (s.dma) { write32(D2_MADR, (uint32_t)&LIST[0] & 0x00FFFFFFu); write32(D2_BCR, 0); }
}
static TIMED void sync(int blank) {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); const uint32_t w = blank ? 20000u : 80000u; while (now() - t0 < w) {} }
}
static const uint32_t MAXD = 32767;
static TIMED uint32_t searchIn(const Shape& s, uint32_t phi, uint32_t lo, uint32_t hi, uint32_t mask) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2, n = mid / 3, k = mid - 3 * n;
        prime(s);
        sync(s.blank);
        const uint32_t st = probe(s, phi, n, k);
        if ((st & mask) == mask) hi = mid; else lo = mid + 1;
    }
    return lo;
}
/* about the row's first value when there is one (512 cycles: 9 probes), the whole range when the answer is at that bracket's edge.
 * A dma row is searched from 48: before the list's first word is in, the GPU reads idle. */
static TIMED uint32_t search(const Shape& s, uint32_t phi, uint32_t base, uint32_t mask) {
    const uint32_t floor = s.dma ? 48 : 0;
    if (base) {
        const uint32_t lo = base > 200 + floor ? base - 200 : floor, hi = lo + 512;
        const uint32_t x = searchIn(s, phi, lo, hi, mask);
        if (x > lo && x < hi) return x;
    }
    return searchIn(s, phi, floor, MAXD + 1, mask);
}

static uint16_t rv[MAXS][NJ];
static uint16_t rb[MAXS][4];
static uint16_t cv[MAXS][3];
static uint16_t lk[6][4];
#ifdef PACK
/* the row loop inside the block too: main's own loop would sit between a warm-up call and the timed one, outside it */
static TIMED void rowRun(int i) {
    if (S[i].dma) listOf(S[i]);
    prime(S[i]); sync(S[i].blank); probe(S[i], 0, 3000, 0); waitReady(); prime(S[i]); sync(S[i].blank); probe(S[i], 0, 3000, 0); waitReady();   /* the code warm */
    cal(S[i]); waitReady();                                                                                                        /* and the cal's */
    for (int t = 0; t < 3; t++) { prime(S[i]); sync(S[i].blank); cv[i][t] = (uint16_t)cal(S[i]); waitReady(); }
    prime(S[i]); sync(S[i].blank); probe(S[i], 0, 3000, 0); waitReady(); prime(S[i]); sync(S[i].blank); probe(S[i], 0, 3000, 0); waitReady();   /* the probe's lines back */
    uint32_t base = 0;
    for (int j = 0; j < NJ; j++) { const uint32_t x = search(S[i], STEP * (uint32_t)j, base, 0x04000000u); rv[i][j] = (uint16_t)x; if (!base || x < base) base = x; }
    if (S[i].both) { base = 0; for (int j = 0; j < 4; j++) { const uint32_t x = search(S[i], STEP * (uint32_t)(j * (NJ / 4)), base, 0x10000000u); rb[i][j] = (uint16_t)x; if (!base || x < base) base = x; } }
}
static TIMED void rowsRun() { for (int i = 0; i < NS; i++) rowRun(i); }
static uint32_t tqPos() {      /* the twelve timed functions' cache positions, ORed: 0 when every one starts a 4 KB page */
    return ((uint32_t)&prT | (uint32_t)&caT | (uint32_t)&pr9T | (uint32_t)&ca9T | (uint32_t)&pr5T | (uint32_t)&ca5T | (uint32_t)&pr9 | (uint32_t)&ca9 | (uint32_t)&pr5 | (uint32_t)&ca5 | (uint32_t)&prDma | (uint32_t)&caDma) & 0xFFFu;
}
#endif
int main() {
    printf("\n" TEST_NAME "\n");
    printf("HRES %d (GP1(08h): 1 = 320, 2 = 512) x 240; the lock wraps at " LOCK_LINE_S "; G %d / %d / %d / %d turns (4, 8, 15 bits, flat).\n", HRES, GAP4, GAP8, GAP15, GAPF);
    printf("After GP0(01h): the polygon before (P), G turns of a 3-cycle loop, the quad T (2Ch) back to back, D cycles, one GPUSTAT\n");
    printf("read: the first D behind the last word with bit 26 set, at %d start points %u cycles apart - the start locked to Timer 0.\n", NJ, (unsigned)STEP);
    printf("No assertions.\n\n");
#ifdef PACK
    printf("PACK: the helpers from %08x (cache position 200h on); the twelve timed functions' positions ORed: %03xh (000h = each starts a 4 KB page).\n", (unsigned)(uint32_t)tq_timed_start, (unsigned)tqPos());
#endif
    defs();
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE);
    const uint32_t dpcr = read32(DPCR);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, dpcr | 0x00000800u);
    write32(GP1, 0x04000000u);
    write32(GP1, 0x08000000u | (uint32_t)HRES);                                 /* HRES wide, 240 lines, NTSC, 15-bit */
    write32(GP1, 0x05000000u);                                                  /* the display area from (0,0) */
    write32(GP1, 0x06000000u | ((0x260u + 320u * 8u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | (256u << 10) | 16u);
    write32(GP1, 0x03000000u);                                                  /* the display on */
    write16(T0_MODE, 0x0003);                                                   /* Timer 0: the system clock, reset by hblank */
    write32(GP0, 0xE1000400u | tpageOf(0, 0));
    write32(GP0, 0xE2000000u);
    write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u);
    write32(GP0, 0xE6000000u);
    for (int y = 0; y < 512; y += 256) {                                                                  /* the pages, both rows */
        write32(GP0, 0x02204088u); write32(GP0, xy(512, y)); write32(GP0, xy(128, 256)); waitReady();     /* 4-bit: 1111h */
        write32(GP0, 0x02004008u); write32(GP0, xy(640, y)); write32(GP0, xy(128, 256)); waitReady();     /* 8-bit: 0101h */
        write32(GP0, 0x022088A0u); write32(GP0, xy(768, y)); write32(GP0, xy(256, 256)); waitReady();     /* 15-bit: 1234h */
    }
    write32(GP0, 0x02F8F8F8u); write32(GP0, xy(0, 480)); write32(GP0, xy(256, 4));                        /* the CLUTs: 7FFFh */
    waitReady();
    write32(GP1, 0x04000002u);                                                                            /* DMA direction 2, as games leave it */
    static const uint16_t LP[6] = { 0, 500, 1001, 1502, 2003, 2136 };
    for (int p = 0; p < 6; p++) { sync(0); lockRead(LP[p]); sync(0); lockRead(LP[p]); for (int t = 0; t < 4; t++) { sync(0); lk[p][t] = (uint16_t)lockRead(LP[p]); } }
#ifdef PACK
    rowsRun();
    for (int i = 0; i < 0; i++) {
#else
    for (int i = 0; i < NS; i++) {
#endif
        if (S[i].dma) listOf(S[i]);
        prime(S[i]); sync(S[i].blank); probe(S[i], 0, 3000, 0); waitReady(); prime(S[i]); sync(S[i].blank); probe(S[i], 0, 3000, 0); waitReady();   /* the code warm */
        for (int t = 0; t < 3; t++) { prime(S[i]); sync(S[i].blank); cv[i][t] = (uint16_t)cal(S[i]); waitReady(); }
        uint32_t base = 0;
        for (int j = 0; j < NJ; j++) { const uint32_t x = search(S[i], STEP * (uint32_t)j, base, 0x04000000u); rv[i][j] = (uint16_t)x; if (!base || x < base) base = x; }
        if (S[i].both) { base = 0; for (int j = 0; j < 4; j++) { const uint32_t x = search(S[i], STEP * (uint32_t)(j * (NJ / 4)), base, 0x10000000u); rb[i][j] = (uint16_t)x; if (!base || x < base) base = x; } }
    }
    waitReady();
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u | tpageOf(2, 0));
    write16(T0_MODE, m0);
    write16(T2_MODE, m2);
    write32(DPCR, dpcr);
    ExitCriticalSection();
    for (int p = 0; p < 6; p++) printf("lock %4u : %u %u %u %u\n", (unsigned)LP[p], (unsigned)lk[p][0], (unsigned)lk[p][1], (unsigned)lk[p][2], (unsigned)lk[p][3]);
    for (int i = 0; i < NS; i++) printf("cal %-36s : %u %u %u\n", S[i].name, (unsigned)cv[i][0], (unsigned)cv[i][1], (unsigned)cv[i][2]);
    for (int i = 0; i < NS; i++) if (S[i].both) printf("b28 %-36s : %u %u %u %u\n", S[i].name, (unsigned)rb[i][0], (unsigned)rb[i][1], (unsigned)rb[i][2], (unsigned)rb[i][3]);
    printf("row                                      D at each start\n");
    for (int i = 0; i < NS; i++) {
        printf("%-40s :", S[i].name);
        for (int j = 0; j < NJ; j++) printf(" %u", (unsigned)rv[i][j]);
        printf("\n");
    }
    printf("\n" TEST_NAME ": Done.\n");
    for (;;) VSync(0);
}
