/*
 * dma/dma-otc-chain - N DMA6 OTC starts back to back in the console fuzzer's store form, N 2-8: when a read behind the chain comes back, and
 * whether the stores queued behind the hold wait for each OTC the queue starts (2026-12-05, the clock-map session; r2 900009-505 / 900008-506).
 *
 * WHY. hwtests/dma-otc-dicr2 (four consoles identical): behind four OTCs a read returns at OTC 2's end, and a store behind them waits a whole further
 * OTC - the queue drains only while no OTC holds the bus (experiments/land_otcqe.js models it). But r2 900009-505, eight OTCs and more back to back,
 * reads on the 7001 near the old model, which lands the whole queue two cycles a store and runs each queued start at the last one's end
 * (otcAgain): land_otcqe is 164 cycles longer there. Where does the chain's cost go as N grows?
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. Rows: N 2-8 starts
 * (tables of 25, 54, 40, 20, 16, 12, 10, 8 words), with G 0 or 4 nops between the starts' forms; then lhu Timer 2 (r) at once, 4 nops, lw CHCR6 (c),
 * lhu Timer 2 (r2); after the block, CHCR6 polled idle in C.
 *   N n G g  t  c  t2  w1 ... w8
 * t / t2 r / r2 less a Timer 2 read just before the first store; c CHCR6's value; w the words written below each table's top. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static const int TOP[8] = { 0x060, 0x0D0, 0x140, 0x1B0, 0x220, 0x290, 0x300, 0x370 };   /* word index of each table's top, 112 words apart inside buf (all below 1024) */
static const int LEN[8] = { 25, 54, 40, 20, 16, 12, 10, 8 };
static volatile uint32_t out[4];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24, T9 = 25 };
static const int MREG[8] = { A0, A1, A2, A3, T1, T2, V0, V1 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form (the count as an immediate: the same length as ADDIU at, reg, 0) */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int nn, int g, uint32_t base, uint32_t o) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T3, o >> 16)); emit(ORI(T3, T3, o & 0xFFFF));
    for (int i = 0; i < 8; i++) { const uint32_t a = base + 4 * TOP[i]; emit(LUI(MREG[i], a >> 16)); emit(ORI(MREG[i], MREG[i], a & 0xFFFF)); }
    emit(LHU(T5, 0x1120, T0));
    for (int i = 0; i < nn; i++) { if (i) for (int k = 0; k < g; k++) emit(0); otc(MREG[i], LEN[i]); }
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
    printf("\ndma/dma-otc-chain\n");
    printf("N OTC starts back to back, G nops between: N n G g  t  c  t2  w1 ... w8. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF;
    for (int g = 0; g <= 4; g += 4) for (int nn = 2; nn <= 8; nn++) {
        gen(nn, g, B, (uint32_t)out); ip_flush();
        for (int rep = 0; rep < 2; rep++) { fill(); ((blk_t)CODE)(); waitIdle(); }
        const uint16_t t0 = (uint16_t)out[0];
        printf("N %d G %d  %u  %08x  %u ", nn, g, (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)out[2], (unsigned)(uint16_t)((uint16_t)out[3] - t0));
        for (int i = 0; i < 8; i++) printf(" %d", count(TOP[i]));
        printf("\n");
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-chain: Done.\n");
    for (;;) VSync(0);
}
