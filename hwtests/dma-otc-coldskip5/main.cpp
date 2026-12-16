/*
 * dma/dma-otc-coldskip5: is coldskip4's count rule about the DMA controller's registers, or any on-die I/O store? (clock-map, 2026-12-16,
 * AngryEmpath's project.)
 * WHY. hwtests/dma-otc-coldskip4 (7001 x3 = 7502 x3, STATUS 2026-12-16): after a DMA6 restart (OTC B stored within ~20 cycles of OTC A's
 * end), ONE DPCR or DICR store between B's CHCR6 and the CPU's next fill still lets the fill go ahead of B, and TWO do not, wherever they
 * sit. Either the fill waits for the write queue to drain (any I/O store counts, by its time) or the DMA controller's register port holds
 * the grant (only its registers count; GPT 2026-12-16 2.3 #4).
 * WHAT IT DOES. coldskip4's layout word for word (block 0x80030000, stub 0x80031800; lw v0 / lw v1 from RAM, nop, nop; lhu t1, T2; OTC A 48
 * words; G nops; OTC B; three slots; k nops; j STUB; nop), with other stores in the slots, each its register's own value:
 *   I DICR (F4h, flags 0)   M DMA2 MADR (A0h: the DMA block, not DPCR / DICR)   T Timer 1 target (118h)   K I_MASK (074h)
 *   C COM_DELAY (020h: memory control)   - nop
 * Rows "S sss G g k k: t T idle I" as in coldskip4. G 0-3, k 0-3 (coldskip4: one store skips at k 0-1, any store waits at G 2 k 3 /
 * G 3 k 2-3). No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define DMA6 0x1F8010E0u
#define IO   0x1F801000u
#define BASE 0x80030000u
#define CODE ((volatile uint32_t *)BASE)
#define STUBA 0x80031800u   /* I-cache index 800h: the block (000h-0C0h) does not evict it */
#define STUB ((volatile uint32_t *)STUBA)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t tbl[512] __attribute__((aligned(16)));
static volatile uint32_t dummy[128];
static volatile uint32_t out[4];
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }

/* the slot patterns: '-' nop, 'P' sw v0, F0h(a0) (DPCR), 'I' sw v1, F4h(a0) (DICR) */
static const char *PAT[] = { "---", "I--", "II-", "M--", "MM-", "T--", "TT-", "K--", "KK-", "C--", "CC-", "IT-", "TI-" };
#define NPAT 13
static const int GS[] = { 0, 1, 2, 3 };
#define NG 4
static uint32_t koff(char c) { return c == 'I' ? 0x0F4 : c == 'M' ? 0x0A0 : c == 'T' ? 0x118 : c == 'K' ? 0x074 : 0x020; }
static uint32_t kval(char c) { return c == 'I' ? (read32(IO + 0x0F4) & 0x00FFFFFFu) : read32(IO + koff(c)); }

/* a0 = I/O base (or dummy), a2 = MADR, a3 = out (out[2] DPCR value, out[3] DICR value) */
static void gen(const char *pat, int g, int k) {
    int i = 0;
    CODE[i++] = 0x8CE20008u;                                  /* lw v0, 8(a3)   DPCR's own value */
    CODE[i++] = 0x8CE3000Cu;                                  /* lw v1, 12(a3)  DICR's own value */
    CODE[i++] = 0; CODE[i++] = 0;
    CODE[i++] = 0x94890120u;                                  /* lhu t1, 120h(a0)   Timer 2 */
    CODE[i++] = 0x24C1FC00u;                                  /* addiu at, a2, -400h   OTC A's table */
    CODE[i++] = 0xAC8100E0u;                                  /* sw at, E0h(a0)      MADR6 */
    CODE[i++] = 0x24010030u;                                  /* addiu at, zero, 48 */
    CODE[i++] = 0xAC8100E4u;                                  /* sw at, E4h(a0)      BCR6 */
    CODE[i++] = 0x3C011100u;                                  /* lui at, 1100h */
    CODE[i++] = 0x34210002u;                                  /* ori at, at, 2 */
    CODE[i++] = 0xAC8100E8u;                                  /* sw at, E8h(a0)      CHCR6: start A */
    for (int q = 0; q < g; q++) CODE[i++] = 0;
    CODE[i++] = 0x00C00821u;                                  /* addu at, a2, zero */
    CODE[i++] = 0xAC8100E0u;                                  /* sw at, E0h(a0)      MADR6 */
    CODE[i++] = 0x24010030u;                                  /* addiu at, zero, 48 */
    CODE[i++] = 0xAC8100E4u;                                  /* sw at, E4h(a0)      BCR6 */
    CODE[i++] = 0x3C011100u;                                  /* lui at, 1100h */
    CODE[i++] = 0x34210002u;                                  /* ori at, at, 2 */
    CODE[i++] = 0xAC8100E8u;                                  /* sw at, E8h(a0)      CHCR6: start B */
    for (int s = 0; s < 3; s++) { const char c = pat[s]; CODE[i++] = c == '-' ? 0 : ((c == pat[0] ? 0xAC820000u : 0xAC830000u) | koff(c)); }   /* sw v0 (the first kind) / v1 (the other), off(a0) / nop */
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

static uint32_t vDpcr, vDicr;
static void one(int p, int g, int k) {
    const uint32_t ma = (uint32_t)&tbl[500] & 0x00FFFFFCu;
    gen(PAT[p], g, k);
    ip_flush();
    const char *pt = PAT[p]; const char c1 = pt[0] != '-' ? pt[0] : 'I', c2 = pt[1] != '-' && pt[1] != pt[0] ? pt[1] : c1;
    const uint32_t v1 = kval(c1), v2 = kval(c2);
    out[2] = v1; out[3] = v2;
    ((Blk)STUBA)(&dummy[0], 0, ma, out);                      /* only the stub's line in */
    out[2] = v1; out[3] = v2;
    waitT2(2000);
    ((Blk)BASE)((volatile uint32_t*)IO, 0, ma, out);
    const uint16_t t0 = (uint16_t)out[0];
    for (int i = 0; i < 200000 && (read32(DMA6 + 8) & 0x01000000u); i++) {}
    const uint16_t t1 = read16(T2_COUNT);
    if (read32(DMA6 + 8) & 0x01000000u) write32(DMA6 + 8, 0);
    write32(DPCR, vDpcr); write32(DICR, vDicr);
    waitT2(3000);
    printf("S %s G %d k %d: t %u idle %u\n", PAT[p], g, k, (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)(uint16_t)(t1 - t0));
}

int main() {
    printf("\ndma/dma-otc-coldskip5\n");
    printf("cold: lhu Timer 2, OTC A (48 words), G nops, the fuzzer's OTC op (48 words), three slots (P DPCR / I DICR own value, - nop), k nops, j to a warm stub's lhu Timer 2.\n");
    printf("t: cycles between the two reads (small: the second skipped the hold); idle: to CHCR6 idle. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t dp = read32(DPCR), di = read32(DICR);
    write32(DPCR, dp | 0x08000000u);
    vDpcr = read32(DPCR); vDicr = read32(DICR) & 0x00FFFFFFu;
    for (int gi = 0; gi < NG; gi++) for (int k = 0; k <= 3; k++) for (int p = 0; p < NPAT; p++) one(p, GS[gi], k);
    write32(DPCR, dp); write32(DICR, di & 0x00FFFFFFu);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-coldskip5: Done.\n");
    for (;;) VSync(0);
}
