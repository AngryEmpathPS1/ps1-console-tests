/*
 * dma/dma-otc-take - three OTC starts packed back to back (the r3 scoreboard's 900012-47 chain): which of OTC 3's register stores does OTC 2's
 * start take, after which reads? (2026-12-07, the clock-map session, AngryEmpath's project.) hwtests/dma-otc-s0b on three consoles alike: behind
 * N 3 S 0, a DMA0 MADR read (read first) then Timer 2, CHCR6, Timer 2 reads CHCR6 41 cycles later than with no MADR read (186 against 145), the
 * tables the same (0 60 20); with two MADR reads the third table holds 60 words, not 20. Read as: after a read first, OTC 2's start takes neither
 * of OTC 3's MADR / BCR stores (it runs 60 words again, +40), and after two reads it takes the MADR only. This measures the chain's end and the
 * tables for eight sequences after the forms.
 *
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. 16 x D nops,
 * a Timer 2 read (t0), three OTC starts in the console fuzzer's form with no nops between (57, 60, 20 words; tables at 050h, 0A0h, 0F0h words),
 * then the sequence Q:
 *   0 nothing                        1 lw DMA0 MADR                    2 lw DMA0 MADR, lhu Timer 2 (dma-otc-s0b's P 1)
 *   3 lw DMA0 MADR twice             4 lw DMA0 MADR, 4 nops            5 lw DMA0 MADR, lw RAM (kseg1)
 *   6 lw DMA0 MADR, sw RAM (kseg1)   7 lhu Timer 2 alone
 * then CHCR6 polled until Start/Busy clears (lw, and, bne: about 8 cycles a turn), lhu Timer 2 (e).
 *   Q q  e <16 values, D 0 ... 15>  w <w1 w2 w3 at D 0> <1 if any D's tables differ>
 * e less t0; w the words each table holds below its top (A5A5A5A5h replaced). No assertions.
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
#define NQ 8

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t ramw[4] __attribute__((aligned(16)));
static const int TOP[3] = { 0x050, 0x0A0, 0x0F0 }, LEN[3] = { 57, 60, 20 };
static volatile uint32_t out[5];
static uint16_t ev[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16, S1 = 17 };
static const int MREG[3] = { A0, A1, A2 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int q, int d, uint32_t base, uint32_t o, uint32_t ram) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T3, o >> 16)); emit(ORI(T3, T3, o & 0xFFFF));
    emit(LUI(V1, ram >> 16)); emit(ORI(V1, V1, ram & 0xFFFF));
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int i = 0; i < 3; i++) { const uint32_t a = base + 4 * TOP[i]; emit(LUI(MREG[i], a >> 16)); emit(ORI(MREG[i], MREG[i], a & 0xFFFF)); }
    emit(ADDIU(V0, 0, 0));
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    for (int i = 0; i < 3; i++) otc(MREG[i], LEN[i]);
    switch (q) {
    case 1: emit(LW(V0, 0x1080, T0)); break;
    case 2: emit(LW(V0, 0x1080, T0)); emit(LHU(T4, 0x1120, T0)); break;
    case 3: emit(LW(V0, 0x1080, T0)); emit(LW(T4, 0x1080, T0)); break;
    case 4: emit(LW(V0, 0x1080, T0)); for (int i = 0; i < 4; i++) emit(0); break;
    case 5: emit(LW(V0, 0x1080, T0)); emit(LW(T4, 0, V1)); break;
    case 6: emit(LW(V0, 0x1080, T0)); emit(SW(T5, 0, V1)); break;
    case 7: emit(LHU(T4, 0x1120, T0)); break;
    default: break;
    }
    const int loop = n;                                              /* poll CHCR6 until Start/Busy clears */
    emit(LW(T6, 0x10E8, T0));
    emit(0);
    emit(AND(AT, T6, T1));
    emit(BNE(AT, 0, (uint32_t)(loop - (n + 1))));
    emit(0);
    emit(LHU(T7, 0x1120, T0));                                       /* e */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T7, 4, T3)); emit(SW(V0, 8, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void waitIdle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
static int count(int top) { int k = 0; for (int i = 0; i < 64; i++) { const int w = top - i; if (w >= 0 && buf[w] != PAT) k++; } return k; }

int main() {
    printf("\ndma/dma-otc-take\n");
    printf("Three OTC starts packed (57, 60, 20 words), then sequence Q, CHCR6 polled idle, Timer 2; each at 16 pre-delays D (16 nops apart): Q q  e x16  w w1 w2 w3 differ. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, RAM = (((uint32_t)ramw) & 0x1FFFFFFFu) | 0xA0000000u;
    for (int q = 0; q < NQ; q++) {
        int w0[3] = { 0, 0, 0 }, differ = 0;
        for (int d = 0; d < ND; d++) {
            gen(q, d, B, (uint32_t)out, RAM); ip_flush();
            for (int rep = 0; rep < 2; rep++) { fill(); ((blk_t)CODE)(); waitIdle(); }
            ev[d] = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
            for (int i = 0; i < 3; i++) { const int k = count(TOP[i]); if (d == 0) w0[i] = k; else if (k != w0[i]) differ = 1; }
        }
        printf("Q %d  e", q);
        for (int d = 0; d < ND; d++) printf(" %u", (unsigned)ev[d]);
        printf("  w %d %d %d %d\n", w0[0], w0[1], w0[2], differ);
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-take: Done.\n");
    for (;;) VSync(0);
}
