/*
 * dma/dma-otc-dicr2 - how long a store to another DMA register waits behind a chain of DMA6 OTC starts: by the chain's depth, by the register,
 * and by the gap before it (2026-12-05, the clock-map session; dma-otc-dicr's Q 3 and r2 900008-506 / 900007-507).
 *
 * WHY. dma-otc-dicr (four consoles identical): behind three OTCs a DICR store waits +61 and a DPCR store +51 over no store; every core waits 69 for
 * both. r2 900008-506 (OTC x3, DICR) and 900007-507 (OTC x4, DPCR) wait ~70 / ~50 more on the 7001 than on the cores. One depth and one gap can't
 * say what the wait counts from (the chain's end, the queue's replay, the register) - this sweeps them.
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. Rows:
 *   N 2-4 OTC starts back to back in the console fuzzer's store form (25, 54, 40, 20 words), then K 0 / 8 nops, then store X:
 *   0 none, 1 DICR (its own value, no flag acknowledged), 2 DPCR (its own value), 3 DMA2 MADR (its own value; a register of an idle channel);
 * then lhu Timer 2 (r) at once, 4 nops, lw CHCR6 (c), lhu Timer 2 (r2).
 *   N n K k X x  t  c  t2  w1 w2 w3 w4
 * t / t2 r / r2 less a Timer 2 read just before OTC 1's first store; c CHCR6's value; w the words written below each table's top. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define D2MADR 0x1F8010A0u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 768
static uint32_t buf[BW] __attribute__((aligned(1024)));
#define T1TOP 0x900
#define T2TOP 0x500
#define T3TOP 0xB00
#define T4TOP 0x300
static volatile uint32_t out[4];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24, T9 = 25 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otcR(int ma, int nbReg, int nbImm) {   /* the console fuzzer's form; the count from a register, or an immediate when nbReg < 0 */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(nbReg >= 0 ? ADDIU(AT, nbReg, 0) : ADDIU(AT, 0, nbImm)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void li(int r, uint32_t v) { emit(LUI(AT, v >> 16)); emit(ORI(r, AT, v & 0xFFFF)); }
static void gen(int nn, int k, int x, uint32_t a3, uint32_t a4, uint32_t o, uint32_t dpcr, uint32_t dicr, uint32_t m2) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T1, a3 >> 16)); emit(ORI(T1, T1, a3 & 0xFFFF)); emit(ADDIU(T2, 0, 40));
    emit(LUI(T3, o >> 16)); emit(ORI(T3, T3, o & 0xFFFF));
    li(V1, a4); li(T8, dpcr); li(T9, dicr); li(V0, m2);
    emit(LHU(T5, 0x1120, T0));
    otcR(A0, A1, 0);
    otcR(A2, A3, 0);
    if (nn >= 3) otcR(T1, T2, 0);
    if (nn >= 4) otcR(V1, -1, 20);
    for (int i = 0; i < k; i++) emit(0);
    if (x == 1) emit(SW(T9, 0x10F4, T0));
    if (x == 2) emit(SW(T8, 0x10F0, T0));
    if (x == 3) emit(SW(V0, 0x10A0, T0));
    emit(LHU(T4, 0x1120, T0));                                       /* r */
    for (int i = 0; i < 4; i++) emit(0);
    emit(LW(T6, 0x10E8, T0));                                        /* c */
    emit(LHU(T7, 0x1120, T0));                                       /* r2 */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(T6, 8, T3)); emit(SW(T7, 12, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef uint32_t (*blk_t)(uint32_t, uint32_t, uint32_t, uint32_t);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void waitIdle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
static int count(int topByte) { int k = 0; for (int i = 0; i < 64; i++) { const int w = (topByte >> 2) - i; if (w >= 0 && buf[w] != PAT) k++; } return k; }

int main() {
    printf("\ndma/dma-otc-dicr2\n");
    printf("A DICR / DPCR / DMA2 MADR store behind N OTC starts and K nops: N n K k X x  t  c  t2  w1 w2 w3 w4. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR), madr2 = read32(D2MADR); write32(DPCR, dpcr0 | 0x08000000u);
    const uint32_t dp = dpcr0 | 0x08000000u, di = dicr0 & 0x00FFFFFFu;   /* the same values back: DMA6 on; no DICR flag acknowledged, bit 31 read-only */
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, A1 = B + T1TOP, A2 = B + T2TOP, A3 = B + T3TOP, A4 = B + T4TOP;
    for (int nn = 2; nn <= 4; nn++) for (int k = 0; k <= 8; k += 8) for (int x = 0; x < 4; x++) {
        gen(nn, k, x, A3, A4, (uint32_t)out, dp, di, madr2); ip_flush();
        for (int rep = 0; rep < 2; rep++) { fill(); ((blk_t)CODE)(A1, 25, A2, 54); waitIdle(); }
        const uint16_t t0 = (uint16_t)out[0];
        printf("N %d K %d X %d  %u  %08x  %u  %d %d %d %d\n", nn, k, x, (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)out[2],
               (unsigned)(uint16_t)((uint16_t)out[3] - t0), count(T1TOP), count(T2TOP), count(T3TOP), count(T4TOP));
    }
    write32(D2MADR, madr2); write32(DICR, di); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-dicr2: Done.\n");
    for (;;) VSync(0);
}
