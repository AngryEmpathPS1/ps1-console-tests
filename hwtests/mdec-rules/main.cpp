/*
 * mdec/mdec-rules - the MDEC and DMA0 / DMA1 where no test had the case: past an output's end, a CPU read before DMA1, a table in pieces, the
 * data-out enable, a command cut inside a block, a zero table entry, a count of 8000h, a starved decoder, the first 15 bpp block (2026-12-23, the
 * MDEC session; the owner is AngryEmpath).
 *
 * WHY. The read-through of src/psx.js (experiments/readthrough/H.md 1-7, I.md 3, 5, 6) found rules in the core that no console number stands behind.
 * Each row here is one of them, chosen because two answers print differently. The forecast, row by row: FORECAST.md beside this file.
 *
 * WHAT IT DOES. Every row starts from a reset with both tables loaded, runs twice (r1, r2), and bounds every wait. `map` lists the output buffer's
 * changed words as runs, "offset+count" in words from DMA1's MADR (8 runs at most, then the total); the buffer is 96 KB, filled with A5A5A5A5h.
 *   O  DMA1 asked for more, or in blocks of 48: words outside the picture?  done, MADR1 less its start, the status, the map
 *   P  15 bpp, one macroblock: the CPU reads n words, then DMA1 takes 32 x 3; then what the CPU can still read
 *   T  the luma table's command with DMA0 16 words, then the scale table with 32: does the scale table end?
 *   E  DMA1 waiting with the data-out enable off, then the enable
 *   K  32 words that end 10 coefficients into block k (colour 0-6, mono 0-2), the output drained: words, status
 *   Z  21 blocks, a DC under a luma table whose entry 0 is 0 and one small AC: the output's hash (dc 0: the control)
 *   W  a command with a count of 8000h, 8 words sent
 *   G  15 bpp, four macroblocks, 32 words, a gap, the rest: when output words 1, 33, 65, 97 come
 *   F  the first output block against the command's length, 15 bpp and 24: the time status bit 27 is up (a register-only delay, steps of 3 cycles)
 *   S  24 bpp, DMA1 32 x 6: when the status steps to the second block, and when DMA1 has its second block of words, at 8 and 32 words of input
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js mdec-rules --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DMA1_MADR 0x1F801090
#define DMA1_BCR  0x1F801094
#define DMA1_CHCR 0x1F801098
#define DPCR      0x1F8010F0
#define MDEC_DATA 0x1F801820
#define MDEC_STAT 0x1F801824
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)
#define BUSY 0x01000000u
#define FILL 0xA5A5A5A5u
#define OUTW (24 * 1024)

static uint32_t in[256];
static uint32_t tab[32];
static uint32_t out[OUTW] __attribute__((aligned(16)));

static void flushCache() {
    __asm__ volatile(".set push\n.set noreorder\n li $t1, 0x44\n jal 0xA0\n nop\n .set pop\n" : : : "t1", "ra", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "memory");
}
static void waitc(uint32_t c) { uint32_t acc = 0; uint16_t lt = T2; while (acc < c) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }
/* until (reg & mask) == want, at most c cycles; true = it came */
static bool waitFor(uint32_t reg, uint32_t mask, uint32_t want, uint32_t c) {
    uint32_t acc = 0; uint16_t lt = T2;
    for (;;) { if ((VR32(reg) & mask) == want) return true; const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; if (acc >= c) return false; }
}
static void feed(uint32_t v) { waitFor(MDEC_STAT, 1u << 30, 0, 20000); write32(MDEC_DATA, v); }
static void stopDma() { write32(DMA0_CHCR, VR32(DMA0_CHCR) & ~BUSY); write32(DMA1_CHCR, VR32(DMA1_CHCR) & ~BUSY); }
static void resetMdec() { stopDma(); mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void tables(bool zeroDc) {
    feed(0x40000001u);
    for (int i = 0; i < 32; i++) { uint32_t w = quant[i * 4] | (quant[i * 4 + 1] << 8) | (quant[i * 4 + 2] << 16) | ((uint32_t)quant[i * 4 + 3] << 24); if (zeroDc && !(i & 15)) w &= ~0xFFu; feed(w); }
    feed(0x60000000u);
    for (int i = 0; i < 32; i++) feed((uint16_t)idct[i * 2] | ((uint32_t)(uint16_t)idct[i * 2 + 1] << 16));
    waitFor(MDEC_STAT, 1u << 29, 0, 20000);
}
static void fresh() { resetMdec(); mdec_ctrl(0); tables(false); for (int i = 0; i < OUTW; i++) out[i] = FILL; }
/* `blocks` DC-only blocks, one word each, then FE00h to `words` */
static void dcs(int blocks, int words) { for (int i = 0; i < words; i++) in[i] = i < blocks ? (0xFE00u << 16) | (1u << 10) | ((i * 37 + 11) & 0xFF) : 0xFE00FE00u; }
static void dma0(const uint32_t *p, int words, int bs) { write32(DMA0_MADR, (uint32_t)p & 0xFFFFFF); write32(DMA0_BCR, ((words / bs) << 16) | bs); write32(DMA0_CHCR, 0x01000201); }
static void dma1(int bs, int n) { write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF); write32(DMA1_BCR, (n << 16) | bs); write32(DMA1_CHCR, 0x01000200); }
static uint32_t drain(uint32_t *first) {
    uint32_t n = 0, idle = 0; uint16_t lt = T2;
    while (idle < 25000 && n < 4000) {
        const uint16_t t = T2; idle += (uint16_t)(t - lt); lt = t;
        if (!(VR32(MDEC_STAT) & 0x80000000u)) { const uint32_t v = VR32(MDEC_DATA); if (!n && first) *first = v; n++; idle = 0; }
    }
    return n;
}
static void map() {
    int runs = 0, total = 0, last = -2, from = 0, nz = 0;
    printf(" map");
    for (int i = 0; i <= OUTW; i++) {
        const bool c = i < OUTW && ((volatile uint32_t *)out)[i] != FILL;
        if (c) { total++; if (out[i]) nz++; if (last != i - 1) from = i; last = i; }
        else if (last == i - 1 && last >= 0) { if (runs < 8) printf(" %d+%d", from, i - from); runs++; }
    }
    printf(" runs %d words %d nonzero %d\n", runs, total, nz);
}

static void rowO(int rep, int depth, int mbs, int bs, int n) {
    fresh(); dcs(6 * mbs, 32); mdec_ctrl(0x60000000u);
    dma1(bs, n); write32(MDEC_DATA, (1u << 29) | ((uint32_t)depth << 27) | 32); dma0(in, 32, 32);
    const bool ok = waitFor(DMA1_CHCR, BUSY, 0, 60000);
    const uint32_t m = (VR32(DMA1_MADR) & 0xFFFFFF) - ((uint32_t)out & 0xFFFFFF), s = VR32(MDEC_STAT);
    stopDma();
    printf("O d%d mb%d bs%dx%d r%d: %s madr +%x status %08x", depth, mbs, bs, n, rep, ok ? "done" : "WAITS", (unsigned)m, (unsigned)s); map();
}
static void rowP(int rep, int n) {
    fresh(); dcs(6, 32); mdec_ctrl(0x60000000u);
    write32(MDEC_DATA, (1u << 29) | (3u << 27) | 32); dma0(in, 32, 32);
    uint32_t sum = 0; int got = 0;
    for (; got < n; got++) { if (!waitFor(MDEC_STAT, 1u << 31, 0, 20000)) break; sum += VR32(MDEC_DATA); }
    waitc(3000);
    dma1(32, 3);
    const bool ok = waitFor(DMA1_CHCR, BUSY, 0, 40000);
    const uint32_t m = (VR32(DMA1_MADR) & 0xFFFFFF) - ((uint32_t)out & 0xFFFFFF), s = VR32(MDEC_STAT);
    stopDma();
    const uint32_t left = drain(0);
    printf("P read %d r%d: got %d sum %08x, DMA1 %s madr +%x status %08x left %u at", n, rep, got, (unsigned)sum, ok ? "done" : "WAITS", (unsigned)m, (unsigned)s, (unsigned)left);
    static const int at[8] = { 0, 4, 32, 36, 64, 68, 96, 100 };
    for (int i = 0; i < 8; i++) printf(" %08x", (unsigned)((volatile uint32_t *)out)[at[i]]);
    map();
}
static void rowT(int rep, int first) {
    resetMdec(); mdec_ctrl(0x60000000u);
    for (int i = 0; i < 32; i++) tab[i] = 0x10101010u;
    write32(MDEC_DATA, 0x40000000u); dma0(tab, first, first == 16 ? 16 : first);
    const bool a = waitFor(DMA0_CHCR, BUSY, 0, 20000); waitc(2000);
    const uint32_t s0 = VR32(MDEC_STAT);
    for (int i = 0; i < 32; i++) tab[i] = (uint16_t)idct[i * 2] | ((uint32_t)(uint16_t)idct[i * 2 + 1] << 16);
    write32(MDEC_DATA, 0x60000000u); dma0(tab, 32, 32);
    const bool b = waitFor(DMA0_CHCR, BUSY, 0, 20000); waitc(4000);
    const uint32_t s1 = VR32(MDEC_STAT);
    stopDma();
    printf("T luma %d words r%d: %s status %08x, scale 32 %s status %08x\n", first, rep, a ? "done" : "WAITS", (unsigned)s0, b ? "done" : "WAITS", (unsigned)s1);
}
static void rowE(int rep, int depth) {
    fresh(); dcs(6, 32); mdec_ctrl(0x40000000u);
    write32(MDEC_DATA, (1u << 29) | ((uint32_t)depth << 27) | 32); dma0(in, 32, 32);
    waitc(4000); dma1(32, 1); waitc(4000);
    const uint32_t s0 = VR32(MDEC_STAT), c0 = VR32(DMA1_CHCR);
    mdec_ctrl(0x60000000u);
    const bool ok = waitFor(DMA1_CHCR, BUSY, 0, 40000);
    const uint32_t s1 = VR32(MDEC_STAT);
    stopDma();
    printf("E d%d r%d: enable off %08x %s, on %s status %08x", depth, rep, (unsigned)s0, (c0 & BUSY) ? "waiting" : "done", ok ? "done" : "WAITS", (unsigned)s1); map();
}
static void rowK(int rep, int depth, int k) {
    uint16_t *h = (uint16_t *)in; int n = 0;
    fresh();
    if (!k) while (n < 53) h[n++] = 0xFE00;
    for (int b = 0; b < k; b++) { const int len = b ? 2 : 53 - 2 * (k - 1); h[n++] = (1u << 10) | (40 + 16 * b); for (int i = 0; i < len - 2; i++) h[n++] = 0; h[n++] = 0xFE00; }
    h[n++] = (1u << 10) | 200; while (n < 64) h[n++] = 0;
    write32(MDEC_DATA, (1u << 29) | ((uint32_t)depth << 27) | 32);
    for (int i = 0; i < 32; i++) feed(((volatile uint32_t *)in)[i]);
    const uint32_t words = drain(0);
    printf("K d%d k%d r%d: words %u status %08x\n", depth, k, rep, (unsigned)words, (unsigned)VR32(MDEC_STAT));
}
static void rowZ(int rep, int dc) {
    uint16_t *h = (uint16_t *)in; int n = 0;
    resetMdec(); mdec_ctrl(0); tables(true);
    for (int b = 0; b < 21; b++) { h[n++] = (1u << 10) | (dc & 0x3FF); h[n++] = (uint16_t)(((b % 5) << 10) | (3 + b)); h[n++] = 0xFE00; }
    h[n] = 0xFE00;
    write32(MDEC_DATA, (1u << 29) | (1u << 27) | 32);
    for (int k = 0; k < 32; k++) feed(((volatile uint32_t *)in)[k]);
    uint32_t v = 0, hash = 2166136261u, w = 0, idle = 0; uint16_t lt = T2;
    while (idle < 25000 && w < 1000) {
        const uint16_t t = T2; idle += (uint16_t)(t - lt); lt = t;
        if (!(VR32(MDEC_STAT) & 0x80000000u)) { v = VR32(MDEC_DATA); for (int k = 0; k < 4; k++) hash = (hash ^ ((v >> (8 * k)) & 0xFF)) * 16777619u; w++; idle = 0; }
    }
    printf("Z dc %d r%d: words %u hash %08x\n", dc, rep, (unsigned)w, (unsigned)hash);
}
static void rowW(int rep) {
    fresh(); dcs(6, 32);
    write32(MDEC_DATA, (1u << 29) | (3u << 27) | 0x8000u); waitc(1000);
    const uint32_t s0 = VR32(MDEC_STAT);
    for (int i = 0; i < 8; i++) feed(in[i]);
    const uint32_t words = drain(0);
    printf("W r%d: after the command %08x, 8 words sent: words %u status %08x\n", rep, (unsigned)s0, (unsigned)words, (unsigned)VR32(MDEC_STAT));
}
static void rowG(int rep, uint32_t gap) {
    fresh();
    /* 17 halfwords a block: DC, 15 zero ACs, FE00h; 24 blocks, FE00h to 224 words */
    uint16_t *h = (uint16_t *)in; int n = 0;
    for (int b = 0; b < 24; b++) { h[n++] = (1u << 10) | (40 + 8 * b); for (int i = 0; i < 15; i++) h[n++] = 0; h[n++] = 0xFE00; }
    while (n < 448) h[n++] = 0xFE00;
    mdec_ctrl(0x40000000u);
    uint32_t at[4] = { 0, 0, 0, 0 }, now = 0, got = 0, sent = 0, begun = 0;
    const uint16_t t0 = T2; uint16_t lt = t0;
    write32(MDEC_DATA, (1u << 29) | (3u << 27) | 224); dma0(in, 32, 32);
    while (now < 60000 && got < 97) {
        const uint16_t t = T2; now += (uint16_t)(t - lt); lt = t;
        if (!sent && now >= gap && !(VR32(DMA0_CHCR) & BUSY)) { dma0(in + 32, 192, 32); sent = 1; begun = now; }
        if (!(VR32(MDEC_STAT) & 0x80000000u)) { (void)VR32(MDEC_DATA); if (!(got & 31)) at[got >> 5] = now; got++; }
    }
    stopDma();
    printf("G gap %u r%d: rest at %u, words 1 33 65 97 at %u %u %u %u, got %u\n", (unsigned)gap, rep, (unsigned)begun, (unsigned)at[0], (unsigned)at[1], (unsigned)at[2], (unsigned)at[3], (unsigned)got);
}
static uint32_t f_s; static uint16_t f_t;
static void __attribute__((noinline)) probe(int depth, int words, uint32_t d) {
    const uint16_t t0 = T2;
    write32(MDEC_DATA, (1u << 29) | ((uint32_t)depth << 27) | (uint32_t)words);
    write32(DMA0_CHCR, 0x01000201);
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    f_s = VR32(MDEC_STAT); f_t = (uint16_t)(T2 - t0);
}
static void rowF(int rep, int depth, int words) {
    dcs(6, words); flushCache();
    resetMdec();
    /* the first delay with bit 27 up, by halving; each probe twice, the second counts; then that delay's neighbours, one by one */
    int lo = 300, hi = 1100, shots = 0; uint32_t s = 0, t = 0;
    while (lo < hi && shots < 12) {
        const int mid = (lo + hi) >> 1;
        for (int k = 0; k < 2; k++) { mdec_ctrl(0x60000000u); write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | words); probe(depth, words, mid); waitFor(DMA0_CHCR, BUSY, 0, 20000); resetMdec(); }
        if (f_s & (1u << 27)) { hi = mid; s = f_s; t = f_t; } else lo = mid + 1;
        shots++;
    }
    printf("F d%d words %d r%d: bit 27 up at %u (delay %d) status %08x, below:", depth, words, rep, (unsigned)t, lo, (unsigned)s);
    for (int j = 4; j >= -4; j--) {
        for (int k = 0; k < 2; k++) { mdec_ctrl(0x60000000u); write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | words); probe(depth, words, lo - j); waitFor(DMA0_CHCR, BUSY, 0, 20000); resetMdec(); }
        printf(" %d", (int)((f_s >> 27) & 1));
    }
    printf("\n");
}

static uint32_t f_m;
static void __attribute__((noinline)) probeS(int words, uint32_t d) {
    const uint16_t t0 = T2;
    write32(MDEC_DATA, (1u << 29) | (2u << 27) | (uint32_t)words);
    write32(DMA0_CHCR, 0x01000201); write32(DMA1_CHCR, 0x01000200);
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    f_s = VR32(MDEC_STAT); f_m = VR32(DMA1_MADR); f_t = (uint16_t)(T2 - t0);
}
/* what 0: the status names block 1, 2 or 3; what 1: MADR1 has left its start and the address it shows after 32 words (+62) */
static void rowS(int rep, int words, int what) {
    dcs(6, words); flushCache(); resetMdec();
    const uint32_t m0 = (uint32_t)out & 0xFFFFFF;
    int lo = 300, hi = 900; uint32_t t = 0, s = 0, m = 0;
    while (lo < hi) {
        const int mid = (lo + hi) >> 1;
        for (int k = 0; k < 2; k++) {
            mdec_ctrl(0x60000000u); write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | words);
            write32(DMA1_MADR, m0); write32(DMA1_BCR, (6 << 16) | 32);
            probeS(words, mid); waitFor(DMA1_CHCR, BUSY, 0, 20000); resetMdec();
        }
        const uint32_t b = (f_s >> 16) & 7, o = ((f_m & 0xFFFFFF) - m0) >> 2;
        if (what ? (o != 0 && o != 62) : (b >= 1 && b <= 3)) { hi = mid; t = f_t; s = f_s; m = o; } else lo = mid + 1;
    }
    printf("S words %d %s r%d: at %u (delay %d) status %08x madr +%u\n", words, what ? "data" : "status", rep, (unsigned)t, lo, (unsigned)s, (unsigned)m);
}

int main() {
    printf("\nmdec/mdec-rules\n");
    printf("Past an output's end, a CPU read before DMA1, tables in pieces, the enable, cut blocks, a starved decoder, the first block. No assertions.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, VR32(DPCR) | 0x88);
    for (int r = 1; r <= 2; r++) {
        rowF(r, 3, 8); rowF(r, 3, 16); rowF(r, 3, 32); rowF(r, 3, 64); rowF(r, 2, 8); rowF(r, 2, 32);
        rowS(r, 8, 0); rowS(r, 8, 1); rowS(r, 32, 0); rowS(r, 32, 1);
        rowG(r, 0); rowG(r, 4000); rowG(r, 6000);
        rowK(r, 3, 0); rowK(r, 3, 1); rowK(r, 3, 2); rowK(r, 3, 3); rowK(r, 3, 4); rowK(r, 3, 5); rowK(r, 3, 6); rowK(r, 1, 0); rowK(r, 1, 1); rowK(r, 1, 2);
        rowZ(r, 0); rowZ(r, 100); rowZ(r, -100);
        rowP(r, 0); rowP(r, 1); rowP(r, 4); rowP(r, 32); rowP(r, 40);
        rowO(r, 3, 1, 32, 5); rowO(r, 3, 1, 24, 6); rowO(r, 2, 1, 64, 5); rowO(r, 2, 4, 48, 16);
        rowE(r, 0); rowE(r, 3);
        rowT(r, 32); rowT(r, 16);
        rowW(r);
    }
    resetMdec(); mdec_ctrl(0);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-rules: Done.\n");
    for (;;) VSync(0);
}
