/*
 * dma/dma-otc-chainst: behind a warm chain of DMA6 starts, is the console's extra time per queued start paid per store the queue lands or per
 * start? (clock-map, 2026-12-15, AngryEmpath's project).
 * WHY. hwtests/dma-otc-chainrd (7001 x3, 7502 x3): CHCR6 / DICR reads behind L starts of 24 words come back at 45 / 80 / 115 / 150 / 185 -
 * 35 a start - where the core gives 31-32 (dma-otc-chain, N 2-8, and coldskip3's warm idle say the same). One knob per single cause fitted
 * neither test (DMA_OTC_QUEUE_STEP 3, DMA_OTC_TAKE 11). STATUS (clock-map, 2026-12-15, dma-otc-chainrd); experiments/clockmap/otc/FORECAST-chainst.md.
 * WHAT IT DOES. Warm: the block at 0x80030400 (I-cache 400h-4B0h; at 200h and 600h the C code run between the passes evicted it - checked in the core's
 * I-cache at every pass) run once on RAM words, then twice measured. DPCR channel 6 on. MADR6 / BCR6 set to the table and 24 words before the
 * block. The block: lhu t1, T2; L forms; the read R; lhu t3, T2; stores; jr ra. Forms F:
 *   full   MADR, BCR, CHCR (the fuzzer's form, 3 stores)     bc   BCR, CHCR (2)     mc   MADR, CHCR (2)     c   CHCR only (1)
 * Every form starts 24 words at the same table (MADR and BCR stored with the values they hold). R: CHCR6 (waits for the whole chain) or T2.
 * Rows "F f L l R r: t T1 T2 idle I1 I2": two measured passes (the second proves the first was warm), t = t3 - t1 (R = T2: t2 - t1).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DMA6 0x1F8010E0u
#define IO   0x1F801000u
#define BASE 0x80030400u
#define CODE ((volatile uint32_t *)BASE)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t tbl[256] __attribute__((aligned(16)));
static volatile uint32_t dummy[96];
static volatile uint32_t out[8];
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static const char *FN[] = { "full", "bc", "mc", "c" };
static const char *RN[] = { "chcr6", "t2" };

/* a0 = I/O base (or dummy), a2 = MADR, a3 = out */
static void gen(int f, int l, int r) {
    int i = 0;
    CODE[i++] = 0x94890120u;                                       /* lhu t1, 120h(a0)   Timer 2 */
    for (int q = 0; q < l; q++) {
        if (f == 0 || f == 2) { CODE[i++] = 0x00C00821u; CODE[i++] = 0xAC8100E0u; }   /* addu at, a2, zero; sw at, E0h(a0)  MADR6 */
        if (f == 0 || f == 1) { CODE[i++] = 0x24010018u; CODE[i++] = 0xAC8100E4u; }   /* addiu at, zero, 24; sw at, E4h(a0)  BCR6 */
        CODE[i++] = 0x3C011100u; CODE[i++] = 0x34210002u; CODE[i++] = 0xAC8100E8u;   /* lui at, 1100h; ori at, at, 2; sw at, E8h(a0)  CHCR6 */
    }
    CODE[i++] = r == 0 ? 0x8C8A00E8u : 0x948A0120u;                /* lw t2, E8h(a0)  CHCR6  /  lhu t2, 120h(a0)  Timer 2 */
    CODE[i++] = 0x948B0120u;                                       /* lhu t3, 120h(a0)   Timer 2 after it */
    CODE[i++] = 0xACE90000u; CODE[i++] = 0xACEA0004u; CODE[i++] = 0xACEB000Cu;   /* sw t1, 0(a3); sw t2, 4(a3); sw t3, 12(a3) */
    CODE[i++] = 0x03E00008u; CODE[i++] = 0;                        /* jr ra; nop */
    for (int q = 0; q < 8; q++) CODE[i++] = 0;
}
typedef void (*Blk)(volatile uint32_t*, uint32_t, uint32_t, volatile uint32_t*);

static uint16_t pass(int r, uint32_t ma, uint16_t *idle) {
    write32(DMA6 + 0, ma); write32(DMA6 + 4, 24);
    waitT2(500);
    ((Blk)BASE)((volatile uint32_t*)IO, 0, ma, out);
    const uint16_t t0 = (uint16_t)out[0];
    for (int i = 0; i < 200000 && (read32(DMA6 + 8) & 0x01000000u); i++) {}
    *idle = (uint16_t)(read16(T2_COUNT) - t0);
    if (read32(DMA6 + 8) & 0x01000000u) write32(DMA6 + 8, 0);
    waitT2(3000);
    return r == 1 ? (uint16_t)((uint16_t)out[1] - t0) : (uint16_t)((uint16_t)out[3] - t0);
}

static void one(int f, int l, int r) {
    const uint32_t ma = (uint32_t)&tbl[200] & 0x00FFFFFCu;
    gen(f, l, r);
    ip_flush();
    ((Blk)BASE)(&dummy[0], 0, ma, out);                            /* the block's lines in, on RAM words */
    uint16_t i1, i2;
    const uint16_t t1 = pass(r, ma, &i1);
    const uint16_t t2 = pass(r, ma, &i2);
    printf("F %s L %d R %s: t %u %u idle %u %u\n", FN[f], l, RN[r], (unsigned)t1, (unsigned)t2, (unsigned)i1, (unsigned)i2);
}

int main() {
    printf("\ndma/dma-otc-chainst\n");
    printf("Warm: lhu Timer 2, L DMA6 starts of 24 words (forms full / bc / mc / c), a read R (CHCR6 or Timer 2), lhu Timer 2. Two measured\n");
    printf("passes a row. t: to the read (R = T2) or to the Timer 2 read after it; idle: to CHCR6 idle. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t dp = read32(DPCR);
    write32(DPCR, dp | 0x08000000u);
    for (int f = 0; f < 4; f++) for (int l = 1; l <= 5; l++) for (int r = 0; r < 2; r++) one(f, l, r);
    write32(DPCR, dp);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-chainst: Done.\n");
    for (;;) VSync(0);
}
