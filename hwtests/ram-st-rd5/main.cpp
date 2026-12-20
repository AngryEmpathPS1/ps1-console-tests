/*
 * cpu/ram-st-rd5 - independent instructions between a pending bus operation and an I/O read, cold and warm (2026-12-20, the zero-reach
 * session; the owner is AngryEmpath).
 *
 * WHY. The r3-504 census's timed cpu.alu first leaves, traced case by case (experiments/zr/alu/NOTES.md 17): where this core's step is
 * <= 0 - the added op hides wholly inside the wait of the window's end read (a Timer 2 lhu) behind a pending store (GPU / SPU / RAM) or
 * a slow load (SPU, lwl), and the added op is the first word of a new cold line - the consoles read +1 or +2 in all 7 such cases, the
 * warm runs exact. Here that shape, swept: what the core lets hide, and what the consoles do.
 *
 * WHAT IT DOES. lhu T2; 28 nops (lines 0-6); at word w (0-3) of line 7 a pending op P; k independent ALU ops (addu t2, t3, t4); lhu T2;
 * jr ra. P: N nop, R sw zero, 10h(s0) (RAM), S sh zero, D80h(s1) (SPU main volume), L lhu t9, DAEh(s1) (SPUSTAT, a slow load, never
 * used), M lw t9, 10h(s0) (RAM load, never used). k 0-8. Arms: C cold (I-cache flushed), W warm (run once first). Each cell at 8 refresh
 * phases (after the SPU edge, 0 / 32 ... 224 cycles): read the cell's MINIMUM (no refresh inside). The code buffer aliases none of the
 * harness code run between the warm run and the timed one.
 *
 * READ IT LIKE THIS. "Q P arm w k: A x 8" - A the two Timer 2 reads' distance. Compare a cell with k against k-1: each added op's cost.
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js ram-st-rd5 --raw`.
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
static void __attribute__((noinline)) spin(uint32_t d) {               /* d cycles more for each step of d: d / 3 loop turns, then 0-2 nops */
    uint32_t n = d / 3, r = d - 3 * n;
    if (n) __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(n) : : "memory");
    __asm__ volatile(".set noreorder\n la $8, 2f\n sll $9, %0, 2\n subu $8, $8, $9\n jr $8\n nop\n nop\n nop\n 2:\n.set reorder" : : "r"(r) : "$8", "$9", "memory");
}

static uint32_t kpool[1024 + 64] __attribute__((aligned(16)));      /* the code buffer is a 64-word window of it at a chosen I-cache index */
static uint32_t epool[1024 + 64] __attribute__((aligned(16)));      /* the evictor stubs: same indices, another tag */
static uint32_t *K, *Ev;
static uint32_t tgtA[16] __attribute__((aligned(64)));

static uint32_t lastT0;
static uint32_t __attribute__((noinline)) runK(uint32_t tgt) {
    uint32_t t0, a;
    __asm__ volatile("move $16, %2\n\tmove $17, %3\n\tjalr %4\n\tnop\n\tmove %0, $15\n\tmove %1, $24"
        : "=r"(t0), "=r"(a) : "r"(tgt), "r"(0x1F801000u), "r"((uint32_t)K)
        : "$1", "$10", "$15", "$16", "$17", "$24", "$25", "$31", "memory");
    lastT0 = t0;
    return (uint16_t)(a - t0);
}
static void __attribute__((noinline)) evict(int l0) {               /* call the stubs aliasing lines l0 .. l0+2: each takes that I-cache line */
    for (int l = l0; l < l0 + 3; l++) ((void (*)())(Ev + 4 * l))();
}
static const uint32_t PO[5] = { 0u, 0xae000010u, 0xa6200d80u, 0x96390daeu, 0x8e190010u };   /* N R S L M */
static void mkK(int pend, int w, int k) {
    for (int i = 0; i < 64; i++) K[i] = 0;
    K[0] = 0x962f0120u;                                              /* lhu t7, T2 */
    uint32_t *p = K + 28 + w;                                        /* line 7, word w */
    *p++ = PO[pend];
    for (int i = 0; i < k; i++) *p++ = 0x016c5021u;                  /* addu t2, t3, t4 */
    *p++ = 0x96380120u; *p++ = 0x03e00008u; *p++ = 0;                /* lhu t8, T2; jr ra; nop */
}
static uint16_t trial(int pend, int arm, int w, int k, int ph) {
    mkK(pend, w, k);
    flushI();
    if (arm) (void)runK((uint32_t)tgtA);
    edge();
    spin(ph);
    return (uint16_t)runK((uint32_t)tgtA);
}

static uint8_t used[256];
static void mark(const void *f) { const uint32_t i = ((uint32_t)f >> 4) & 0xFF; for (int k = 0; k < 40; k++) used[(i + k) & 0xFF] = 1; }

int main() {
    printf("\ncpu/ram-st-rd5\n");
    printf("Independent ops between a pending bus op and an I/O read: Q P arm w k: A x 8 refresh phases. No assertions.\n\n");
    /* the window: 16 I-cache lines that none of the code run between the warm run and the timed run (trial, evict, edge, now, spin, runK;
     * 40 lines from each start, more than each is) can take */
    mark((const void *)trial); mark((const void *)evict); mark((const void *)edge); mark((const void *)now); mark((const void *)spin); mark((const void *)runK);
    int b = -1;
    for (int s = 0; s < 256 && b < 0; s++) { int ok = 1; for (int k = 0; k < 16; k++) if (used[(s + k) & 0xFF]) ok = 0; if (ok) b = s; }
    if (b < 0) { printf("E no free window\n"); b = 0; }
    const uint32_t kp = (uint32_t)kpool, ep = (uint32_t)epool;
    K = (uint32_t *)(kp + ((((uint32_t)b << 4) - kp) & 0xFFF));
    Ev = (uint32_t *)(ep + ((((uint32_t)b << 4) - ep) & 0xFFF));
    for (int l = 0; l < 16; l++) { Ev[4 * l] = 0x03e00008u; Ev[4 * l + 1] = 0; Ev[4 * l + 2] = 0; Ev[4 * l + 3] = 0; }
    printf("K %08x Ev %08x index %d (trial %08x edge %08x now %08x spin %08x runK %08x)\n\n", (unsigned)(uint32_t)K, (unsigned)(uint32_t)Ev, b,
        (unsigned)(uint32_t)trial, (unsigned)(uint32_t)edge, (unsigned)(uint32_t)now, (unsigned)(uint32_t)spin, (unsigned)(uint32_t)runK);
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
    for (int pend = 0; pend < 5; pend++) for (int arm = 0; arm < 2; arm++)
        for (int w = 0; w < 4; w++) for (int k = 0; k <= 8; k++) {
            printf("Q %c %c %d %d:", "NRSLM"[pend], "CW"[arm], w, k);
            for (int ph = 0; ph < 256; ph += 32) printf(" %u", (unsigned)trial(pend, arm, w, k, ph));
            printf("\n");
        }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/ram-st-rd5: Done.\n");
    for (;;) VSync(0);
}
