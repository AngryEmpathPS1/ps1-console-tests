/*
 * dma/dma-otc-s0b - dma-otc-s0's packed OTC forms over sixteen refresh phases (2026-12-07, the clock-map session, AngryEmpath's project).
 * dma-otc-s0 printed one number a row, and on this core three of its P 0 rows were a DRAM refresh landing inside OTC 1's hold (+10) where the
 * consoles' refresh fell elsewhere: a draw, not the model. This runs every row at sixteen pre-delays D (16 nops apart, over the 256-cycle
 * refresh period) so a refresh shows as a second value, and the rows with the stores queued CHCR-first (S 0) can be read apart from it.
 *
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. 16 x D nops, a
 * Timer 2 read (t0), N OTC starts in the console fuzzer's form (N 2: 57 then 60 words; N 3: 57, 60, 20), S nops between the forms, then P:
 * 0 lhu Timer 2 at once; 1 lw DMA0 MADR, lhu Timer 2; 2 lw DMA0 MADR twice, lhu Timer 2; then 4 nops, lw CHCR6 (c), lhu Timer 2 (t2).
 *   N n S s P p  t <16 values, D 0 ... 15>  t2 <16 values>  c <OR of the 16> <AND of the 16>  w <w1 w2 w3 at D 0> <1 if any D's differ>
 * t / t2 less t0; c CHCR6; w the words each table holds below its top (A5A5A5A5h replaced). No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)
#define ND 16

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static const int TOP[3] = { 0x050, 0x0A0, 0x0F0 }, LEN[3] = { 57, 60, 20 };
static volatile uint32_t out[5];
static uint16_t tv[ND], t2v[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16 };
static const int MREG[3] = { A0, A1, A2 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int N, int s, int p, int d, uint32_t base, uint32_t o) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T3, o >> 16)); emit(ORI(T3, T3, o & 0xFFFF));
    for (int i = 0; i < N; i++) { const uint32_t a = base + 4 * TOP[i]; emit(LUI(MREG[i], a >> 16)); emit(ORI(MREG[i], MREG[i], a & 0xFFFF)); }
    emit(ADDIU(S0, 0, 0));
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));
    for (int i = 0; i < N; i++) { otc(MREG[i], LEN[i]); if (i < N - 1) for (int k = 0; k < s; k++) emit(0); }
    for (int k = 0; k < p; k++) emit(LW(S0, 0x1080, T0));            /* DMA0 MADR */
    emit(LHU(T4, 0x1120, T0));                                       /* t */
    for (int i = 0; i < 4; i++) emit(0);
    emit(LW(T6, 0x10E8, T0));                                        /* c */
    emit(LHU(T7, 0x1120, T0));                                       /* t2 */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(T6, 8, T3)); emit(SW(T7, 12, T3)); emit(SW(S0, 16, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void waitIdle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
static int count(int top) { int k = 0; for (int i = 0; i < 64; i++) { const int w = top - i; if (w >= 0 && buf[w] != PAT) k++; } return k; }

int main() {
    printf("\ndma/dma-otc-s0b\n");
    printf("N OTC starts (57, 60, 20 words), S nops between, P DMA0 MADR reads then Timer 2, then CHCR6, Timer 2; each at 16 pre-delays D (16 nops apart): N n S s P p  t x16  t2 x16  c OR AND  w w1 w2 w3 differ. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF;
    static const int SS[3] = { 0, 1, 3 };
    for (int N = 2; N <= 3; N++) for (int si = 0; si < 3; si++) for (int p = 0; p <= 2; p++) {
        const int s = SS[si];
        uint32_t cor = 0, cand = 0xFFFFFFFFu; int w0[3] = { 0, 0, 0 }, differ = 0;
        for (int d = 0; d < ND; d++) {
            gen(N, s, p, d, B, (uint32_t)out); ip_flush();
            for (int rep = 0; rep < 2; rep++) { fill(); ((blk_t)CODE)(); waitIdle(); }
            const uint16_t t0 = (uint16_t)out[0];
            tv[d] = (uint16_t)((uint16_t)out[1] - t0); t2v[d] = (uint16_t)((uint16_t)out[3] - t0);
            cor |= out[2]; cand &= out[2];
            for (int i = 0; i < 3; i++) { const int k = count(TOP[i]); if (d == 0) w0[i] = k; else if (k != w0[i]) differ = 1; }
        }
        printf("N %d S %d P %d  t", N, s, p);
        for (int d = 0; d < ND; d++) printf(" %u", (unsigned)tv[d]);
        printf("  t2");
        for (int d = 0; d < ND; d++) printf(" %u", (unsigned)t2v[d]);
        printf("  c %08x %08x  w %d %d %d %d\n", (unsigned)cor, (unsigned)cand, w0[0], w0[1], w0[2], differ);
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-s0b: Done.\n");
    for (;;) VSync(0);
}
