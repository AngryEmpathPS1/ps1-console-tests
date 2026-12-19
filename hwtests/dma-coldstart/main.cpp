/*
 * dma/dma-coldstart - when does a DMA4 write's first block take the bus if cold line fills follow its start? (2026-12-18, the
 * spu-fuzz session; STATUS "r3's DMA4-write SPU misses ... are WHEN the write's first block takes the bus", its open item 2)
 * WHY. r3's 900012-37, shrunk on the SCPH-7001 to two ops - the SPU's DMA-write mode, MADR, BCR, a 16-word D4_CHCR start, then three ALU
 * ops on a cold cache line - reads 59 cycles on the console and 130 here. This core starts the block 5 cycles after the start store
 * (SPU_THRU_START, hwtests/dma-handback with the code cached), the line fill goes first, and the epilogue's Timer 2 read then waits for
 * the whole block. dma-through says a Timer 2 read does wait for a DMA4 block. So on the console the block had not taken the bus ~20
 * cycles after the store: with cold fills behind it, it starts later. This asks how much later, and on what.
 * WHAT IT DOES. ONE event a trial, dma-through's frame (SPUSTAT bit 11's turn, a fixed wait, the timed shot after the same shot run once
 * as channel N so its own lines are cached). The SPU is in DMA-write mode long before (as in the fuzz case: the THRU path). Timed: a
 * Timer 2 read (t0), the start store, d cached nops (a sled), then k cold cache lines (each "j next; nop; nop; nop", put out of the
 * cache before each trial by running their aliases 4096 on; the ninth, "jr ra", stays cached), then three Timer 2 reads A B C.
 *   ch N: the store goes to the scratchpad (what d nops and k lines cost by themselves)
 *   ch S: the store is D4_CHCR = 01000201h - a 16-word DMA4 write, one block
 * READING IT. A Timer 2 read waits for a block that has the bus; a line fill waits too. S - N per (d, k): about the block's length where
 * a read or fill came behind the block, about 0 where everything ran before it. end: stamps until D4_CHCR's busy bit reads clear.
 *   W ch d k pass  A B C end
 * Each (ch, d, k) three times running. Every wait is bounded. No assertions.
 * PART 2 (added after part 1 read the core's ~130 on all four consoles): the fuzz case's own stores in the window - SPUCNT mode 0, the
 * transfer address, SPUCNT DMA write, D4_CHCR - from a settled mode 0 or DMA write (prev 0 / 1), at eight places p in the sample
 * (1000 + 96 p cycles after the bit-11 turn), then 32 cached nops and three Timer 2 reads. M ch prev p pass  A B C end. A small S - N: the block had
 * not taken the bus by the read.
 * PART 3: r3 900012-37's own shrunk words in RAM at the fuzz layout, two Timer 2 reads around them, after a whole-cache flush
 * (BIOS A0:44h, the fuzz host's) or warm. C v pass  A end - v 0 cold, 1 cold with the CHCR store a nop, 2 warm, 3 warm without it,
 * 8 / 9 as 0 / 1 with the closing read's own line cached (the fuzz wrapper's line is), 4 / 5 cold with the ALU words nops, 6 / 7 as 0 / 1 behind the host's 4 KB sound RAM DMA write (its busy waits, idle 4000, mode 0). The console read 59 for v 0 in the fuzz run, the core 130.
 * ALL PARTS TWICE: at SPU delay 220931E1h (rows W, M) and at 200931E1h (rows w, m), the value r3's consoles booted with (its SETUP
 * line): bit 29, DMA timing select, clear.
 * THE RULE: run here first: `node hwtests/run.js dma-coldstart`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define DPCR 0x1F8010F0u
#define D4_MADR 0x1F8010C0u
#define D4_BCR  0x1F8010C4u
#define D4_CHCR 0x1F8010C8u

static uint32_t clk; static uint16_t lastT;
static inline uint32_t stamp(uint16_t t) { clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint32_t __attribute__((noinline)) now() { return stamp(read16(T2_COUNT)); }
static void __attribute__((noinline)) idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static uint16_t cnt;
static char tagW = 'W', tagM = 'M';                             /* lower case: SPU delay 200931E1h (the boot value; DMA timing select clear) */
static uint32_t buf[16] __attribute__((aligned(16)));
static volatile uint32_t vsa, vgo;                                   /* the store's address and value, read before t0 */
static uint32_t pool[3 * 1024 + 64] __attribute__((aligned(16)));    /* the cold lines and their aliases */
static uint32_t *lines;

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

#define NOP __asm__ volatile("nop")
static uint16_t rA, rB, rC, r0;

static void __attribute__((noinline)) shot(uint32_t d, uint32_t k) {
    static const void *const T[9] = { &&L0, &&L1, &&L2, &&L3, &&L4, &&L5, &&L6, &&L7, &&L8 };
    const void *const tgt = T[d];
    void (*const f)(void) = (void (*)(void))(lines + 4 * (8 - k));
    volatile uint16_t *const t2 = (volatile uint16_t *)T2_COUNT;
    volatile uint32_t *const sA = (volatile uint32_t *)vsa;
    const uint32_t go = vgo;
    const uint16_t t0 = *t2;
    *sA = go;
    goto *tgt;
L8: NOP; L7: NOP; L6: NOP; L5: NOP; L4: NOP; L3: NOP; L2: NOP; L1: NOP; L0:
    f();
    { const uint16_t a = *t2, b = *t2, c = *t2; r0 = t0; rA = a; rB = b; rC = c; }
}

static volatile uint32_t vm0, vm2, vad;
static void __attribute__((noinline)) shotM() {                     /* part 2: the fuzz case's own stores, then one Timer 2 read */
    volatile uint16_t *const t2 = (volatile uint16_t *)T2_COUNT;
    volatile uint16_t *const sc = (volatile uint16_t *)SPU(0x1AA);
    volatile uint16_t *const st = (volatile uint16_t *)SPU(0x1A6);
    volatile uint32_t *const sA = (volatile uint32_t *)vsa;
    const uint16_t m0 = (uint16_t)vm0, m2 = (uint16_t)vm2, ad = (uint16_t)vad;
    const uint32_t go = vgo;
    const uint16_t t0 = *t2;
    *sc = m0; *st = ad; *sc = m2; *sA = go;
    NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP;   /* 32 cached nops: a block on time has the bus by the read */
    NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP; NOP;
    { const uint16_t a = *t2, b = *t2, c = *t2; r0 = t0; rA = a; rB = b; rC = c; }
}

static void trialM(int ch, int prev, uint32_t p, int pass) {
    setMode(0);
    write16(SPU(0x1A6), 0x1000 / 8);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D4_BCR, (1u << 16) | 16);
    setMode(prev ? 0x20 : 0);                                        /* the mode the stores find, settled */
    idle(2000u);
    vsa = 0x1F800010u; vgo = 0x01000201u; vm0 = cnt & ~0x30; vm2 = (cnt & ~0x30) | 0x20; vad = 0x1000 / 8;
    if (ch == 1) vsa = D4_CHCR;
    shotM();                                                         /* its lines into the cache: the store to CHCR too on S, so wait it out */
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    setMode(0); write32(D4_MADR, (uint32_t)buf & 0xFFFFFF); write32(D4_BCR, (1u << 16) | 16); setMode(prev ? 0x20 : 0);
    edge();
    idle(1000u + 96u * p);
    shotM();
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
    printf("%c %c %d %u %d  %u %u %u %u\n", tagM, "NS"[ch], prev, (unsigned)p, pass, (unsigned)(uint16_t)(rA - r0), (unsigned)(uint16_t)(rB - r0), (unsigned)(uint16_t)(rC - r0), (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

/* PART 3: r3 900012-37's shrunk words themselves, laid out as the fuzz exe has them (the DMA op on four whole lines, the ALU line after),
 * between two Timer 2 reads, run with the whole I-cache flushed (BIOS A0:44h, as the fuzz host does before a cold run) or warm. */
static const uint32_t CASE37[19] = { 0x3c010000, 0x3421c000, 0xa6210daa, 0x240102e3, 0xa6210da6, 0x3c010000, 0x3421c020, 0xa6210daa,
    0x26010410, 0xae2100c0, 0x3c010001, 0x34210010, 0xae2100c4, 0x3c010100, 0x34210201, 0xae2100c8, 0x00a31827, 0x00200011, 0x000b5b03 };
static const int PARTS = 0x2000; /* parts 1-4 (0x0F), 5 (0x10), 6 (0x20), 7 (0x40), 8 (0x80), 9 (0x100), 10 (0x200), 11 (0x400), 12 (0x800), 13 (0x1000), 14 (0x2000): rounds ran one build each (FORECAST.md names which) */
static int kStores = 1;          /* part 12: SPU stores in a row after the block (sh zero, 1F801D90h after the first's 1F801D96h) */
static int kGap = 0, kTgt = 0;   /* part 13: nops between the store and the closing T2 read; the store's target (0 SPU D96h, 1 RAM, 2 none) */
static uint32_t cbuf[128] __attribute__((aligned(16)));
static uint32_t cdata[0x140] __attribute__((aligned(16)));          /* s0: MADR = s0 + 410h */
static void __attribute__((noinline)) flushI() {
    __asm__ volatile("li $9, 0x44\n\tli $8, 0xA0\n\tjalr $8\n\tnop" : : : "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "$31", "memory");
}
static void mkcase(int chcr, int alu) {                              /* cbuf + 3: lhu t7 T2; the 16 DMA-op words (line-aligned at cbuf + 4); 3 ALU; j to cbuf + 28: lhu t8 T2; jr ra; nop */
    cbuf[3] = 0x962f0120;
    for (int i = 0; i < 16; i++) cbuf[4 + i] = CASE37[i];
    if (!chcr) cbuf[4 + 15] = 0;
    for (int i = 0; i < 3; i++) cbuf[20 + i] = alu ? CASE37[16 + i] : 0;
    cbuf[23] = 0x08000000u | ((((uint32_t)(cbuf + 28)) >> 2) & 0x03FFFFFFu); cbuf[24] = 0;   /* the closing read on its own line, as the fuzz wrapper's is */
    cbuf[28] = 0x96380120; cbuf[29] = 0x03e00008; cbuf[30] = 0;
}
static void __attribute__((noinline)) warmline() {                  /* the closing read's line (cbuf + 28: lhu t8 via s1; jr ra) run once, s1 set */
    __asm__ volatile("move $17, %0\n\tjalr %1\n\tnop" : : "r"(0x1F801000u), "r"((uint32_t)(cbuf + 28)) : "$17", "$24", "$31", "memory");
}
static uint32_t __attribute__((noinline)) runcase() {
    uint32_t t0, a;
    __asm__ volatile("move $16, %2\n\tmove $17, %3\n\tjalr %4\n\tnop\n\tmove %0, $15\n\tmove %1, $24"
        : "=r"(t0), "=r"(a) : "r"((uint32_t)cdata), "r"(0x1F801000u), "r"((uint32_t)(cbuf + 3))
        : "$1", "$3", "$11", "$15", "$16", "$17", "$24", "$31", "hi", "lo", "memory");
    return (uint16_t)(a - t0);
}
static char tagC = 'C';
static uint32_t big[1024] __attribute__((aligned(16)));
static void hostRewrite() {                                         /* the fuzz host's spuDma(0x1000, SPUBUF, 1024, true), as it runs before each cold run */
    setMode(0);
    write16(SPU(0x1A6), 0x1000 / 8);
    setMode(0x20);
    write32(D4_MADR, (uint32_t)big & 0xFFFFFF);
    write32(D4_BCR, (64u << 16) | 16);
    write32(D4_CHCR, 0x01000201u);
    for (int i = 0; i < 200000 && (read32(D4_CHCR) & 0x01000000); i++) {}
    for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x0400); i++) {}
    idle(4000);
    setMode(0);
}
static void trialC(int v, int pass) {                                /* v: 0 cold S, 1 cold N, 2 warm S, 3 warm N, 4 cold S no ALU, 5 cold N no ALU, 6 / 7 as 0 / 1 behind the host's 4 KB rewrite */
    const int chcr = !(v & 1), alu = v < 4 || v > 5, cold = v != 2 && v != 3;   /* 8 / 9: as 0 / 1 with the closing read's line cached (the fuzz wrapper's is) */
    setMode(0);
    mkcase(chcr, alu);
    flushI();
    if (!cold) { runcase(); for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); } idle(6000); setMode(0); }   /* warm: the same words once, their DMA and the FIFO done */
    edge();
    idle(1000u);
    if (v == 6 || v == 7) hostRewrite();
    if (cold) flushI();
    if (v >= 8) warmline();                                          /* that line into the cache */
    const uint32_t a = runcase();
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
    printf("%c %d %d  %u %u\n", tagC, v, pass, (unsigned)a, (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

/* PART 4: when does the block start? Variant 8's layout with n cached nops ahead of the closing read (the sled at cbuf + 28 warmed,
 * the case's lines cold), the mode store as in the case (pre 0: SPUCNT c000h, the address, c020h a few fills before the start) or
 * long before (pre 1: those words nops, the mode set from C 2000 loops earlier). D ch pre n pass  A end. */
static void mksled(int n) {
    for (int i = 0; i < n; i++) cbuf[28 + i] = 0;
    cbuf[28 + n] = 0x96380120; cbuf[29 + n] = 0x03e00008; cbuf[30 + n] = 0;
}
static char tagD = 'D';
static void trialD(int ch, int pre, int n, int pass) {
    setMode(0);
    mkcase(ch, 1);
    cbuf[23] = 0x08000000u | ((((uint32_t)(cbuf + 28)) >> 2) & 0x03FFFFFFu);
    mksled(n);
    if (pre) {
        for (int i = 0; i < 8; i++) cbuf[4 + i] = 0;
        write16(SPU(0x1A6), 0x02E3);
        setMode(0x20);
    }
    flushI();
    edge();
    idle(1000u);
    flushI();
    warmline();
    const uint32_t a = runcase();
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
    printf("%c %c %d %d %d  %u %u\n", tagD, "NS"[ch], pre, n, pass, (unsigned)a, (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

/* PART 5: does a block already due wait out back-to-back fills? The ALU line ends "j X; sra" (no delay-slot fill). X is either a
 * second cold line C2 (m -1: the fills back to back) or a warm sled of m cached nops then "jr t9" to C2 (a gap of m + 2 cached
 * instructions between the fills). C2 = "j S2; nop; nop; nop"; S2 = n warm nops, the closing read, jr ra. The core gives a due block
 * the bus at the first fill's end, so C2's fill waits for it and S grows with n; if the console keeps the bus across back-to-back
 * fills, S is flat in n at m -1. E ch pre m n pass  A end (at 200931E1h, the boot delay r3's consoles read). */
static void __attribute__((noinline)) warmE(uint32_t s1addr, uint32_t s2addr) {
    __asm__ volatile("move $17, %0\n\tmove $25, %1\n\tjalr %2\n\tnop" : : "r"(0x1F801000u), "r"(s2addr), "r"(s1addr) : "$17", "$24", "$25", "$31", "memory");
}
static uint32_t __attribute__((noinline)) runcaseE(uint32_t t9) {
    uint32_t t0, a;
    __asm__ volatile("move $16, %2\n\tmove $17, %3\n\tmove $25, %5\n\tjalr %4\n\tnop\n\tmove %0, $15\n\tmove %1, $24"
        : "=r"(t0), "=r"(a) : "r"((uint32_t)cdata), "r"(0x1F801000u), "r"((uint32_t)(cbuf + 3)), "r"(t9)
        : "$1", "$3", "$11", "$15", "$16", "$17", "$24", "$25", "$31", "hi", "lo", "memory");
    return (uint16_t)(a - t0);
}
static uint32_t jto(const uint32_t *p) { return 0x08000000u | ((((uint32_t)p) >> 2) & 0x03FFFFFFu); }
/* PART 6: when is the block due with no fill in the way? The case's words all warm (run once before, its DMA and FIFO done), the ALU
 * line's j straight to a warm sled of n nops, then the read. S = N while the read comes before the block, S flat at the block's end
 * after. pre as part 4. F ch pre n pass  A end (at 200931E1h). */
static void trialF(int ch, int pre, int n, int pass) {
    setMode(0);
    mkcase(ch, 1);
    uint32_t *S2 = cbuf + 40;
    for (int i = 24; i < 128; i++) cbuf[i] = 0;
    cbuf[20] = CASE37[16]; cbuf[21] = CASE37[17]; cbuf[22] = jto(S2); cbuf[23] = CASE37[18];
    S2[n] = 0x96380120; S2[n + 1] = 0x03e00008; S2[n + 2] = 0;
    if (pre) { for (int i = 0; i < 8; i++) cbuf[4 + i] = 0; }
    flushI();
    for (int w = 0; w < 2; w++) {                                    /* w 0: the warming run; w 1: the measured one */
        setMode(0);
        if (pre) { write16(SPU(0x1A6), 0x02E3); setMode(0x20); }
        if (w) { edge(); idle(1000u); }
        const uint32_t a = runcaseE(0);
        clk = 0; lastT = read16(T2_COUNT);
        for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
        const uint32_t tEnd = now();
        if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
        if (w) printf("F %c %d %d %d  %u %u\n", "NS"[ch], pre, n, pass, (unsigned)a, (unsigned)tEnd);
        clk = 0; lastT = read16(T2_COUNT);
        idle(6000);
    }
}
static void trialE(int ch, int pre, int m, int n, int pass) {
    setMode(0);
    mkcase(ch, 1);
    uint32_t *S1 = cbuf + 24, *C2 = cbuf + 36, *S2 = cbuf + 40;
    for (int i = 24; i < 64; i++) cbuf[i] = 0;
    cbuf[20] = CASE37[16]; cbuf[21] = CASE37[17]; cbuf[22] = m < 0 ? jto(C2) : jto(S1); cbuf[23] = CASE37[18];
    if (m >= 0) { for (int i = 0; i < m; i++) S1[i] = 0; S1[m] = 0x03200008u; S1[m + 1] = 0; }
    C2[0] = jto(S2); C2[1] = C2[2] = C2[3] = 0;
    for (int i = 0; i < n; i++) S2[i] = 0;
    S2[n] = 0x96380120; S2[n + 1] = 0x03e00008; S2[n + 2] = 0;
    if (pre) {
        for (int i = 0; i < 8; i++) cbuf[4 + i] = 0;
        write16(SPU(0x1A6), 0x02E3);
        setMode(0x20);
    }
    flushI();
    edge();
    idle(1000u);
    flushI();
    if (m >= 0) warmE((uint32_t)S1, (uint32_t)S2); else warmE((uint32_t)S2, (uint32_t)S2);
    const uint32_t a = runcaseE((uint32_t)C2);
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
    printf("E %c %d %d %d %d  %u %u\n", "NS"[ch], pre, m, n, pass, (unsigned)a, (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

/* PART 7 (2026-12-19, main's ask after r3 900013-0): HOW LONG IS A HELD BLOCK? The fuzz host's own shape - the case's DMA-op and ALU
 * words, then (shape 0) a second cold line right behind (the fill pair), (1) no second line, or (2) everything warm (the case run once
 * before, its DMA and FIFO done) - into a warm sled of n nops and the host's busy poll: lw D4_CHCR, and bit 24, bne back; then the
 * closing Timer 2 read as soon as Busy reads clear. G ch pre shape n pass  A end: A = that read less t0, so S - N per row is how long the
 * block kept Busy past where the CPU got to. The core with land_dmaff holds the block across the fill pair and gives it 168 cycles where
 * the unheld one takes 181 (r3 900013-0's trace); this asks the console which. */
static void mkpoll(uint32_t *S2, int n) {
    for (int i = 0; i < n; i++) S2[i] = 0;
    S2[n] = 0x3C030100u;                                             /* lui v1, 0100h */
    S2[n + 1] = 0x8E2100C8u;                                         /* loop: lw at, C8h(s1)   (D4_CHCR) */
    S2[n + 2] = 0;                                                   /* the load's delay slot */
    S2[n + 3] = 0x00230824u;                                         /* and at, at, v1 */
    S2[n + 4] = 0x1420FFFCu;                                         /* bne at, zero, loop */
    S2[n + 5] = 0;
    S2[n + 6] = 0x96380120u;                                         /* lhu t8, 120h(s1)   (Timer 2) */
    S2[n + 7] = 0x03e00008u; S2[n + 8] = 0;
}
static void __attribute__((noinline)) warmG(uint32_t s2addr) {      /* the poll sled run once (it writes at and v1: warmE's list lacks them) */
    __asm__ volatile("move $17, %0\n\tjalr %1\n\tnop" : : "r"(0x1F801000u), "r"(s2addr) : "$1", "$3", "$17", "$24", "$31", "memory");
}
static void trialG(int ch, int pre, int shape, int n, int pass) {
    setMode(0);
    mkcase(ch, 1);
    uint32_t *C2 = cbuf + 36, *S2 = cbuf + 40;
    for (int i = 24; i < 64; i++) cbuf[i] = 0;
    cbuf[20] = CASE37[16]; cbuf[21] = CASE37[17]; cbuf[22] = shape == 0 ? jto(C2) : jto(S2); cbuf[23] = CASE37[18];
    C2[0] = jto(S2); C2[1] = C2[2] = C2[3] = 0;
    mkpoll(S2, n);
    if (pre) { for (int i = 0; i < 8; i++) cbuf[4 + i] = 0; write16(SPU(0x1A6), 0x02E3); setMode(0x20); }
    flushI();
    if (shape == 2) {                                                /* warm: the same words once, their DMA and the FIFO done */
        runcaseE((uint32_t)C2);
        for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
        idle(6000);
        setMode(0);
        if (pre) { write16(SPU(0x1A6), 0x02E3); setMode(0x20); }
    }
    edge();
    idle(1000u);
    if (shape != 2) { flushI(); warmG((uint32_t)S2); }
    const uint32_t a = runcaseE((uint32_t)C2);
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
    printf("G %c %d %d %d %d  %u %u\n", "NS"[ch], pre, shape, n, pass, (unsigned)a, (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

/* PART 8 (2026-12-19, main's ask after part 7): WHICH SPU STORES BEFORE THE START LENGTHEN IT? Part 7's fill pair read 135-147 on the
 * SCPH-7001 with the case's own SPU stores (SPUCNT c000h, the transfer address, SPUCNT c020h) right before the DMA words, 130 with
 * them long before - and both models read 133 / 129 flat. Here the case's words keep part 7 pre 1's layout (the SPU words nops, the
 * fill pair, the poll at n 0) and a warm sled ahead of them makes the stores: v 0 none, 1 the address, 2 SPUCNT c020h, 3 the same
 * twice, 4 four times, 5 c000h then c020h, 6 all three as the case has them; then k nops, then jr into the cold case words. The
 * mode is DMA write (c020h) long before in every row. H ch v k pass  A end: A from the sled's own first Timer 2 read, so S - N is
 * what the stores leave the block. */
static uint32_t __attribute__((noinline)) runcaseP(uint32_t entry, uint32_t t9) {
    uint32_t t0, a;
    __asm__ volatile("move $16, %2\n\tmove $17, %3\n\tmove $25, %5\n\tjalr %4\n\tnop\n\tmove %0, $15\n\tmove %1, $24"
        : "=r"(t0), "=r"(a) : "r"((uint32_t)cdata), "r"(0x1F801000u), "r"(entry), "r"(t9)
        : "$1", "$3", "$11", "$15", "$16", "$17", "$24", "$25", "$31", "hi", "lo", "memory");
    return (uint16_t)(a - t0);
}
static void __attribute__((noinline)) warmP(uint32_t entry, uint32_t stub) {   /* the sled run once (its stores too), back through a stub */
    __asm__ volatile("move $17, %0\n\tmove $25, %1\n\tjalr %2\n\tnop" : : "r"(0x1F801000u), "r"(stub), "r"(entry) : "$1", "$3", "$15", "$17", "$24", "$25", "$31", "memory");
}
static void trialH(int ch, int v, int k, int pass) {
    static const uint32_t ADDR[2] = { 0x240102e3, 0xa6210da6 }, C20[3] = { 0x3c010000, 0x3421c020, 0xa6210daa }, C00[3] = { 0x3c010000, 0x3421c000, 0xa6210daa };
    setMode(0);
    mkcase(ch, 1);
    uint32_t *C2 = cbuf + 36, *S2 = cbuf + 40, *P = cbuf + 64, *stub = cbuf + 124;
    for (int i = 24; i < 128; i++) cbuf[i] = 0;
    for (int i = 0; i < 8; i++) cbuf[4 + i] = 0;                     /* the case's SPU words: nops (part 7 pre 1) */
    cbuf[20] = CASE37[16]; cbuf[21] = CASE37[17]; cbuf[22] = jto(C2); cbuf[23] = CASE37[18];
    C2[0] = jto(S2); C2[1] = C2[2] = C2[3] = 0;
    mkpoll(S2, 0);
    int j = 0;
    P[j++] = 0x962f0120u;                                            /* lhu t7, 120h(s1): t0 */
    if (v == 1 || v == 6) { if (v == 6) for (int i = 0; i < 3; i++) P[j++] = C00[i]; P[j++] = ADDR[0]; P[j++] = ADDR[1]; }
    if (v == 5) for (int i = 0; i < 3; i++) P[j++] = C00[i];
    const int nc = v == 2 || v == 5 || v == 6 ? 1 : v == 3 ? 2 : v == 4 ? 4 : 0;
    for (int r = 0; r < nc; r++) for (int i = 0; i < 3; i++) P[j++] = C20[i];
    for (int i = 0; i < k; i++) P[j++] = 0;
    P[j++] = 0x03200008u; P[j++] = 0;                                /* jr t9; nop */
    stub[0] = 0x03e00008u; stub[1] = 0;
    write16(SPU(0x1A6), 0x02E3); setMode(0x20);                      /* DMA write long before */
    flushI();
    edge();
    idle(1000u);
    flushI();
    warmP((uint32_t)P, (uint32_t)stub);
    warmG((uint32_t)S2);
    idle(200u);
    const uint32_t a = runcaseP((uint32_t)P, (uint32_t)(cbuf + 4));
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
    printf("H %c %d %d %d  %u %u\n", "NS"[ch], v, k, pass, (unsigned)a, (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

/* PART 9 (2026-12-19, main's ask after part 8): THE STEP'S PERIOD. Part 8's S - N was 65 or a step of 70-74, identical over three
 * boots, in every store variant. Part 8 v 0 k 0's layout (no store, the fill pair, the host's poll) started at 48 d cycles (idle) + f cached nops more after
 * SPUSTAT bit 11's turn, d 0-17, f 0-44 by 4 (768 cycles: one SPU sample; three DRAM refresh periods of 256), each row printing dT, the sled's own
 * first Timer 2 read less the read right after the turn. J ch d f  A end dT (f cached nops ahead of the start, d coarse steps of idle). Where S - N steps against dT gives the period: 256 (the
 * refresh), 768 (the SPU's sample), or neither. */
static uint16_t gT0;
static uint32_t __attribute__((noinline)) runcaseQ(uint32_t entry, uint32_t t9) {
    uint32_t t0, a;
    __asm__ volatile("move $16, %2\n\tmove $17, %3\n\tmove $25, %5\n\tjalr %4\n\tnop\n\tmove %0, $15\n\tmove %1, $24"
        : "=r"(t0), "=r"(a) : "r"((uint32_t)cdata), "r"(0x1F801000u), "r"(entry), "r"(t9)
        : "$1", "$3", "$11", "$15", "$16", "$17", "$24", "$25", "$31", "hi", "lo", "memory");
    gT0 = (uint16_t)t0;
    return (uint16_t)(a - t0);
}
static void trialJ(int ch, int d, int f) {
    setMode(0);
    mkcase(ch, 1);
    uint32_t *C2 = cbuf + 36, *S2 = cbuf + 40, *P = cbuf + 64, *stub = cbuf + 124;
    for (int i = 24; i < 128; i++) cbuf[i] = 0;
    for (int i = 0; i < 8; i++) cbuf[4 + i] = 0;
    cbuf[20] = CASE37[16]; cbuf[21] = CASE37[17]; cbuf[22] = jto(C2); cbuf[23] = CASE37[18];
    C2[0] = jto(S2); C2[1] = C2[2] = C2[3] = 0;
    mkpoll(S2, 0);
    for (int i = 0; i < f; i++) P[i] = 0;                            /* f cached nops: the fine step */
    P[f] = 0x962f0120u; P[f + 1] = 0x03200008u; P[f + 2] = 0;        /* t0; jr t9; nop */
    stub[0] = 0x03e00008u; stub[1] = 0;
    write16(SPU(0x1A6), 0x02E3); setMode(0x20);
    flushI();
    warmP((uint32_t)P, (uint32_t)stub);
    warmG((uint32_t)S2);
    { volatile uint32_t *s = cbuf + 4; for (int i = 0; i < 20; i++) (void)s[i]; }
    edge();
    const uint16_t te = read16(T2_COUNT);
    idle(1000u + 48u * (uint32_t)d);                                 /* the coarse step (idle's own loop moves ~45 cycles at a time) */
    const uint32_t a = runcaseQ((uint32_t)P, (uint32_t)(cbuf + 4));
    const uint16_t dT = (uint16_t)(gT0 - te);
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
    printf("J %c %d %d  %u %u %u\n", "NS"[ch], d, f, (unsigned)a, (unsigned)tEnd, (unsigned)dT);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

/* PART 10 (2026-12-19, main's ask after r3 900013-0's --inside): DOES THE CODE STREAM SURVIVE A DMA4 BLOCK? In 900013-0 a 12-word
 * DMA4 write comes due while the case's code streams in a line every ~5 cycles, and its first SPU store is the first word of the next
 * line. land_dmaff fills that line first and runs the store at the block's end; v0.377.504 runs the block first, then fetches the line
 * cold (store 28 later) - and the console's case time reads like v504. Here: lhu t7 T2; the case's DMA4 start (MADR, BCR 12 words,
 * CHCR) on line 0; S lines of nops streaming in (S 0-8); a line whose word w (0 or 2) is sh zero -> 1F801D96h; lhu t8 T2; jr ra.
 * d nops (0-11) after the CHCR store sweep the block's due point across the stream's fills; cold (the I-cache flushed), and a warm
 * reference (the same code again, every line cached). K ch S w warm d  A (t8 - t7); ch N: the CHCR word a nop. */
static uint32_t kbuf[160] __attribute__((aligned(16)));
static uint32_t __attribute__((noinline)) runK() {
    uint32_t t0, a;
    __asm__ volatile("move $16, %2\n\tmove $17, %3\n\tjalr %4\n\tnop\n\tmove %0, $15\n\tmove %1, $24"
        : "=r"(t0), "=r"(a) : "r"((uint32_t)cdata), "r"(0x1F801000u), "r"((uint32_t)kbuf)
        : "$1", "$15", "$16", "$17", "$24", "$31", "memory");
    return (uint16_t)(a - t0);
}
static void mkK(int ch, int S, int w, int d) {
    const uint32_t m = (uint32_t)cdata + 0x410u;
    for (int i = 0; i < 160; i++) kbuf[i] = 0;
    uint32_t *p = kbuf;
    *p++ = 0x962f0120u;                                              /* lhu t7, T2 */
    const uint32_t r = ch == 2 ? 0xa0u : 0xc0u;                      /* part 11: ch 2 is DMA2 (GP0, 12 zero words: GPU nops) */
    *p++ = 0x3c010000u | (m >> 16); *p++ = 0x34210000u | (m & 0xFFFFu); *p++ = 0xae210000u | r;   /* MADR */
    *p++ = 0x3c010001u; *p++ = 0x3421000Cu; *p++ = 0xae210004u | r;  /* BCR: one block of 12 words (the case's) */
    *p++ = 0x3c010100u; *p++ = 0x34210201u; *p++ = ch ? (0xae210008u | r) : 0;   /* CHCR 1000201h */
    p += d;                                                          /* d nops: the block's due point against the stream's fills */
    while (((uint32_t)(p - kbuf)) & 3) p++;                          /* to the next line: nops */
    p += 4 * S;                                                      /* S lines of nops, streaming in */
    p += w;
    static const uint32_t RD[4] = { 0x96290d9cu, 0x96290daeu, 0x96290110u, 0x8e090010u };   /* part 14: lhu t1 SPU D9Ch / SPUSTAT / T1 count; lw t1 RAM */
    *p++ = kTgt >= 3 ? RD[kTgt - 3] : kTgt == 1 ? 0xa6000010u : kTgt == 2 ? 0u : 0xa6200d96u;   /* sh zero, 1F801D96h (part 13: or sh zero, 10h(s0) to RAM, or a nop) */
    for (int i = 1; i < kStores; i++) *p++ = 0xa6200d90u;            /* part 12: sh zero, 1F801D90h */
    p += kGap;                                                       /* part 13: g nops before the closing read */
    *p++ = 0x96380120u; *p++ = 0x03e00008u; *p++ = 0;                /* lhu t8, T2; jr ra; nop */
}
static void trialK(int ch, int S, int w, int warm, int d) {
    setMode(0);
    mkK(ch, S, w, d);
    write16(SPU(0x1A6), 0x02E3); setMode(0x20);
    flushI();
    if (warm) {                                                      /* run once to cache every line; its DMA runs out first */
        (void)runK();
        for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { }
        write16(SPU(0x1A6), 0x02E3);
    }
    { volatile uint32_t *s = cdata + 0x104; for (int i = 0; i < 12; i++) (void)s[i]; }
    edge();
    const uint32_t a = runK();
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && ((read32(D4_CHCR) | read32(0x1F8010A8u)) & 0x01000000); i++) { now(); }
    if (read32(D4_CHCR) & 0x01000000) { printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR)); write32(D4_CHCR, 0); }
    if (read32(0x1F8010A8u) & 0x01000000) { printf("T2 %x\n", (unsigned)read32(0x1F8010A8u)); write32(0x1F8010A8u, 0); }
    if (PARTS & 0x2000) printf("P %c %c %d %d  %u\n", "SRNDSTM"[kTgt], "NSG"[ch], S, d, (unsigned)a);
    else if (PARTS & 0x1000) printf("M %c %d %d  %u\n", "SRN"[kTgt], w, kGap, (unsigned)a);
    else if (PARTS & 0x800) printf("L %c %d %d %d  %u\n", "NSG"[ch], kStores, w, d, (unsigned)a);
    else printf("K %c %d %d %d %d  %u\n", "NSG"[ch], S, w, warm, d, (unsigned)a);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);
}

static void mklines() {                                              /* lines 0-7: j next; nop x3. line 8: jr ra; nop. Aliases 4096 on: 0-6 j next, 7 jr ra */
    const uint32_t want = ((uint32_t)&shot + 0x800u) & 0xFF0u;       /* half a cache away from the shot's own lines */
    uint32_t a = (uint32_t)pool;
    while ((a & 0xFF0u) != want) a += 16;
    lines = (uint32_t *)a;
    for (int i = 0; i < 9; i++) {
        uint32_t *l = lines + 4 * i, *al = lines + 1024 + 4 * i;
        l[0] = i < 8 ? (0x08000000u | ((((uint32_t)(l + 4)) >> 2) & 0x03FFFFFFu)) : 0x03E00008u; l[1] = l[2] = l[3] = 0;
        if (i < 8) { al[0] = i < 7 ? (0x08000000u | ((((uint32_t)(al + 4)) >> 2) & 0x03FFFFFFu)) : 0x03E00008u; al[1] = al[2] = al[3] = 0; }
    }
}

static void trial(int ch, uint32_t d, uint32_t k, int pass) {
    setMode(0);
    write16(SPU(0x1A6), 0x1000 / 8);
    write32(D4_MADR, (uint32_t)buf & 0xFFFFFF);
    write32(D4_BCR, (1u << 16) | 16);
    setMode(0x20);                                                   /* DMA write, long before the start (the THRU path) */
    idle(2000u);
    vsa = 0x1F800010u; vgo = 0x01000201u;
    shot(d, k);                                                      /* as channel N: the shot's own lines into the cache */
    if (ch == 1) vsa = D4_CHCR;
    ((void (*)(void))(lines + 1024))();                              /* the k lines out of the cache */
    edge();
    idle(1000u);
    shot(d, k);
    clk = 0; lastT = read16(T2_COUNT);
    for (int i = 0; i < 20000 && (read32(D4_CHCR) & 0x01000000); i++) { now(); }
    const uint32_t tEnd = now();
    if (read32(D4_CHCR) & 0x01000000) {
        printf("T %x %x %x\n", (unsigned)read32(D4_CHCR), (unsigned)read32(D4_MADR), (unsigned)read32(D4_BCR));
        write32(D4_CHCR, 0);
    }
    printf("%c %c %u %u %d  %u %u %u %u\n", tagW, "NS"[ch], (unsigned)d, (unsigned)k, pass, (unsigned)(uint16_t)(rA - r0), (unsigned)(uint16_t)(rB - r0), (unsigned)(uint16_t)(rC - r0), (unsigned)tEnd);
    clk = 0; lastT = read16(T2_COUNT);
    idle(6000);                                                      /* the SPU's FIFO empties before the next trial */
}

int main() {
    printf("\ndma/dma-coldstart\n");
    printf("A DMA4 write's first block against cold line fills behind its start: W ch d k pass A B C end (three Timer 2 reads behind d cached nops and k cold lines, less t0). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00080000u);
    const uint32_t delay0 = read32(0x1F801014u);
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x184), 0); write16(SPU(0x186), 0);
    write16(SPU(0x1AC), 0x0004);
    cnt = 0xC000;
    write16(SPU(0x1AA), cnt);
    idle(200000);
    for (int i = 0; i < 16; i++) buf[i] = (uint32_t)(2 * i) | ((uint32_t)(2 * i + 1) << 16);
    mklines();
    static const uint32_t D[] = { 0, 1, 2, 3, 4, 6, 8 };
    if (PARTS & 0x2000) {                                            /* part 14: r3 900013-0's SPU read (lhu 1F801D9Ch) after the DMA4 start */
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        for (int pass = 0; pass < 2; pass++) for (int t = 3; t < 7; t++) for (int S = 0; S <= 4; S += 4) for (int d = 0; d <= 60; d += 4) for (int ch = 0; ch < 2; ch++) { kTgt = t; kGap = 0; trialK(ch, S, 0, 0, d); }
    }
    if (PARTS & 0x1000) {                                            /* part 13 (zero-reach's reading of part 10's N rows): the read behind a store in a cold line */
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        for (int pass = 0; pass < 3; pass++) for (int t = 0; t < 3; t++) for (int w = 0; w < 4; w++) for (int g = 0; g < 4; g++) { kTgt = t; kGap = g; trialK(0, 4, w, 0, 0); }
    }
    if (PARTS & 0x800) {                                             /* part 12: r3 900013-0's run of SPU stores right after the block */
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        static const int NS[5] = { 1, 2, 3, 4, 6 };
        for (int pass = 0; pass < 2; pass++) for (int ni = 0; ni < 5; ni++) for (int d = 0; d < 12; d += 2) for (int w = 0; w <= 2; w += 2) for (int ch = 0; ch < 2; ch++) { kStores = NS[ni]; trialK(ch, 4, w, 0, d); }
    }
    if (PARTS & 0x400) {                                             /* part 11 (main's ask): part 10 with a DMA2 block beside the DMA4 one */
        write32(0x1F801014u, 0x200931E1u);
        write32(0x1F801814u, 0x04000002u);                           /* GP1(04h): DMA direction CPU -> GP0 */
        write32(DPCR, read32(DPCR) | 0x00000800u);                   /* DMA2 enabled */
        idle(20000);
        static const int SS[2] = { 2, 4 };
        for (int pass = 0; pass < 2; pass++) for (int si = 0; si < 2; si++) for (int d = 0; d < 12; d++) for (int w = 0; w <= 2; w += 2) for (int ch = 0; ch < 3; ch++) trialK(ch, SS[si], w, 0, d);
    }
    if (PARTS & 0x200) {
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        static const int SS[3] = { 2, 4, 6 };
        for (int pass = 0; pass < 3; pass++) for (int si = 0; si < 3; si++) for (int d = 0; d < 12; d++) for (int w = 0; w <= 2; w += 2) for (int ch = 0; ch < 2; ch++) trialK(ch, SS[si], w, 0, d);
        for (int pass = 0; pass < 2; pass++) for (int w = 0; w <= 2; w += 2) for (int ch = 0; ch < 2; ch++) trialK(ch, 4, w, 1, 0);   /* warm: the cached reference */
    }
    if (PARTS & 0x100) {
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        for (int d = 0; d < 18; d++) for (int f = 0; f < 48; f += 4) for (int ch = 0; ch < 2; ch++) trialJ(ch, d, f);
    }
    if (PARTS & 0x80) {
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        static const int KH[5] = { 0, 2, 4, 8, 16 };
        for (int v = 0; v < 7; v++) for (int ki = 0; ki < 5; ki++) for (int ch = 0; ch < 2; ch++)
            for (int pass = 0; pass < 3; pass++) trialH(ch, v, KH[ki], pass);
    }
    if (PARTS & 0x40) {
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        static const int NG[5] = { 0, 2, 4, 8, 16 };
        for (int pre = 0; pre < 2; pre++) for (int shape = 0; shape < 3; shape++) for (int ni = 0; ni < 5; ni++) for (int ch = 0; ch < 2; ch++)
            for (int pass = 0; pass < 3; pass++) trialG(ch, pre, shape, NG[ni], pass);
    }
    if (PARTS & 0x20) {
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        for (int pre = 0; pre < 2; pre++) for (int n = 0; n <= 40; n += 2) for (int ch = 0; ch < 2; ch++)
            for (int pass = 0; pass < 2; pass++) trialF(ch, pre, n, pass);
    }
    if (PARTS & 0x10) {
        write32(0x1F801014u, 0x200931E1u);
        idle(20000);
        static const int MS[8] = { -1, 0, 1, 2, 3, 4, 6, 8 }, NE[3] = { 0, 4, 16 };
        for (int pre = 0; pre < 2; pre++) for (int mi = 0; mi < 8; mi++) for (int ni = 0; ni < 3; ni++) for (int ch = 0; ch < 2; ch++)
            for (int pass = 0; pass < 2; pass++) trialE(ch, pre, MS[mi], NE[ni], pass);
    }
    for (int dl = 0; dl < 2 && (PARTS & 0x0F); dl++) {
    write32(0x1F801014u, dl ? 0x200931E1u : 0x220931E1u);            /* the SPU's bus delay: 220931E1h (DMA timing select set), then the boot value r3's consoles read */
    tagW = dl ? 'w' : 'W'; tagM = dl ? 'm' : 'M';
    idle(20000);
    for (int ch = 0; ch < 2; ch++)
        for (int di = 0; di < 7; di++)
            for (uint32_t k = 0; k <= 4; k++)
                for (int pass = 0; pass < 3; pass++) trial(ch, D[di], k, pass);
    for (int ch = 0; ch < 2; ch++)
        for (int prev = 0; prev < 2; prev++)
            for (uint32_t p = 0; p < 8; p++)
                for (int pass = 0; pass < 3; pass++) trialM(ch, prev, p, pass);
        tagC = dl ? 'c' : 'C';
        for (int v = 0; v < 10; v++) for (int pass = 0; pass < 3; pass++) trialC(v, pass);
        tagD = dl ? 'd' : 'D';
        static const int NS[11] = { 0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32 };
        for (int pre = 0; pre < 2; pre++) for (int j = 0; j < 11; j++) for (int ch = 0; ch < 2; ch++) for (int pass = 0; pass < 2; pass++) trialD(ch, pre, NS[j], pass);
    }
    write32(0x1F801014u, delay0);
    setMode(0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-coldstart: Done.\n");
    for (;;) VSync(0);
}
