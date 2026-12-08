/*
 * dma/dma-otc-rdq - does a DMA register read sent while the CPU's stores wait behind a running OTC read the value it just stored, or the old
 * one? (2026-12-08, the clock-map session, AngryEmpath's project.)
 * The SCPH-7001 scoreboard's r3 case 900014-307 (a CD case: OTC of 35 words, then a CHCR3 poll and MADR3 / BCR3 / CHCR3 stored, then
 * another CHCR3 poll): a core where the first poll goes first (inside the fresh start's skip, dma-otc-ramrd3) queues the three stores
 * behind the OTC, and its second poll then reads first, ahead of them, finding CHCR3 idle - the case then starts its second transfer on
 * top of the first and one is lost (warm 864; NEXT 1629; the 7001 1828). hwtests/dma-otc-rfirst / ramrd3 found register reads first
 * with the queued stores all DMA6's; none read a register whose own store waits. This does, on DMA0's MADR / BCR (no channel starts).
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm), DPCR channel 6 on. Before t0, MADR0 =
 * 00ABCDE0h, BCR0 = 00010008h, MADR1 = 00777770h stored directly (no OTC running). 16 x D nops, Timer 2 (t0), then the shape Q:
 *   0 OTC (59 words), lw MADR0 (in the skip), sw MADR0 = 00123450h, lw MADR0 -> v      the read of the register whose store waits
 *   1 the same, the last read lw MADR1 -> v                                           another channel's register (rfirst's case)
 *   2 the same, the last read lw BCR0 -> v                                            the same channel, another register
 *   3 OTC (59 words), sw MADR0 = 00123450h, lw MADR0 -> v                             no read in the skip first
 *   4 OTC (59 words), lw MADR0, sw MADR0 = 00123450h, sw BCR0 = 00020004h, lw MADR0 -> v   two stores waiting
 *   5 OTC 1 (30 words), OTC 2 (63 words), sw MADR0 = 00123450h, lw MADR0 -> v           the fuzzer's packed form
 *   6 900014-307's poll on DMA0: OTC (35 words), nop, lw CHCR0, 4 nops, MADR0 = 00123450h, BCR0 = 00020004h, CHCR0 = 00000200h (no
 *     start; 00000201h before t0), nop, lw CHCR0 -> v                                   the register stored last
 *   7 the same, both reads of MADR0                                                    the register stored first
 * then lhu Timer 2 (t), CHCR6 polled until Start/Busy clears, lhu Timer 2 (e), and MADR0 / BCR0 read once more (after).
 *   Q q  tc <t cold x16>  tw <t warm x16>  ew <e warm x16>  vc <v cold, D 0>  vw <v warm, D 0>  aw <MADR0 after> <BCR0 after>  <1 if any D's v differs>
 * t, e less t0. v: 00ABCDE0 / 00777770 / 00010008 / 00000201 = the old value, 00123450 / 00020004 / 00000200 = the stored one. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define MADR0 0x1F801080u
#define BCR0 0x1F801084u
#define MADR1 0x1F801090u
#define CODE ((volatile uint32_t *)0x80030000)
#define ND 16
#define NQ 8
#define CHCR0 0x1F801088u

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static const int TOP[2] = { 0x040, 0x080 };
static volatile uint32_t out[4];
static uint16_t tc[ND], tw[ND], ew[ND];
static uint32_t vv[ND][2];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24, T9 = 25 };
static const int MREG[2] = { A0, A1 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void li(int r, uint32_t v) { emit(LUI(r, v >> 16)); emit(ORI(r, r, v & 0xFFFF)); }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int q, int d, uint32_t base, uint32_t o) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, o); li(A2, 0x00123450u); li(A3, 0x00020004u);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int i = 0; i < 2; i++) li(MREG[i], base + 4 * TOP[i]);
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    switch (q) {
    case 0: otc(A0, 59); emit(LW(V0, 0x1080, T0)); emit(SW(A2, 0x1080, T0)); emit(LW(T9, 0x1080, T0)); break;
    case 1: otc(A0, 59); emit(LW(V0, 0x1080, T0)); emit(SW(A2, 0x1080, T0)); emit(LW(T9, 0x1090, T0)); break;
    case 2: otc(A0, 59); emit(LW(V0, 0x1080, T0)); emit(SW(A2, 0x1080, T0)); emit(LW(T9, 0x1084, T0)); break;
    case 3: otc(A0, 59); emit(SW(A2, 0x1080, T0)); emit(LW(T9, 0x1080, T0)); break;
    case 4: otc(A0, 59); emit(LW(V0, 0x1080, T0)); emit(SW(A2, 0x1080, T0)); emit(SW(A3, 0x1084, T0)); emit(LW(T9, 0x1080, T0)); break;
    case 5: otc(A0, 30); otc(A1, 63); emit(SW(A2, 0x1080, T0)); emit(LW(T9, 0x1080, T0)); break;
    default:   /* 900014-307's poll: OTC 35, an ALU op, the read, four ops, MADR / BCR / CHCR stored, an ALU op, the read again */
        otc(A0, 35); emit(0); emit(LW(V0, q == 6 ? 0x1088 : 0x1080, T0)); emit(0); emit(0); emit(0); emit(0);
        emit(ADDIU(AT, A2, 0)); emit(SW(AT, 0x1080, T0)); emit(LUI(AT, 0x0002)); emit(ORI(AT, AT, 0x0004)); emit(SW(AT, 0x1084, T0));
        emit(LUI(AT, 0)); emit(ORI(AT, AT, 0x0200)); emit(SW(AT, 0x1088, T0)); emit(0); emit(LW(T9, q == 6 ? 0x1088 : 0x1080, T0)); break;
    }
    emit(LHU(T4, 0x1120, T0));                                       /* t */
    const int loop = n;                                              /* poll CHCR6 until Start/Busy clears */
    emit(LW(T6, 0x10E8, T0));
    emit(0);
    emit(AND(AT, T6, T1));
    emit(BNE(AT, 0, (uint32_t)(loop - (n + 1))));
    emit(0);
    emit(LHU(T7, 0x1120, T0));                                       /* e */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(T7, 8, T3)); emit(SW(T9, 12, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void settle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
static void row(const char *k, const uint16_t *v) { printf("  %s", k); for (int d = 0; d < ND; d++) printf(" %u", (unsigned)v[d]); }

int main() {
    printf("\ndma/dma-otc-rdq\n");
    printf("shape Q (0 OTC, lw MADR0, sw MADR0, lw MADR0; 1 .. lw MADR1; 2 .. lw BCR0; 3 OTC, sw MADR0, lw MADR0; 4 two stores waiting; 5 packed OTCs, sw, lw MADR0; 6 307 poll, CHCR0; 7 307 poll, MADR0), Timer 2 (t), CHCR6 polled idle, Timer 2 (e); at 16 pre-delays D: Q q  tc x16  tw x16  ew x16  vc  vw  aw MADR0 BCR0  differ. Old 00ABCDE0 / 00777770 / 00010008 / 00000201, stored 00123450 / 00020004 / 00000200. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t m0 = read32(MADR0), b0 = read32(BCR0), m1 = read32(MADR1), c0 = read32(CHCR0);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF;
    for (int q = 0; q < NQ; q++) {
        int differ = 0; uint32_t am = 0, ab = 0;
        for (int d = 0; d < ND; d++) {
            gen(q, d, B, (uint32_t)out); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                write32(MADR0, 0x00ABCDE0u); write32(BCR0, 0x00010008u); write32(MADR1, 0x00777770u); write32(CHCR0, 0x00000201u);
                ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]), e = (uint16_t)((uint16_t)out[2] - (uint16_t)out[0]);
                if (rep == 0) tc[d] = t; else { tw[d] = t; ew[d] = e; }
                vv[d][rep] = out[3];
                if (rep == 1 && d == 0) { am = read32(MADR0); ab = read32(BCR0); }
                if (d > 0 && vv[d][rep] != vv[0][rep]) differ = 1;
            }
        }
        printf("Q %d", q);
        row("tc", tc); row("tw", tw); row("ew", ew);
        printf("  vc %08x  vw %08x  aw %08x %08x  %d\n", (unsigned)vv[0][0], (unsigned)vv[0][1], (unsigned)am, (unsigned)ab, differ);
    }
    write32(MADR0, m0); write32(BCR0, b0); write32(MADR1, m1); write32(CHCR0, c0 & ~0x11000000u);
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-rdq: Done.\n");
    for (;;) VSync(0);
}
