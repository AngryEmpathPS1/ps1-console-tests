/*
 * dma/dma-otc-skipread - two packed OTC forms, a read, then form R and form S: does R start, and with which count?
 * (2026-12-08, the clock-map session, AngryEmpath's project.)
 * hwtests/dma-otc-chain3r V 2 P 6 on the SCPH-7001 (and V 6), warm: after OTC (5 at 77Ch), OTC (28 at 740h), lhu RAM, the form at 7E4h
 * (count 57) ran 28 words - where the core (v0.377.420, and land_orrbus) skips its start because the next form follows at once (the
 * fresh skip; dma-otc-bcrlate, four consoles, shows that skip with nothing before it). The tables overlap there; here each form has
 * its own part of the table, so each one's length reads apart: 28 could be form Q's count or a cut.
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm; the table A5A5A5A5h before each),
 * DPCR channel 6 on. 16 x D nops, Timer 2 (t0); form P (top word 1023, 5 words), form Q (top word 900, count N), the read Rd (0 none;
 * 1 lhu RAM; 2 lw DMA0 CHCR; 3 lhu RAM, lw DMA0 CHCR), form R (top word 700, count M), form S if S 1 (top word 500, 22 words), lhu
 * Timer 2 (t), CHCR6 polled until Start/Busy clears. Then each form's run length (to and with the end marker; 0 when its top word
 * was not written).
 *   Rd r N n M m S s  tc <t cold x16>  tw <t warm x16>  c <P,Q,R,S cold>  w <P,Q,R,S warm>
 * A form's lengths: one number when all 16 pre-delays agree, else all 16 joined by '/'. No assertions.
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
#define BW 1024

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t out[4];
static const int TOP[4] = { 1023, 900, 700, 500 };
static uint16_t tc[ND], tw[ND], lc[4][ND], lw[4][ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void li(int r, uint32_t v) { emit(LUI(r, v >> 16)); emit(ORI(r, r, v & 0xFFFF)); }
static void otc(int top, int nb) {   /* the console fuzzer's form: addiu at, s0, off; MADR, BCR, CHCR */
    emit(ADDIU(AT, A2, top * 4)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int rd, int nq, int mr, int sp, int d, uint32_t base, uint32_t ob) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, ob); li(A2, base);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    otc(TOP[0], 5); otc(TOP[1], nq);
    if (rd & 1) emit(LHU(V1, 0x5C, A2));                             /* lhu v1, 5Ch(s0) - r3 900014-518's */
    if (rd & 2) emit(LW(T8, 0x1088, T0));                            /* lw DMA0 CHCR */
    otc(TOP[2], mr);
    if (sp) otc(TOP[3], 22);
    emit(LHU(T4, 0x1120, T0));                                       /* t */
    const int loop = n;                                              /* poll CHCR6 until Start/Busy clears */
    emit(LW(T6, 0x10E8, T0));
    emit(0);
    emit(AND(AT, T6, T1));
    emit(BNE(AT, 0, (uint32_t)(loop - (n + 1))));
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void settle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
static uint16_t lenAt(int top) { if (buf[top] == PAT) return 0; int j = top; while (j > top - 120 && buf[j] != PAT) j--; return (uint16_t)(top - j); }
static void row(const char *k, const uint16_t *v) { printf("  %s", k); for (int d = 0; d < ND; d++) printf(" %u", (unsigned)v[d]); }
static void lens(const char *k, uint16_t L[4][ND]) {
    printf("  %s", k);
    for (int f = 0; f < 4; f++) {
        int same = 1; for (int d = 1; d < ND; d++) if (L[f][d] != L[f][0]) same = 0;
        printf(f ? "," : " ");
        if (same) printf("%u", (unsigned)L[f][0]); else for (int d = 0; d < ND; d++) printf(d ? "/%u" : "%u", (unsigned)L[f][d]);
    }
}

int main() {
    static const int NQ[2] = { 28, 12 }, MR[2] = { 57, 20 };
    printf("\ndma/dma-otc-skipread\n");
    printf("forms P (5 words), Q (N), the read Rd (0 none; 1 lhu RAM; 2 lw DMA0 CHCR; 3 both), R (M), S (22) if S 1; Timer 2 (t), CHCR6 polled idle; the lengths each form ran: Rd r N n M m S s  tc x16  tw x16  c <P,Q,R,S cold>  w <P,Q,R,S warm>. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); write32(DPCR, dpcr0 | 0x08000000u);
    const uint32_t B = (((uint32_t)buf) & 0x1FFFFFFFu) | 0x80000000u;
    for (int rd = 0; rd < 4; rd++) for (int qi = 0; qi < 2; qi++) for (int mi = 0; mi < 2; mi++) for (int sp = 0; sp < 2; sp++) {
        for (int d = 0; d < ND; d++) {
            gen(rd, NQ[qi], MR[mi], sp, d, B, (uint32_t)out); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
                if (rep == 0) tc[d] = t; else tw[d] = t;
                for (int f = 0; f < 4; f++) (rep == 0 ? lc : lw)[f][d] = lenAt(TOP[f]);
            }
        }
        printf("Rd %d N %d M %d S %d", rd, NQ[qi], MR[mi], sp);
        row("tc", tc); row("tw", tw); lens("c", lc); lens("w", lw);
        printf("\n");
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-skipread: Done.\n");
    for (;;) VSync(0);
}
