/*
 * dma/dma-otc-edge - a Timer 2 read right behind a DMA6 OTC chain, the last CHCR store queued behind the chain's hold, with or without a
 * DPCR / DICR store behind that CHCR, at G nops' delay: does the read come back at the hold's end ahead of the queued stores, or does it
 * wait out the start the queued CHCR launches? (2026-12-05, the clock-map session; r2 900008-506, lc506b P 28 -> 29.)
 *
 * WHY. lc506b (four consoles byte-identical): appending a DPCR store behind 506's last OTC form leaves the console's time at 607 and takes
 * v0.377.404's from 597 to 558 - the core's end-of-case read, sent inside the previous hold, comes back at its end ahead of the queued
 * stores (DMA_OTC_READ_FIRST, measured on the 7501-u2 with two OTCs back to back) and a cycle before the queued CHCR's start takes the
 * bus; the consoles make it wait out that start. Where is the edge?
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. Rows: N 2
 * or 3 starts in the console fuzzer's form (tables of 25, 54, 40 words), D 0 nothing / 1 a DPCR store (the same value) / 2 a DICR store
 * (0) behind the last CHCR, G 0-10 nops, lhu Timer 2 (r), 4 nops, lw CHCR6 (c), lhu Timer 2 (r2); after the block, CHCR6 polled idle.
 *   N n D d G g  t  c  t2  w1 w2 w3
 * t / t2 r / r2 less a Timer 2 read just before the first store; c CHCR6; w the words written below each table's top. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static const int TOP[3] = { 0x060, 0x0D0, 0x140 };   /* word index of each table's top, 112 words apart inside buf */
static const int LEN[3] = { 25, 54, 40 };
static volatile uint32_t out[4];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15 };
static const int MREG[3] = { A0, A1, A2 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int nn, int d, int g, uint32_t base, uint32_t o, uint32_t dpcr) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T3, o >> 16)); emit(ORI(T3, T3, o & 0xFFFF));
    for (int i = 0; i < 3; i++) { const uint32_t a = base + 4 * TOP[i]; emit(LUI(MREG[i], a >> 16)); emit(ORI(MREG[i], MREG[i], a & 0xFFFF)); }
    emit(LUI(A3, dpcr >> 16)); emit(ORI(A3, A3, dpcr & 0xFFFF));   /* the DPCR value, as the fuzzer's lui / ori / sw form loads it */
    emit(LHU(T5, 0x1120, T0));
    for (int i = 0; i < nn; i++) otc(MREG[i], LEN[i]);
    if (d == 1) emit(SW(A3, 0x10F0, T0));
    if (d == 2) emit(SW(0, 0x10F4, T0));
    for (int k = 0; k < g; k++) emit(0);
    emit(LHU(T4, 0x1120, T0));                                       /* r */
    for (int i = 0; i < 4; i++) emit(0);
    emit(LW(T6, 0x10E8, T0));                                        /* c */
    emit(LHU(T7, 0x1120, T0));                                       /* r2 */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(T6, 8, T3)); emit(SW(T7, 12, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void waitIdle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
static int count(int top) { int k = 0; for (int i = 0; i < 64; i++) { const int w = top - i; if (w >= 0 && buf[w] != PAT) k++; } return k; }

int main() {
    printf("\ndma/dma-otc-edge\n");
    printf("N OTC starts, D 0 / DPCR / DICR behind the last CHCR, G nops, then a Timer 2 read: N n D d G g  t  c  t2  w1 w2 w3. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF;
    for (int nn = 2; nn <= 3; nn++) for (int d = 0; d <= 2; d++) for (int g = 0; g <= 10; g += 2) {
        gen(nn, d, g, B, (uint32_t)out, dp); ip_flush();
        for (int rep = 0; rep < 2; rep++) { fill(); ((blk_t)CODE)(); waitIdle(); }
        const uint16_t t0 = (uint16_t)out[0];
        printf("N %d D %d G %d  %u  %08x  %u ", nn, d, g, (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)out[2], (unsigned)(uint16_t)((uint16_t)out[3] - t0));
        for (int i = 0; i < 3; i++) printf(" %d", count(TOP[i]));
        printf("\n");
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-edge: Done.\n");
    for (;;) VSync(0);
}
