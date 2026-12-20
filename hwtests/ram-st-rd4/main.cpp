/*
 * cpu/ram-st-rd4 - where a DRAM refresh meets a short cold code stream, and what it costs, against the refresh's place, at every cycle
 * (2026-12-19, the zero-reach session; the owner is AngryEmpath). ram-st-rd2 with a one-cycle delay step: rd2 stepped 9 cycles (3 loop
 * turns of 3), the fill period, so each cell's trials sampled only some of the 9 phases of a line and the 5 / 6 costs at two of them
 * (hwtests/refresh-cold's "4 4 4 4 4 4 4 5 6") were missed or seen alone. rd3 stepped one cycle over 128: on the consoles that range
 * missed most of the refresh window (their SPU edge sits elsewhere against the refresh than this core's). Here 256 delays 0..255 cycles,
 * the whole refresh period, w 0 / 3, g 0 / 6, one pass.
 *
 * WHY. hwtests/ram-st-rd1 (SCPH-7001 / 7502 / 1001 x2) matched this core's refresh-free cost on 391 of 392 cells, but not the refresh
 * HIT: in its warm arm (by accident a 3-line cold stream - kbuf lines 1-3, which the harness's own code evicted - then cached code) every
 * console hit costs +6 where the core charges +4, and with a RAM store in the line the consoles pay +6 more often (cold 26% of hits
 * against 5%). ram-st-rd1 printed each cell at 8 phases 33 cycles apart, each trial's refresh offset set by the run before it, so a hit
 * could not be placed. Here each trial also prints its first Timer 2 read on the extended clock mod 256: the DRAM refresh runs every 256
 * cycles of that clock, so (t0 - R) mod 256 is the trial's refresh offset, R one constant per boot that the hit windows fit.
 *
 * WHAT IT DOES. ram-st-rd1's trial: lhu T2; nops; kind N (a nop) or W (sw zero, 10h(s0)) at word w (0-3) of line 7, g nops (0-6), lhu T2.
 * The code buffer sits where its I-cache lines alias none of the harness code run between the warm run and the timed one (chosen at run
 * time from the functions' addresses). Arms: C cold (I-cache flushed); W warm (run once: no fill, the control); A / B warm, then lines
 * 1-3 / 4-6 evicted by calling a two-word stub at an aliasing address each - a 3-line cold stream right after the first read, or in the
 * middle. Each cell 32 trials after the SPU edge, a cached delay of 0..31 x 3 loop turns between (~9 cycles a step), the set twice.
 *
 * READ IT LIKE THIS. "Q kind arm w g pass: A/o ..." - A the two Timer 2 reads' distance, o = t0 mod 256. Sort a cell's trials by o: the
 * flat run is refresh-free, the bump the refresh's window and cost. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js ram-st-rd4 --raw`.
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
        : "$1", "$15", "$16", "$17", "$24", "$31", "memory");
    lastT0 = t0;
    return (uint16_t)(a - t0);
}
static void __attribute__((noinline)) evict(int l0) {               /* call the stubs aliasing lines l0 .. l0+2: each takes that I-cache line */
    for (int l = l0; l < l0 + 3; l++) ((void (*)())(Ev + 4 * l))();
}
static const uint32_t ST[2] = { 0u, 0xae000010u };                   /* N (nop), sw zero, 10h(s0) */
static void mkK(int kind, int w, int g) {
    for (int i = 0; i < 64; i++) K[i] = 0;
    K[0] = 0x962f0120u;                                              /* lhu t7, T2 */
    uint32_t *p = K + 12 + 4 * 4 + w;                                /* line 3 on: four lines of nops, then the store's line (7) */
    *p++ = ST[kind];
    p += g;
    *p++ = 0x96380120u; *p++ = 0x03e00008u; *p++ = 0;                /* lhu t8, T2; jr ra; nop */
}
static uint16_t trial(int kind, int arm, int w, int g, int ph, uint32_t *o) {
    mkK(kind, w, g);
    flushI();
    if (arm) { (void)runK((uint32_t)tgtA); if (arm >= 2) evict(arm == 2 ? 1 : 4); }
    edge();
    spin(ph);
    const uint16_t a = (uint16_t)runK((uint32_t)tgtA);
    *o = stamp((uint16_t)lastT0) & 0xFF;
    return a;
}

static uint8_t used[256];
static void mark(const void *f) { const uint32_t i = ((uint32_t)f >> 4) & 0xFF; for (int k = 0; k < 40; k++) used[(i + k) & 0xFF] = 1; }

int main() {
    printf("\ncpu/ram-st-rd4\n");
    printf("A refresh against a short cold stream: Q kind arm w g pass: A/(t0 mod 256) x 32. No assertions.\n\n");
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
    for (int kind = 0; kind < 2; kind++) for (int arm = 0; arm < 4; arm++)
        for (int w = 0; w < 4; w += 3) for (int g = 0; g < 7; g += 6) {
            printf("Q %c %c %d %d 0:", "NW"[kind], "CWAB"[arm], w, g);
            for (int ph = 0; ph < 256; ph++) { uint32_t o; const uint16_t a = trial(kind, arm, w, g, ph, &o); printf(" %u/%u", (unsigned)a, (unsigned)o); }
            printf("\n");
        }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/ram-st-rd4: Done.\n");
    for (;;) VSync(0);
}
