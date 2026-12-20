/*
 * cpu/ram-st-rd1 - an on-die read behind a RAM store in a cold code stream, at every refresh phase (2026-12-19, the zero-reach session;
 * the owner is AngryEmpath).
 *
 * WHY. hwtests/dma-coldstart part 13 (SCPH-7001, two boots, three passes, alike): cold code streams in a line every ~9 cycles; a RAM store
 * `sh zero, 10h(s0)` at word w of the 8th line, g nops, then `lhu T2`. Its N rows (a nop for the store) are the DRAM refresh's phase
 * against the fills (the core reproduces them at refresh phase 160). Three R cells are not: the read right behind the store (w0 g0) and
 * the read at the next line's word 1 with that line's fill between store and read (w2 g2, w3 g1) read 83 / 92 / 90 where the core reads
 * at most 71 / 80 / 80 at any of 8 refresh phases. hwtests/ram-store-io (warm code) measured an I/O read behind queued RAM stores and the
 * core fits it, so a plain write wait that is the same warm and cold is already measured. Three cells cannot show a shape.
 *
 * WHAT IT DOES. A code buffer per trial, part 13's layout: lhu t7, T2 (via s1); nops to line 3; four lines of nops streaming in; the
 * store's line with the store at word w (sb / sh / sw zero, 10h(s0), or a nop: N), g nops (0-6), lhu t8, T2; jr ra; nop. s0 is target
 * A or target B (64 KB apart: another DRAM page and 64-byte block). Cold: the I-cache flushed before; warm: the trial run once first. Each
 * trial starts on SPUSTAT bit 11's turn (the SPU sample clock), then a cached delay of p x 11 loop turns (~33 cycles; p 0-7, one refresh
 * period of 256 swept), so each cell is printed at eight refresh phases; the whole set runs twice (pass 0, 1).
 *
 * READ IT LIKE THIS. Rows "Q kind tgt arm w g pass: A0 .. A7" - A = the two Timer 2 reads' distance at each p. The smallest of a row is the
 * cell without a refresh inside it; the rest show where a refresh falls. Candidates (zero-reach, experiments/zr/alu/NOTES.md 13): (a) a
 * write wait the same warm and cold, sb = sh = sw; (b) the write and the next line's fill share the DRAM - cold only, where a fill falls
 * between store and read; (c) a page miss - moves with the target. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js ram-st-rd1 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))

static uint32_t clk; static uint16_t lastT;
static inline uint32_t stamp(uint16_t t) { clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint32_t __attribute__((noinline)) now() { return stamp(read16(T2_COUNT)); }
static void __attribute__((noinline)) idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static uint16_t cnt;
static void setMode(uint16_t m) {
    cnt = (uint16_t)((cnt & ~0x30) | m); write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) { now(); }
}
static void __attribute__((noinline)) edge() {                       /* SPUSTAT bit 11's turn: the sample clock's phase */
    const uint32_t t0 = now();
    const uint16_t s0 = read16(SPU(0x1AE)) & 0x0800;
    for (;;) {
        const uint16_t s = read16(SPU(0x1AE)) & 0x0800;
        const uint32_t tb = now();
        if (s != s0) return;
        if (tb - t0 > 600000u) { printf("E timeout\n"); return; }
    }
}
static void __attribute__((noinline)) flushI() {
    __asm__ volatile("li $9, 0x44\n\tli $8, 0xA0\n\tjalr $8\n\tnop" : : : "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "$31", "memory");
}
static void __attribute__((noinline)) spin(uint32_t d) {
    if (!d) return;
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
}

static uint32_t kbuf[64] __attribute__((aligned(16)));
static uint32_t tgtA[16] __attribute__((aligned(64)));
static uint32_t padAB[16384] __attribute__((unused));
static uint32_t tgtB[16] __attribute__((aligned(64)));

static uint32_t __attribute__((noinline)) runK(uint32_t tgt) {
    uint32_t t0, a;
    __asm__ volatile("move $16, %2\n\tmove $17, %3\n\tjalr %4\n\tnop\n\tmove %0, $15\n\tmove %1, $24"
        : "=r"(t0), "=r"(a) : "r"(tgt), "r"(0x1F801000u), "r"((uint32_t)kbuf)
        : "$1", "$15", "$16", "$17", "$24", "$31", "memory");
    return (uint16_t)(a - t0);
}
static const uint32_t ST[4] = { 0u, 0xa2000010u, 0xa6000010u, 0xae000010u };   /* N (nop), sb / sh / sw zero, 10h(s0) */
static void mkK(int kind, int w, int g) {
    for (int i = 0; i < 64; i++) kbuf[i] = 0;
    kbuf[0] = 0x962f0120u;                                           /* lhu t7, T2 */
    uint32_t *p = kbuf + 12 + 4 * 4 + w;                             /* line 3 on: four lines of nops streaming in, then the store's line */
    *p++ = ST[kind];
    p += g;
    *p++ = 0x96380120u; *p++ = 0x03e00008u; *p++ = 0;                /* lhu t8, T2; jr ra; nop */
}
static uint16_t trial(int kind, int tgt, int warm, int w, int g, int ph) {
    mkK(kind, w, g);
    const uint32_t t = (uint32_t)(tgt ? tgtB : tgtA);
    flushI();
    if (warm) (void)runK(t);
    edge();
    spin(ph * 11);
    return (uint16_t)runK(t);
}

int main() {
    printf("\ncpu/ram-st-rd1\n");
    printf("An on-die read behind a RAM store in a cold code stream: Q kind tgt arm w g pass: A at 8 refresh phases. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(200000);
    setMode(0x20);                                                   /* as dma-coldstart: SPUSTAT bit 11 turns with the transfer mode set (no DMA starts) */
    for (int pass = 0; pass < 2; pass++)
        for (int kind = 0; kind < 4; kind++) for (int tgt = 0; tgt < (kind ? 2 : 1); tgt++) for (int warm = 0; warm < 2; warm++)
            for (int w = 0; w < 4; w++) for (int g = 0; g < 7; g++) {
                printf("Q %c %c %c %d %d %d:", "NBHW"[kind], "AB"[tgt], warm ? 'W' : 'C', w, g, pass);
                for (int ph = 0; ph < 8; ph++) printf(" %u", (unsigned)trial(kind, tgt, warm, w, g, ph));
                printf("\n");
            }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/ram-st-rd1: Done.\n");
    for (;;) VSync(0);
}
