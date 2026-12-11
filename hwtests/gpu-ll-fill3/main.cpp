/*
 * gpu/gpu-ll-fill3 - FILLS IN A GPU LINKED LIST, THIRD PART: HOW FAR THE FILL COMMAND STAGE RUNS AHEAD OF THE DRAWING (the GPU
 * session, 2026-12-10).
 *
 * WHY THIS THIRD PART. gpu-ll-fill2 on the SCPH-7001 and 9001 (STATUS "gpu-ll-fill2 on the SCPH-7001 and 9001"): a list's next node
 * goes when the last queued fill enters a command stage that costs each fill 15 + H (2 + W / 16) - four triples of five fit within 1 -
 * except [16x16 16x16 16x1], 22 cycles later than that chain (177 against 155): a bound. The chained knob (experiments/llfill/
 * mkllf2.patch, PSX_CB_LLF=2) without it fits gpu-ll-fill2 (614.5 -> 208) and reads Console fuzzer 3's pm1p lists of big fills
 * 30-110 cycles FAST (fastest run against fastest run, 612 -> 796 summed over 30 cells). Here: L6 [A B 16x1][00] for A of 16x16,
 * 64x16, 48x10 and B of 16x4, 16x8, 16x16, 64x8, 64x16, 32x12 - when the bound binds and on what (B's start, A's end, B's rows);
 * L2 [A 16x1 00][00] for each A (its own release); L8 [A B C 16x1][00], four fills, whether the bound repeats.
 *
 * (gpu-ll-fill2's header:)
 * gpu/gpu-ll-fill2 - FILLS IN A GPU LINKED LIST, SECOND PART: WHAT THE WALK'S NEXT NODE WAITS FOR WHEN THE QUEUED FILL IS NOT 16x1,
 * AND THREE FILLS (the GPU session, 2026-12-10).
 *
 * WHY THIS SECOND PART. gpu-ll-fill1 on the SCPH-7001 and 9001 (STATUS "gpu-ll-fill1 on the SCPH-7001 and 9001"): behind a running
 * fill A with a 16x1 fill B queued, the next node went 15 + H_A (2 + W_A / 16) past the DMA's own pace, for every A. A knob built on
 * that (experiments/llfill/mkllf.patch) matched gpu-ll-fill1 and made the fuzzer's lists WORSE (pm1p, fastest run against fastest
 * run, the sum over 30 cells 612 -> 786): their queued fills are of every size, and three to a node. B never varied there. Here it
 * does: B of 16x4, 16x16, 64x1, 64x4, 48x7 behind A of 16x1, 16x16 and 64x4 (row kind L2), and three fills, in one node or three
 * (L6 / L7). The rest of this header is gpu-ll-fill1's.
 *
 * (gpu-ll-fill1's header:)
 * gpu/gpu-ll-fill1 - FILLS IN A GPU LINKED LIST: WHEN THE WALK SENDS THE NEXT NODE BEHIND A FILL, AND WHEN A DMA-FED FILL ENDS
 * (the GPU session, 2026-12-10).
 *
 * WHY. The whole-console fuzzer's pair matrix pm1p (Console fuzzer 3, SCPH-7001, core v0.377.438; C:/psx-fuzz/score/pm1p/MATRIX.md):
 * a DMA2 linked list of 2-4 nodes of GP0(02h) fills (16-64 wide, 1-16 rows) and GP0(00h) pads, display off, timed from CHCR2's store
 * to the poll that sees Busy clear, reads ~14-22 cycles longer here than on the console in the cells whose LAST node waited behind a
 * fill (one fill before it or eight alike), and +5 / -2 in the cells whose last node did not wait. Here the walk sends a node with
 * words only when the FIFO is empty (M175 / M223), a queued fill's third word leaving as it starts, 19 cycles before the fill ahead
 * ends (GPU_QUEUE_OVL.ff, hwtests/gpu-rect-mix5 / -mix6, CPU-fed); a list's first fill starts at its third word and costs gpu-rect-
 * mix3's 22 + H (5 + W / 16), CPU-fed too. Which of those a DMA-fed list does otherwise is what this asks.
 *
 * WHAT IT DOES. gpu-rect-mix5's lock (Timer 0 at the system clock, reset by hblank) and search: at the locked start one store to
 * CHCR2 (01000401h; MADR2 the list, GP1(04h) = 2), D cycles, then CHCR2 and GPUSTAT read back to back. WALK = the first D with
 * CHCR2's bit 24 clear (the walk has sent its last node); END = the first D with bit 24 clear AND GPUSTAT bits 26 and 28 set (the
 * GPU idle, its FIFO empty). 6 start points 360 cycles apart. Rows, for a fill A of 16x1, 16x4, 16x16, 48x7, 64x4, 64x16:
 *   L1  [A]                      the DMA-fed fill alone: END against C1
 *   C1  A stored by the CPU      gpu-rect-mix3's row (END only; WALK reads as nothing to walk)
 *   L2  [A, B, 00h] [00h]        B a 16x1 fill queued behind A, a pad behind B: when the walk sends the next node
 *   L3  [A, B] [00h]             the same without the pad
 *   L4  [A, 00h] [00h]           a pad alone behind A: nothing waits behind a running fill but the pad
 *   L5  [A] [B] [00h]            B in its own node (sent at once: A has left the FIFO), the third node behind B
 * In the blanking (display on, 320 x 240), and L2 / L5 at 16x16 and 48x7 again with the display OFF on lines the display would show
 * (the fuzzer's case).
 *
 * READ IT LIKE THIS. L1 - C1 at one start is what a DMA-fed start differs by (words the CPU's three stores against the walk's
 * header, burst and three words). L2 / L3 / L5's WALK less L4's is how long the next node waited for the queued B, against A's
 * END: here A's end less 19 (and its node's bus time). No assertions.
 *
 * gpu-ll-fill2's rows: L4 [A 00][00] for A of 16x1, 16x16, 64x4 (the pace); L2 [A B 00][00] for each A and B of 16x1, 16x4, 16x16,
 * 64x1, 64x4, 48x7; L6 [A B C][00] and L7 [A][B][C][00] for (A, B, C) = (16x16, 16x1, 16x1), (16x1, 16x16, 16x1),
 * (16x16, 16x16, 16x1), (16x4, 16x4, 16x4), (64x4, 16x16, 48x7). All in the blanking.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-ll-fill3.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#ifndef LOCK_LINE_S
#define LOCK_LINE_S "2153"
#define TEST_NAME "gpu/gpu-ll-fill3"
#endif
#define T0_MODE  0x1F801104u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define MADR2 0x1F8010A0u
#define BCR2  0x1F8010A4u
#define CHCR2 0x1F8010A8u
#define DPCR  0x1F8010F0u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() {
    const uint32_t t0 = now();
    while (((read32(GP1) & 0x14000000u) != 0x14000000u || (read32(CHCR2) & 0x01000000u)) && now() - t0 < 4000000u) {}
}
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }

/* THE LOCK, gpu-rect-mix5's: Timer 0 read once; d = phase - count, a line more if negative; d cycles to the cycle. Registers only. */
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
/* the tail: 3 n + k cycles, then CHCR2 and GPUSTAT back to back */
#define TAIL \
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
        "lw %[c], 0x10a8($t0)\n" \
        "lw %[st], 0x1814($t0)\n" \
        "nop\n" \
        ".set reorder\n"
/* the list started at the locked start */
static void probeL(uint32_t chcr, uint32_t phi, uint32_t n, uint32_t k, uint32_t* c, uint32_t* st) {
    uint32_t cc, ss;
    __asm__ volatile(
        ".set noreorder\n"
        "la $t1, 2f\n"
        "sll $t2, %[k], 2\n"
        "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[v], 0x10a8($t0)\n"
        TAIL
        : [c] "=&r"(cc), [st] "=&r"(ss), [n] "+r"(n) : [v] "r"(chcr), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    *c = cc; *st = ss;
}
/* the fill's three words stored by the CPU at the locked start */
static void probeC(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k, uint32_t* c, uint32_t* st) {
    uint32_t cc, ss;
    __asm__ volatile(
        ".set noreorder\n"
        "la $t1, 2f\n"
        "sll $t2, %[k], 2\n"
        "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        TAIL
        : [c] "=&r"(cc), [st] "=&r"(ss), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    *c = cc; *st = ss;
}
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

/* the list area: one row's nodes at a time */
static uint32_t LST[64] __attribute__((aligned(16)));
static uint32_t phys(const uint32_t* p) { return (uint32_t)p & 0x1FFFFCu; }

struct Row { char name[40]; uint8_t kind, mode; uint16_t aw, ah, bw, bh, cw, ch; };   /* kind 2 L2, 4 L4, 7 L6, 8 L7; mode 0 blanking */
#define MAXR 40
#define NJ 6
static Row R[MAXR];
static int NR = 0;
static void add3(int kind, int w, int h, int bw, int bh, int cw, int ch) {
    Row& r = R[NR < MAXR ? NR++ : MAXR - 1]; r.kind = (uint8_t)kind; r.mode = 0; r.aw = (uint16_t)w; r.ah = (uint16_t)h;
    r.bw = (uint16_t)bw; r.bh = (uint16_t)bh; r.cw = (uint16_t)cw; r.ch = (uint16_t)ch;
    if (kind == 4) sprintf(r.name, "L4 [A 00][00]  %2dx%-2d", w, h);
    else if (kind == 2) sprintf(r.name, "L2 [A B 00][00] %2dx%-2d %2dx%-2d", w, h, bw, bh);
    else if (kind == 9) sprintf(r.name, "L8 [A B C 16x1] %2dx%-2d %2dx%-2d %2dx%-2d", w, h, bw, bh, cw, ch);
    else sprintf(r.name, "%s %2dx%-2d %2dx%-2d %2dx%-2d", kind == 7 ? "L6 [A B C]" : "L7 [A][B][C]", w, h, bw, bh, cw, ch);
}
static void fillW(uint32_t* p, int w, int h, int y) { p[0] = 0x02000000u | 0x405060u; p[1] = xy(0, y); p[2] = ((uint32_t)h << 16) | (uint32_t)w; }
/* a node: header (count, next) and its words; returns the next free index */
static int node(int at, int count, int next) { LST[at] = ((uint32_t)count << 24) | (next < 0 ? 0xFFFFFFu : phys(&LST[next])); return at + 1 + count; }
/* builds row r's list in LST (or the CPU's words in cw) */
static void build(const Row& r, uint32_t* cw) {
    const int A = 0;
    switch (r.kind) {
    case 9: { const int n2 = node(A, 12, 13); fillW(&LST[A + 1], r.aw, r.ah, 256); fillW(&LST[A + 4], r.bw, r.bh, 280); fillW(&LST[A + 7], r.cw, r.ch, 300);
              fillW(&LST[A + 10], 16, 1, 320); node(n2, 1, -1); LST[n2 + 1] = 0; break; }
    case 7: { const int n2 = node(A, 9, 10); fillW(&LST[A + 1], r.aw, r.ah, 256); fillW(&LST[A + 4], r.bw, r.bh, 300); fillW(&LST[A + 7], r.cw, r.ch, 320); node(n2, 1, -1); LST[n2 + 1] = 0; break; }
    case 8: { const int n2 = node(A, 3, 4), n3 = node(n2, 3, 8), n4 = node(n3, 3, 12); fillW(&LST[A + 1], r.aw, r.ah, 256); fillW(&LST[n2 + 1], r.bw, r.bh, 300);
              fillW(&LST[n3 + 1], r.cw, r.ch, 320); node(n4, 1, -1); LST[n4 + 1] = 0; break; }
    case 1: node(A, 3, -1); fillW(&LST[A + 1], r.aw, r.ah, 256); break;
    case 2: { const int n2 = node(A, 7, 8); fillW(&LST[A + 1], r.aw, r.ah, 256); fillW(&LST[A + 4], r.bw, r.bh, 300); LST[A + 7] = 0; node(n2, 1, -1); LST[n2 + 1] = 0; break; }
    case 3: { const int n2 = node(A, 6, 7); fillW(&LST[A + 1], r.aw, r.ah, 256); fillW(&LST[A + 4], 16, 1, 300); node(n2, 1, -1); LST[n2 + 1] = 0; break; }
    case 4: { const int n2 = node(A, 4, 5); fillW(&LST[A + 1], r.aw, r.ah, 256); LST[A + 4] = 0; node(n2, 1, -1); LST[n2 + 1] = 0; break; }
    case 5: { const int n2 = node(A, 3, 4); fillW(&LST[A + 1], r.aw, r.ah, 256); const int n3 = node(n2, 3, 8); fillW(&LST[n2 + 1], 16, 1, 300); node(n3, 1, -1); LST[n3 + 1] = 0; break; }
    default: fillW(cw, r.aw, r.ah, 256); break;
    }
}
static void probe(const Row& r, const uint32_t* cw, uint32_t phi, uint32_t n, uint32_t k, uint32_t* c, uint32_t* st) {
    if (r.kind == 6) probeC(cw, phi, n, k, c, st);
    else { write32(MADR2, phys(LST)); write32(BCR2, 0); probeL(0x01000401u, phi, n, k, c, st); }
}
static void sync(int mode) {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); const uint32_t w = mode ? 80000u : 20000u; while (now() - t0 < w) {} }
}
/* what = 0 WALK (CHCR2 bit 24 clear), 1 END (that and GPUSTAT 26 + 28 set) */
static bool hit(int what, uint32_t c, uint32_t st) { return !(c & 0x01000000u) && (what == 0 || (st & 0x14000000u) == 0x14000000u); }
static const uint32_t MAXD = 4095;
static uint32_t searchIn(const Row& r, const uint32_t* cw, int what, uint32_t phi, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2, n = mid / 3, k = mid - 3 * n; uint32_t c, st;
        sync(r.mode);
        probe(r, cw, phi, n, k, &c, &st);
        if (hit(what, c, st)) hi = mid; else lo = mid + 1;
    }
    return lo;
}
static uint32_t search(const Row& r, const uint32_t* cw, int what, uint32_t phi, uint32_t base) {
    if (base) { const uint32_t lo = base > 100 ? base - 100 : 0, hi = lo + 256, x = searchIn(r, cw, what, phi, lo, hi); if (x > lo && x < hi) return x; }
    return searchIn(r, cw, what, phi, 0, MAXD + 1);
}
static void defs() {
    static const uint8_t SA[3][2] = { { 16, 16 }, { 64, 16 }, { 48, 10 } };
    static const uint8_t SB[6][2] = { { 16, 4 }, { 16, 8 }, { 16, 16 }, { 64, 8 }, { 64, 16 }, { 32, 12 } };
    for (int a = 0; a < 3; a++) {
        add3(2, SA[a][0], SA[a][1], 16, 1, 0, 0);
        for (int b = 0; b < 6; b++) add3(7, SA[a][0], SA[a][1], SB[b][0], SB[b][1], 16, 1);
    }
    add3(9, 16, 16, 16, 16, 16, 16); add3(9, 64, 16, 64, 16, 64, 16); add3(9, 48, 10, 48, 15, 64, 15); add3(9, 16, 4, 16, 16, 16, 4);
}

static uint16_t rv[MAXR][2][NJ];
static uint16_t lk[6][4];
int main() {
    printf("\n" TEST_NAME "\n");
    printf("A GPU linked list of fills (DMA2, GP1(04h) = 2) started by one CHCR2 store at a locked start, D cycles, CHCR2 and GPUSTAT read\n");
    printf("back to back: WALK the first D with CHCR2 bit 24 clear, END that and GPUSTAT 26 + 28 set; 6 start points 360 cycles apart\n");
    printf("(Timer 0 at the system clock, reset by hblank). Display 320 x 240; 'blank' rows ~9 lines after VBlank's IRQ, 'off' rows the\n");
    printf("display off ~37 lines after it. C1 rows: the fill's words stored by the CPU. No assertions.\n\n");
    defs();
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00000800u);                                  /* DMA2 enabled */
    write32(GP1, 0x08000000u | 1u);                                             /* 320 wide, 240 lines, NTSC, 15-bit */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 320u * 8u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | (256u << 10) | 16u);
    write32(GP1, 0x03000000u);                                                  /* the display on */
    write32(GP1, 0x04000002u);                                                  /* DMA direction CPU -> GP0 */
    write16(T0_MODE, 0x0003);
    write32(GP0, 0xE1000400u);
    write32(GP0, 0xE2000000u);
    write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u);
    write32(GP0, 0xE6000000u);
    waitReady();
    static const uint16_t LP[6] = { 0, 500, 1001, 1502, 2003, 2136 };
    for (int p = 0; p < 6; p++) { sync(0); lockRead(LP[p]); sync(0); lockRead(LP[p]); for (int t = 0; t < 4; t++) { sync(0); lk[p][t] = (uint16_t)lockRead(LP[p]); } }
    for (int i = 0; i < NR; i++) {
        uint32_t cw[3]; build(R[i], cw);
        write32(GP1, R[i].mode ? 0x03000001u : 0x03000000u);
        { uint32_t c, st; for (int t = 0; t < 2; t++) { sync(R[i].mode); probe(R[i], cw, 0, 1000, 0, &c, &st); waitReady(); } }   /* the code warm */
        for (int what = 0; what < 2; what++) {
            if (what == 0 && R[i].kind == 6) { for (int j = 0; j < NJ; j++) rv[i][0][j] = 0; continue; }
            uint32_t base = 0;
            for (int j = 0; j < NJ; j++) { const uint32_t x = search(R[i], cw, what, 360u * (uint32_t)j, base); rv[i][what][j] = (uint16_t)x; if (!base || x < base) base = x; }
        }
    }
    waitReady();
    write32(GP1, 0x03000000u);
    write16(T0_MODE, m0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int p = 0; p < 6; p++) printf("lock %4u : %u %u %u %u\n", (unsigned)LP[p], (unsigned)lk[p][0], (unsigned)lk[p][1], (unsigned)lk[p][2], (unsigned)lk[p][3]);
    printf("row                                WALK at phase 0, 360, .. 1800 | END\n");
    for (int i = 0; i < NR; i++) {
        printf("%-34s :", R[i].name);
        for (int j = 0; j < NJ; j++) printf(" %u", (unsigned)rv[i][0][j]);
        printf(" |");
        for (int j = 0; j < NJ; j++) printf(" %u", (unsigned)rv[i][1][j]);
        printf("\n");
    }
    printf("\n" TEST_NAME ": Done.\n");
    for (;;) VSync(0);
}
