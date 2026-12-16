/*
 * dma/dma-otc-coldskip4: do DMA-register stores AFTER a DMA6 restart decide whether the next read skips the restart's hold, with the
 * line positions held fixed? (clock-map, 2026-12-16, AngryEmpath's project.)
 * WHY. The knob OTQR (experiments/clockmap/otc/mk_otqr.js: a start stored soon after the last OTC's end lets the CPU's next fill go first)
 * gains on coldskip3 but loses on dma-otc-qdicr3: there R 4 / R 5 (one DICR store after OTC B) skip on the console, and R 2 / R 3 (a DPCR
 * store, then DICR) wait. One store more also moves the read one word along its line. cold-io's OTQS (experiments/coldio/cs3/mk_otqs.js)
 * makes the line position decide coldskip3's ds = 3 rows. GPT 2026-12-16 2.2 asks for SAME-LENGTH NOP TWINS to tell such things apart.
 * WHAT IT DOES. coldskip3's cold layout (block at 0x80030000, I-cache 000h-0C0h; the stub at 0x80031800 = index 800h, warmed): lw v0, lw v1
 * (DPCR's and DICR's own values, from RAM), nop, nop; lhu t1, T2; OTC A (48 words, its own table); G nops; OTC B (the fuzzer's form, 48
 * words); THREE SLOTS, each a DMA-register store (P: sw v0, DPCR; I: sw v1, DICR, its flag bits 0, nothing acknowledged) or a nop; k nops;
 * j STUB; nop. STUB: lhu t2, T2; stores; jr ra. Every row of one G and k has the same words at the same addresses but the slots' opcodes.
 * Rows "S sss G g k k: t T idle I": sss the slots (- a nop), T = t2 - t1 (small: the read skipped B's hold), I = to CHCR6 idle after t1.
 * G 0-3 put B's store within ~20 cycles of A's end in the core, G 8-11 30-50 after it. No assertions.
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
static const char *PAT[] = { "---", "I--", "-I-", "--I", "P--", "PI-", "IP-", "PPI" };
#define NPAT 8
static const int GS[] = { 0, 1, 2, 3, 8, 9, 10, 11 };
#define NG 8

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
    for (int s = 0; s < 3; s++) CODE[i++] = pat[s] == 'P' ? 0xAC8200F0u : pat[s] == 'I' ? 0xAC8300F4u : 0;   /* sw v0, F0h(a0) / sw v1, F4h(a0) / nop */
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
    out[2] = vDpcr; out[3] = vDicr;
    ((Blk)STUBA)(&dummy[0], 0, ma, out);                      /* only the stub's line in */
    out[2] = vDpcr; out[3] = vDicr;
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
    printf("\ndma/dma-otc-coldskip4\n");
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
    printf("\ndma/dma-otc-coldskip4: Done.\n");
    for (;;) VSync(0);
}
