/*
 * mdec/mdec-dmathru - does the CPU run cached code through a DMA0 / DMA1 block, as it does through DMA4, DMA6 and GPU blocks?
 * (2026-12-11, the MDEC session, from console-fuzzer-3's pm6-440 reading; the owner is AngryEmpath)
 *
 * WHY. fuzz-3, pm6 on v0.377.440 pair 5's input-only arm: DMA0 of 32 padded words, then 64 cached ALU instructions, then the case's
 * end: the console 382, the same as its control; this core 414 = control + 32. This core holds the CPU for a DMA0 / DMA1 block; it
 * lets it run through DMA4 writes (land_sputhru, hwtests/dma-through), DMA6 (dma-rates) and GPU uploads.
 *
 * WHAT IT DOES. Per row a Timer 2 read (t0), the channel's CHCR store, K cached nops, a Timer 2 read (A), then Busy polled to its end
 * (E). Each (row, K) twice running, the second printed (its code cached; the first fills the lines).
 *   N  nothing started (a CHCR store to DMA0 with Start clear)
 *   T  the table command 40000001h by the CPU, then DMA0: one block of 32 quant words (SyncMode 1)
 *   D  a 4 bpp decode command of 32 padded words by the CPU, then DMA0: one block of 32 (pm6 pair 5's input)
 *   O  that decode run to its end with DMA1 off (its 32 output words waiting), then DMA1: one block of 32 words to RAM
 * K = 0, 8, 16, 24, 32, 40, 48, 64, 96.
 * READ IT LIKE THIS. A needs the bus, so A is never before the block's end. A CPU that runs through the block: A = K + c until K passes
 * the block, A - N's A flat at 0 beyond it. A CPU held for the block: A - N's A = the block's length at every K. No assertions.
 * THE RULE: run it here first: `node hwtests/run.js mdec-dmathru --raw`.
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
#define MDEC_STAT 0x1F801824
#define T2 ((volatile uint16_t *)0x1F801120u)

static uint32_t in[32];
static uint32_t tbl[32];
static uint32_t out[64];

static void resetMdec() {
    mdec_ctrl(1u << 31);
    read32(MDEC_STAT); read32(MDEC_STAT); read32(MDEC_STAT);
    mdec_ctrl(0x60000000u);
}
static void stopAll() {
    write32(DMA0_CHCR, read32(DMA0_CHCR) & ~0x01000000u);
    write32(DMA1_CHCR, read32(DMA1_CHCR) & ~0x01000000u);
}
static void build() {
    uint16_t *hw = (uint16_t *)in;
    int h = 0;
    for (int b = 0; b < 4; b++) { hw[h++] = (1 << 10) | ((b * 37 + 11) & 0xFF); hw[h++] = 0xFE00; }
    for (int w = h / 2; w < 32; w++) in[w] = 0xFE00FE00;
    for (int i = 0; i < 32; i++) tbl[i] = 0x01010101u * ((i & 7) + 1);
}

struct Res { uint16_t a, e; };
static volatile uint32_t g_chcr, g_val;   /* the CHCR address and value the timed code stores */

/* the timed shot: t0, the store, K nops, A; E after Busy clears (bounded) */
template <int K> static void __attribute__((noinline, aligned(32))) shot(Res &r) {
    volatile uint32_t *c = (volatile uint32_t *)g_chcr;
    const uint32_t v = g_val;
    const uint16_t s = *T2;
    *c = v;
    __asm__ volatile(".set noreorder\n.rept %0\nnop\n.endr\n.set reorder" : : "i"(K) : "memory");
    const uint16_t a = *T2;
    for (uint32_t n = 0; (*c & 0x01000000) && n < 20000; n++) { }
    const uint16_t e = *T2;
    r.a = (uint16_t)(a - s); r.e = (uint16_t)(e - s);
}
typedef void (*Fn)(Res &);
static const int KS[9] = { 0, 8, 16, 24, 32, 40, 48, 64, 96 };
static const Fn FN[9] = { shot<0>, shot<8>, shot<16>, shot<24>, shot<32>, shot<40>, shot<48>, shot<64>, shot<96> };

static void prepare(int row) {
    stopAll();
    resetMdec();
    for (int i = 0; i < 64; i++) out[i] = 0;
    switch (row) {
        case 0: g_chcr = DMA0_CHCR; g_val = 0x00000201; break;
        case 1:
            write32(MDEC_CMD, 0x40000001u);
            write32(DMA0_MADR, (uint32_t)tbl & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | 32);
            g_chcr = DMA0_CHCR; g_val = 0x01000201; break;
        case 2:
            write32(MDEC_CMD, (1u << 29) | (0u << 27) | 32);
            write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | 32);
            g_chcr = DMA0_CHCR; g_val = 0x01000201; break;
        case 3: {
            write32(MDEC_CMD, (1u << 29) | (0u << 27) | 32);
            write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF); write32(DMA0_BCR, (1 << 16) | 32);
            write32(DMA0_CHCR, 0x01000201);
            for (uint32_t n = 0; (read32(DMA0_CHCR) & 0x01000000) && n < 20000; n++) { }
            const uint16_t t = *T2; while ((uint16_t)(*T2 - t) < 4000) { }   /* the decode's 4 blocks out (2,500 cycles) */
            write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF); write32(DMA1_BCR, (1 << 16) | 32);
            g_chcr = DMA1_CHCR; g_val = 0x01000200; break;
        }
    }
}

int main() {
    printf("\nmdec/mdec-dmathru\n");
    printf("A Timer 2 read K cached nops after a DMA0 / DMA1 CHCR store: A (cycles from t0) and E (Busy seen clear). Rows N nothing,\n");
    printf("T table words, D decode words (DMA0), O 32 output words (DMA1). The second of two runs. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    build();
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    write32(DPCR, read32(DPCR) | 0x88);
    static const char NAMES[] = "NTDO";
    for (int rep = 0; rep < 2; rep++)
        for (int row = 0; row < 4; row++) {
            printf("%c%d:", NAMES[row], rep);
            for (int k = 0; k < 9; k++) {
                Res r;
                prepare(row); FN[k](r);
                prepare(row); FN[k](r);
                printf(" K%d %u/%u", KS[k], r.a, r.e);
            }
            printf("\n");
        }
    stopAll();
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-dmathru: Done.\n");
    for (;;) VSync(0);
}
