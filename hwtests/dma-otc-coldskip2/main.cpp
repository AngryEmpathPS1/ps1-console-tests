/*
 * dma/dma-otc-coldskip2: does a Timer 2 read a few cycles behind a DMA6 start made from COLD code skip the transfer's hold, and does
 * a read just before the start decide it? (clock-map, 2026-12-15).
 *
 * WHY. The r3 prefix ladder's dma.otc steps (|3,592| on next 627b2b6b24) are one edge: the rung's closing Timer 2 read lands 1-5
 * cycles after an OTC start the fuzzer's op makes from cold code, and DMA_OTC_FRESH_SKIP (hwtests/dma-otc-skip, WARM code) lets it
 * go first or not. The 7001 is deterministic there (r3's six runs of every seed: spread 0) but the core's cycles do not separate its
 * skips from its waits; the op before the OTC does in part - where the core skips 2 cycles after the start the console skips 49 of
 * 49 unless that op is a DMA-register read (then it waits 6 of 12). experiments/clockmap/otc/endcls.js; STATUS (clock-map, 2026-12-15).
 * THE BLOCK (line-aligned, run COLD: the I-cache flushed, only the stub's lines warmed), the fuzzer's OTC op word for word:
 *   W nops; lhu t1, T2; P; addu at,a2,0; sw at,MADR6; addiu at,0,48; sw at,BCR6; lui at,1100h; ori at,at,2; sw at,CHCR6 (the start);
 *   k nops; j STUB; nop.     STUB (warm): lhu t2, T2; sw t1; sw t2; jr ra; nop.
 * P: none, an ALU op, a RAM read, a read of CHCR2 / MADR6 / DPCR / DICR (DMA registers), of Timer 0's count (I/O, not DMA).
 * SHAPES BEFORE THE RUN. Core (DMA_OTC_FRESH_SKIP from the start, the CHCR store held to its landing): the read skips when it is
 * within 5 cycles of the start - a function of W and k only, P moving it only by the cycles P takes (P = DMA register like P = Timer 0).
 * Candidate D: a DMA-register read just before makes the start's read wait at k where P = none / ALU / RAM / Timer 0 skips.
 * A skip reads t ~ 40-60 (the cold fetches alone), a wait t + ~50 (the 48-word transfer's rest).
 * READ IT. Rows "P p W w k k: t T idle I": T Timer 2 from the block's first read to the stub's, I to CHCR6 idle. No assertions.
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
#define STUBA 0x80031800u   /* I-cache index 800h: the block (000h-04Ch) never evicts it (coldskip's 0x80031000 shared index 000h with the block's first line) */
#define STUB ((volatile uint32_t *)STUBA)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t tbl[256] __attribute__((aligned(16)));
static volatile uint32_t dummy[128];
static volatile uint32_t out[4];
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }

/* P kinds: 0 none, 1 alu (addiu t5,zero,1), 2 RAM read (lw t5,0(a3)), else an I/O read lw t5,P(a0) at that offset */
static const uint32_t PK[] = { 0, 1, 2, 0x088, 0x0E0, 0x0F0, 0x0F4, 0x100 };
static const char *PN[] = { "none", "alu", "ram", "chcr2", "madr6", "dpcr", "dicr", "t0" };

/* a0 = I/O base (or dummy), a2 = MADR, a3 = out */
static void gen(int w, int p, int k) {
    int i = 0;
    for (int q = 0; q < w; q++) CODE[i++] = 0;
    CODE[i++] = 0x94890120u;                                  /* lhu t1, 120h(a0)   Timer 2 */
    if (p == 1) CODE[i++] = 0x240D0001u;                      /* addiu t5, zero, 1 */
    else if (p == 2) CODE[i++] = 0x8CED0000u;                 /* lw t5, 0(a3)        RAM */
    else if (p > 2) CODE[i++] = 0x8C8D0000u | PK[p];          /* lw t5, P(a0)        I/O */
    CODE[i++] = 0x00C00821u;                                  /* addu at, a2, zero */
    CODE[i++] = 0xAC8100E0u;                                  /* sw at, E0h(a0)      MADR6 */
    CODE[i++] = 0x24010030u;                                  /* addiu at, zero, 48 */
    CODE[i++] = 0xAC8100E4u;                                  /* sw at, E4h(a0)      BCR6 */
    CODE[i++] = 0x3C011100u;                                  /* lui at, 1100h */
    CODE[i++] = 0x34210002u;                                  /* ori at, at, 2 */
    CODE[i++] = 0xAC8100E8u;                                  /* sw at, E8h(a0)      CHCR6: the start */
    for (int q = 0; q < k; q++) CODE[i++] = 0;
    CODE[i++] = 0x08000000u | ((STUBA >> 2) & 0x03FFFFFFu);   /* j STUB */
    CODE[i++] = 0;
    for (int q = 0; q < 8; q++) CODE[i++] = 0;
    STUB[0] = 0x948A0120u;                                    /* lhu t2, 120h(a0)   Timer 2 after it */
    STUB[1] = 0xACE90000u;                                    /* sw t1, 0(a3) */
    STUB[2] = 0xACEA0004u;                                    /* sw t2, 4(a3) */
    STUB[3] = 0x03E00008u; STUB[4] = 0;                       /* jr ra; nop */
    for (int q = 5; q < 12; q++) STUB[q] = 0;
}
typedef void (*Blk)(volatile uint32_t*, uint32_t, uint32_t, volatile uint32_t*);

static void one(int p, int w, int k) {
    const uint32_t ma = (uint32_t)&tbl[200] & 0x00FFFFFCu;
    gen(w, p, k);
    ip_flush();
    ((Blk)STUBA)(&dummy[0], 0, ma, out);                      /* only the stub's line in */
    waitT2(2000);
    ((Blk)BASE)((volatile uint32_t*)IO, 0, ma, out);
    const uint16_t t0 = (uint16_t)out[0];
    for (int i = 0; i < 200000 && (read32(DMA6 + 8) & 0x01000000u); i++) {}
    const uint16_t t1 = read16(T2_COUNT);
    if (read32(DMA6 + 8) & 0x01000000u) write32(DMA6 + 8, 0);
    waitT2(3000);
    printf("P %s W %d k %d: t %u idle %u\n", PN[p], w, k, (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)(uint16_t)(t1 - t0));
}

int main() {
    printf("\ndma/dma-otc-coldskip2\n");
    printf("Cold: W nops, lhu Timer 2, P, the fuzzer's OTC op (a 48-word DMA6 start), k nops, j to a warm stub's lhu Timer 2.\n");
    printf("t: cycles between the two reads (small: the second skipped the hold); idle: to CHCR6 idle. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t dp = read32(DPCR);
    write32(DPCR, dp | 0x08000000u);
    for (int p = 0; p < 8; p++) for (int w = 0; w < 4; w++) for (int k = 0; k <= 5; k++) one(p, w, k);
    write32(DPCR, dp);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-coldskip2: Done.\n");
    for (;;) VSync(0);
}
