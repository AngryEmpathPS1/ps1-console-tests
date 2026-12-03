/*
 * dma/dma-through - which instructions does the CPU go on executing while a DMA block has the bus? (2026-12-03, the SPU session;
 * main's go; STATUS "A waiting DMA4 write takes the bus 7 to 13 cycles after the mode store", its second finding)
 *
 * WHY. hwtests/spu-wkick on three consoles: cached nops behind a DMA4 block's start are executed WHILE the block has the bus, and the
 * CPU stops at the first Timer 2 read. This core holds the CPU for the whole block. Before any model: which accesses wait?
 *
 * WHAT IT DOES. ONE event a trial, spu-wkick's shape: mode 0 shown, SPUSTAT bit 11's turn, a fixed wait, a Timer 2 read (t0), the
 * start, 14 cached nops (the block has the bus by then: spu-wkick's steps are 6 to 11 nops at this phase), then k copies (0-8) of
 * ONE kind of instruction, a sled entered by a jump loaded before t0, then three Timer 2 reads A B C.
 *   ch N: nothing started (what k copies cost by themselves)
 *   ch S: D4_CHCR, then SPUCNT's write mode - a waiting DMA4 write of 16 words (spu-wkick's variant A)
 *   ch G: D2_CHCR - a DMA2 block of 64 words of GP0(00h) to the GPU
 * READING IT. The reads need the bus, so A is never before the block's end. A kind the CPU executes THROUGH the block leaves A flat
 * over k (as the nops did); a kind that WAITS for the bus is executed behind the block and A grows by its cost a copy from k 0.
 *   kind 0 nop          1 lw RAM            2 sw RAM           3 lw scratchpad     4 sw scratchpad    5 mult + mflo
 *        6 div + mflo   7 lhu Timer 1 count 8 sh Timer 1 target 9 nops in KSEG1 (every fetch on the bus)
 *        10 cache misses: k lines of RAM code (j next; nop) put out of the cache before each trial by running their aliases 4096 on
 * Each (ch, kind, k) three times running. THE CACHE: the first exe (b21eee39) trusted the first pass to fill it, and the code run
 * between passes put lines of the timed code out again (channel N's mult read 71 at k 0 for the others' 30; channel S's stores 26-30
 * late) - a miss among the 14 nops waits for the bus and spoils the row. Here the three channels are ONE code path (two stores
 * through pointers read before t0: the scratchpad for a channel that starts nothing), the same shot runs as channel N right
 * before each timed one, and what runs between the two (fire, edge, idle, now) sits with the shots inside one 4 KB of code, so
 * none of it shares a cache line with them (checked on the disassembly).
 *   W ch kind k pass  A B C end        A B C: the three reads less t0; end: stamps until the channel's busy bit read clear
 * Every wait is bounded; a channel still live at its wait's end is stopped and printed ("T ch chcr madr bcr"). No assertions.
 * THE RULE: run here first: `node hwtests/run.js dma-through`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T1_COUNT 0x1F801110u
#define T1_TARGET 0x1F801118u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define DPCR 0x1F8010F0u
#define D2_MADR 0x1F8010A0u
#define D2_BCR  0x1F8010A4u
#define D2_CHCR 0x1F8010A8u
#define D4_MADR 0x1F8010C0u
#define D4_BCR  0x1F8010C4u
#define D4_CHCR 0x1F8010C8u
#define GP1 0x1F801814u

static uint32_t clk; static uint16_t lastT;
static inline uint32_t stamp(uint16_t t) { clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint32_t __attribute__((noinline)) now() { return stamp(read16(T2_COUNT)); }
static void __attribute__((noinline)) idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static uint16_t cnt;
static uint32_t buf[16] __attribute__((aligned(16)));
static uint32_t gbuf[64] __attribute__((aligned(16)));
static volatile uint32_t ramword;
static volatile uint32_t va, vb;                                     /* a kind's address or operands, read before t0 */
static volatile uint32_t vsa, vsb, vgo, vm2;                         /* the two stores' addresses and values, read before t0 */
static uint32_t pool[3 * 1024 + 64] __attribute__((aligned(16)));    /* kind 10's lines and their aliases */
static uint32_t *lines;

static void mode0() {
    cnt = (uint16_t)(cnt & ~0x30); write16(SPU(0x1AA), cnt);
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

#define NOP __asm__ volatile("nop")
#define N14 NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP
#define OPS8(K) L8: K; L7: K; L6: K; L5: K; L4: K; L3: K; L2: K; L1: K; L0:
#define TABLE static const void *const T[9] = { &&L0, &&L1, &&L2, &&L3, &&L4, &&L5, &&L6, &&L7, &&L8 }

static uint16_t rA, rB, rC, r0;

#define VARS \
    volatile uint16_t *const t2 = (volatile uint16_t *)T2_COUNT; \
    volatile uint32_t *const sA = (volatile uint32_t *)vsa; \
    volatile uint16_t *const sB = (volatile uint16_t *)vsb; \
    const uint16_t m2 = (uint16_t)vm2; \
    const uint32_t go = vgo; \
    const uint32_t pa = va, pb = vb; (void)pa; (void)pb
#define START \
    const uint16_t t0 = *t2; \
    *sA = go; *sB = m2; \
    N14
#define TAIL { const uint16_t a = *t2, b = *t2, c = *t2; r0 = t0; rA = a; rB = b; rC = c; }

#define SHOT(name, K, SEG) \
static void __attribute__((noinline)) name(uint32_t k) { \
    TABLE; \
    const void *const tgt = (const void *)((uint32_t)T[k] | (SEG)); \
    VARS; \
    START; \
    goto *tgt; \
    OPS8(K); \
    TAIL \
}

SHOT(shot0, NOP, 0)
SHOT(shot1, __asm__ volatile("lw $8, 0(%0)" : : "r"(pa) : "$8"), 0)
SHOT(shot2, __asm__ volatile("sw $0, 0(%0)" : : "r"(pa) : "memory"), 0)
SHOT(shot5, __asm__ volatile("mult %0, %1\n\tmflo $8" : : "r"(pa), "r"(pb) : "$8", "hi", "lo"), 0)
SHOT(shot6, __asm__ volatile("div $0, %0, %1\n\tmflo $8" : : "r"(pa), "r"(pb) : "$8", "hi", "lo"), 0)
SHOT(shot7, __asm__ volatile("lhu $8, 0(%0)" : : "r"(pa) : "$8"), 0)
SHOT(shot8, __asm__ volatile("sh $0, 0(%0)" : : "r"(pa) : "memory"), 0)
SHOT(shot9, NOP, 0xA0000000u)

static void __attribute__((noinline)) shot10(uint32_t k) {
    void (*const f)(void) = (void (*)(void))(lines + 4 * (8 - k));
    VARS;
    START;
    f();
    TAIL
}

static void __attribute__((noinline)) shoot(int kind, uint32_t k) {
    switch (kind) {
        case 0: shot0(k); break;
        case 1: case 3: shot1(k); break;
        case 2: case 4: shot2(k); break;
        case 5: shot5(k); break;
        case 6: shot6(k); break;
        case 7: shot7(k); break;
        case 8: shot8(k); break;
        case 9: shot9(k); break;
        default: shot10(k); break;
    }
}

static void __attribute__((noinline)) fire(int ch, int kind, uint32_t k) {   /* the shot as channel N (its lines into the cache), then the timed one */
    vsa = 0x1F800010u; vsb = 0x1F800014u; vgo = 0x01000201u; vm2 = (uint16_t)(cnt | 0x20);
    shoot(kind, k);
    if (ch == 1) { vsa = D4_CHCR; vsb = SPU(0x1AA); }
    if (ch == 2) vsa = D2_CHCR;
    if (kind == 10) { ((void (*)(void))(lines + 1024))(); ((void (*)(void))(lines + 32))(); }
    edge();
    idle(1000u);
    shoot(kind, k);
}

static void mklines() {                                              /* lines 0-7: j next; nop. line 8: jr ra; nop. Aliases 4096 on: 0-6 j next, 7 jr ra */
    const uint32_t want = ((uint32_t)&shot10 + 0x800u) & 0xFF0u;      /* half a cache away from the shot's own lines */
    uint32_t a = (uint32_t)pool;
    while ((a & 0xFF0u) != want) a += 16;
    lines = (uint32_t *)a;
    for (int i = 0; i < 9; i++) {
        uint32_t *l = lines + 4 * i, *al = lines + 1024 + 4 * i;
        l[0] = i < 8 ? (0x08000000u | ((((uint32_t)(l + 4)) >> 2) & 0x03FFFFFFu)) : 0x03E00008u; l[1] = l[2] = l[3] = 0;
        if (i < 8) { al[0] = i < 7 ? (0x08000000u | ((((uint32_t)(al + 4)) >> 2) & 0x03FFFFFFu)) : 0x03E00008u; al[1] = al[2] = al[3] = 0; }
    }
}

static void trial(int ch, int kind, uint32_t k, int pass) {
    mode0();
    write16(SPU(0x1A6), 0x1000 / 8);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D4_BCR, (1u << 16) | 16);
    write32(D2_MADR, (uint32_t)gbuf & 0xFFFFFF);
    write32(D2_BCR, (1u << 16) | 64);
    switch (kind) {
        case 1: case 2: va = (uint32_t)&ramword; break;
        case 5: case 6: va = 0x40000001u; vb = 3; break;
        case 7: va = T1_COUNT; break;
        case 8: va = T1_TARGET; break;
        default: va = 0x1F800000u; break;                            /* kinds 3, 4: the scratchpad */
    }
    fire(ch, kind, k);
    clk = 0; lastT = read16(T2_COUNT);
    const uint32_t reg = ch == 2 ? D2_CHCR : D4_CHCR;
    for (int i = 0; i < 20000 && (read32(reg) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(reg) & 0x01000000) {
        printf("T %d %x %x %x\n", ch, (unsigned)read32(reg), (unsigned)read32(reg - 8), (unsigned)read32(reg - 4));
        write32(reg, 0);
    }
    printf("W %c %d %u %d  %u %u %u %u\n", "NSG"[ch], kind, (unsigned)k, pass, (unsigned)(uint16_t)(rA - r0), (unsigned)(uint16_t)(rB - r0), (unsigned)(uint16_t)(rC - r0), (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);                                                      /* the SPU's FIFO empties before the next trial */
}

int main() {
    printf("\ndma/dma-through\n");
    printf("What the CPU executes while a DMA block has the bus: W ch kind k pass A B C end (three Timer 2 reads behind 14 nops and k copies of one kind, less t0). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint16_t t1t = read16(T1_TARGET);
    const uint32_t gdir = (read32(GP1) >> 29) & 3;
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080800u);
    write32(GP1, 0x04000002u);                                       /* the GPU takes DMA, CPU to GP0 */
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(200000);
    for (int i = 0; i < 16; i++) buf[i] = (uint32_t)(2 * i) | ((uint32_t)(2 * i + 1) << 16);
    for (int i = 0; i < 64; i++) gbuf[i] = 0;
    mklines();
    for (int ch = 0; ch < 3; ch++)
        for (int kind = 0; kind <= 10; kind++)
            for (uint32_t k = 0; k <= 8; k++)
                for (int pass = 0; pass < 3; pass++) trial(ch, kind, k, pass);
    mode0();
    write32(GP1, 0x04000000u | gdir);
    write16(T1_TARGET, t1t);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-through: Done.\n");
    for (;;) VSync(0);
}
