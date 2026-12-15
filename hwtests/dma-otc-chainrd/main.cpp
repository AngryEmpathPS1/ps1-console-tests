/*
 * dma/dma-otc-chainrd: behind a chain of L DMA6 starts in WARM code, a read k nops after the last form - when does it come back, and what does it
 * see, by the register read? (clock-map, 2026-12-15, AngryEmpath's project; main's ask after hwtests/dma-otc-coldskip).
 *
 * WHY. On r3's prefix ladder (next 627b2b6b24) the warm errors of dma.read / dma.dicr steps sit within 4 ops after an OTC (787 of 799 / 545 of 572),
 * spread over chains of 2-4+ back-to-back OTCs whose last start the core replays from its queue (DMA_OTC_QUEUE, land_otcqe, land_dmard2), no cell
 * of the ladder big enough to fit. hwtests/dma-otc-chain varies the chain's length with the read right behind it; this adds the read's distance
 * and which register it reads. STATUS (clock-map, 2026-12-15); experiments/clockmap/otc/FORECAST-chainrd.md holds each candidate's table, written
 * before the console run.
 * HARDWARE STATE (psx-spx live, dmachannels.md "CPU Operation during DMA", Rix 2026-09-29): the CPU runs on from cache during a DMA and may queue
 * up to 4 writes (RAM or I/O); any RAM or I/O read stalls it until the DMA is finished; an I/O read issued within 3 cycles of the CHCR write
 * that starts DMA6 still goes first. nocash's copy: the CPU is stopped during DMA. The SDK (ClearOTagR, TECHNOTE ORDTBL) says nothing of timing.
 * WHAT IT DOES. Warm (the block run once on RAM words first), DPCR channel 6 on. The block: lhu t1, T2; L times the fuzzer's OTC form (addiu at,
 * a2,-100h*i; sw MADR6; addiu at,0,24; sw BCR6; lui at,1100h; ori at,at,2; sw CHCR6); k nops; the read R into t2; lhu t3, T2; stores; jr ra.
 * R: T2 (the read is the clock), CHCR6, MADR6, CHCR2 (a DMA register below C0h), DICR, Timer 0 (I/O, not DMA), a RAM word.
 * READ IT. Rows "L l R r k k: t T v V idle I": T = t3 - t1 (the read and a Timer 2 read after it; for R = T2, t2 - t1 is printed as T), V the
 * value R read (hex), I cycles from t1 to CHCR6 idle. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DMA6 0x1F8010E0u
#define IO   0x1F801000u
#define CODE ((volatile uint32_t *)0x80030000)
#define BASE 0x80030000u

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t tbl[1024] __attribute__((aligned(16)));
static volatile uint32_t dummy[96];
static volatile uint32_t out[8];
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }

static const uint32_t RD[] = { 0x948A0120u, 0x8C8A00E8u, 0x8C8A00E0u, 0x8C8A00A8u, 0x8C8A00F4u, 0x948A0100u, 0x8CEA0008u };
static const char *RN[] = { "t2", "chcr6", "madr6", "chcr2", "dicr", "t0", "ram" };
static const int KS[] = { 0, 1, 2, 3, 5, 8, 12 };

/* a0 = I/O base (or dummy), a2 = the first table's MADR, a3 = out */
static void gen(int l, int r, int k) {
    int i = 0;
    CODE[i++] = 0x94890120u;                                       /* lhu t1, 120h(a0)   Timer 2 */
    for (int q = 0; q < l; q++) {
        CODE[i++] = 0x24C10000u | ((uint32_t)(-0x100 * q) & 0xFFFFu);  /* addiu at, a2, -100h*q */
        CODE[i++] = 0xAC8100E0u;                                   /* sw at, E0h(a0)      MADR6 */
        CODE[i++] = 0x24010018u;                                   /* addiu at, zero, 24 */
        CODE[i++] = 0xAC8100E4u;                                   /* sw at, E4h(a0)      BCR6 */
        CODE[i++] = 0x3C011100u;                                   /* lui at, 1100h */
        CODE[i++] = 0x34210002u;                                   /* ori at, at, 2 */
        CODE[i++] = 0xAC8100E8u;                                   /* sw at, E8h(a0)      CHCR6: a start */
    }
    for (int q = 0; q < k; q++) CODE[i++] = 0;
    CODE[i++] = RD[r];                                             /* the read R into t2 */
    CODE[i++] = 0x948B0120u;                                       /* lhu t3, 120h(a0)   Timer 2 after it */
    CODE[i++] = 0xACE90000u;                                       /* sw t1, 0(a3) */
    CODE[i++] = 0xACEA0004u;                                       /* sw t2, 4(a3) */
    CODE[i++] = 0xACEB000Cu;                                       /* sw t3, 12(a3) */
    CODE[i++] = 0x03E00008u; CODE[i++] = 0;                        /* jr ra; nop */
    for (int q = 0; q < 8; q++) CODE[i++] = 0;
}
typedef void (*Blk)(volatile uint32_t*, uint32_t, uint32_t, volatile uint32_t*);

static void one(int l, int r, int k) {
    const uint32_t ma = (uint32_t)&tbl[1000] & 0x00FFFFFCu;
    gen(l, r, KS[k]);
    ip_flush();
    out[2] = 0x12345678u;
    ((Blk)BASE)(&dummy[0], 0, ma, out);                            /* the block's lines in, on RAM words */
    waitT2(2000);
    ((Blk)BASE)((volatile uint32_t*)IO, 0, ma, out);
    const uint16_t t0 = (uint16_t)out[0];
    for (int i = 0; i < 200000 && (read32(DMA6 + 8) & 0x01000000u); i++) {}
    const uint16_t t1 = read16(T2_COUNT);
    if (read32(DMA6 + 8) & 0x01000000u) write32(DMA6 + 8, 0);
    waitT2(3000);
    const uint16_t tt = r == 0 ? (uint16_t)((uint16_t)out[1] - t0) : (uint16_t)((uint16_t)out[3] - t0);
    printf("L %d R %s k %d: t %u v %08x idle %u\n", l, RN[r], KS[k], (unsigned)tt, (unsigned)out[1], (unsigned)(uint16_t)(t1 - t0));
}

int main() {
    printf("\ndma/dma-otc-chainrd\n");
    printf("Warm: lhu Timer 2, L DMA6 starts (24 words each) in the fuzzer's form, k nops, a read R, lhu Timer 2. t: to the read (R = T2) or\n");
    printf("to the Timer 2 read after it; v: what R read; idle: to CHCR6 idle. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t dp = read32(DPCR);
    write32(DPCR, dp | 0x08000000u);
    for (int l = 1; l <= 5; l++) for (int r = 0; r < 7; r++) for (int k = 0; k < 7; k++) one(l, r, k);
    write32(DPCR, dp);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-chainrd: Done.\n");
    for (;;) VSync(0);
}
