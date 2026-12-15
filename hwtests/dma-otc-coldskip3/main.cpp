/*
 * dma/dma-otc-coldskip3: does a Timer 2 read a few cycles behind a DMA6 start made from COLD code skip the transfer's hold when ANOTHER DMA6
 * start ran just before it? (clock-map, 2026-12-15, AngryEmpath's project; cold-io's request: the r3 ladder's OTC skip/wait edge is |3,270| of
 * |3,564| in steps with an earlier OTC in the case, and coldskip / coldskip2 measured only the fresh start; experiments/coldio/csk/FORECAST.md).
 * WHAT IT DOES. coldskip2's layout (cold block at 0x80030000, the stub at 0x80031800 = I-cache index 800h, warmed; the block spans 000h-0F0h),
 * with a FIRST OTC start in the fuzzer's form in front of the measured one: W nops; lhu t1, T2; P (none / alu); OTC A (n1 words, its own table);
 * G nops; OTC B (48 words, the fuzzer's form word for word); k nops; j STUB; nop. STUB: lhu t2, T2; stores; jr ra.
 * Section C (cold, as above; P none): n1 48 and 4, G 0-15 one nop at a time, W 0 / 2, k 0-5. In this core the refill of B's line waits for
 *   A's transfer, so B lands a constant 6-25 cycles after A's end whatever n1 is (1-32 tried). C asks whether the console ties B to A's end too.
 * Section H (the whole block warm, run once on RAM words first; P none, W 0, n1 48): G 36-72 walks B's CHCR store across A's end one cycle a nop
 *   (cold-io: r3's earlier-OTC steps miss in both signs at 5-16 words between the stores, a knife-edge).
 * Rows "C|H n n1 G g W w k k: t T idle I": T = t2 - t1 (small: the stub's read skipped B's hold), I = to CHCR6 idle after t1. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DMA6 0x1F8010E0u
#define IO   0x1F801000u
static uint32_t BASE = 0x80030000u;   /* section H: 0x80030200 (I-cache 200h-380h; the C code run between the warm pass and the measured one sits at 140h-19Fh) */
#define CODE ((volatile uint32_t *)BASE)
#define STUBA 0x80031800u   /* I-cache index 800h: neither block (C: 000h-0B0h, H: 200h-380h) evicts it (coldskip's 0x80031000 shared index 000h with the block's first line) */
#define STUB ((volatile uint32_t *)STUBA)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t tbl[512] __attribute__((aligned(16)));
static volatile uint32_t dummy[128];
static volatile uint32_t out[4];
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }

/* P kinds: 0 none, 1 alu (addiu t5,zero,1), 2 RAM read (lw t5,0(a3)), else an I/O read lw t5,P(a0) at that offset */
static const uint32_t PK[] = { 0, 1, 2, 0x088, 0x0E0, 0x0F0, 0x0F4, 0x100 };
static const char *PN[] = { "none", "alu", "ram", "chcr2", "madr6", "dpcr", "dicr", "t0" };

/* a0 = I/O base (or dummy), a2 = MADR, a3 = out */
static int NA[1], GA[1];
static void gen(int w, int p, int k, int a) {
    int i = 0;
    for (int q = 0; q < w; q++) CODE[i++] = 0;
    CODE[i++] = 0x94890120u;                                  /* lhu t1, 120h(a0)   Timer 2 */
    if (p == 1) CODE[i++] = 0x240D0001u;                      /* addiu t5, zero, 1 */
    else if (p == 2) CODE[i++] = 0x8CED0000u;                 /* lw t5, 0(a3)        RAM */
    else if (p > 2) CODE[i++] = 0x8C8D0000u | PK[p];          /* lw t5, P(a0)        I/O */
    CODE[i++] = 0x24C1FC00u;                                  /* addiu at, a2, -400h   OTC A's table */
    CODE[i++] = 0xAC8100E0u;                                  /* sw at, E0h(a0)      MADR6 */
    CODE[i++] = 0x24010000u | (uint32_t)NA[a];                /* addiu at, zero, n1 */
    CODE[i++] = 0xAC8100E4u;                                  /* sw at, E4h(a0)      BCR6 */
    CODE[i++] = 0x3C011100u;                                  /* lui at, 1100h */
    CODE[i++] = 0x34210002u;                                  /* ori at, at, 2 */
    CODE[i++] = 0xAC8100E8u;                                  /* sw at, E8h(a0)      CHCR6: start A */
    for (int q = 0; q < GA[a]; q++) CODE[i++] = 0;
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

static void one(int p, int w, int k, int a, int warm) {
    BASE = warm ? 0x80030200u : 0x80030000u;
    const uint32_t ma = (uint32_t)&tbl[500] & 0x00FFFFFCu;
    gen(w, p, k, a);
    ip_flush();
    if (warm) { ((Blk)BASE)(&dummy[0], 0, ma, out); }   /* section H: the whole block in first, on RAM words */
    ((Blk)STUBA)(&dummy[0], 0, ma, out);                      /* only the stub's line in */
    waitT2(2000);
    ((Blk)BASE)((volatile uint32_t*)IO, 0, ma, out);
    const uint16_t t0 = (uint16_t)out[0];
    for (int i = 0; i < 200000 && (read32(DMA6 + 8) & 0x01000000u); i++) {}
    const uint16_t t1 = read16(T2_COUNT);
    if (read32(DMA6 + 8) & 0x01000000u) write32(DMA6 + 8, 0);
    waitT2(3000);
    printf("%s n %d G %d W %d k %d: t %u idle %u\n", warm ? "H" : "C", NA[a], GA[a], w, k, (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)(uint16_t)(t1 - t0));
}

int main() {
    printf("\ndma/dma-otc-coldskip3\n");
    printf("C: cold; H: warm. W nops, lhu Timer 2, OTC A (n1 words), G nops, the fuzzer's OTC op (48 words), k nops, j to a warm stub's lhu Timer 2.\n");
    printf("t: cycles between the two reads (small: the second skipped the hold); idle: to CHCR6 idle. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t dp = read32(DPCR);
    write32(DPCR, dp | 0x08000000u);
    for (int n = 0; n < 2; n++) for (int g = 0; g < 16; g++) for (int w = 0; w < 4; w += 2) for (int k = 0; k <= 5; k++) { NA[0] = n ? 4 : 48; GA[0] = g; one(0, w, k, 0, 0); }
    for (int g = 36; g <= 72; g++) for (int k = 0; k <= 5; k++) { NA[0] = 48; GA[0] = g; one(0, 0, k, 0, 1); }
    write32(DPCR, dp);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-coldskip3: Done.\n");
    for (;;) VSync(0);
}
