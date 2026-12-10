/*
 * dma/dma-otc-qdicr22 - with DMA6's next OTC queued behind its hold, does a read go ahead of the queue when a DICR store is queued, or
 * when the queue's head is the next OTC's CHCR6 store? (2026-12-10, the clock-map session, AngryEmpath's project.)
 * WHY. The core's read-first rule (DRN bit 1) wins dma-otc-qdepth but loses r3 900014-81 (its final Timer 2 read ahead of a queue
 * of [CHCR6, DPCR, DICR]: console ~508, off 506, on 423). Two exceptions fit both: X1, no read-first while a DICR store is queued;
 * X3, none while CHCR6 heads the queue. dma-otc-qdicr (five consoles) never met the rule; this starts from qdepth's F 0 K 2 Rd 0,
 * where the 7001's read goes ahead (warm 70; the rule 80, without it 135).
 * WHAT IT DOES. Form A (MADR, BCR 48, CHCR at 1023), stores S1, B's three (MADR, BCR 40, CHCR at 700), stores S2, lhu Timer 2 (t),
 * CHCR6 polled idle. Row r = [S1, S2] from the table in the source: p a DPCR store (its own value), i a DICR store (its own value,
 * no flag acknowledged), n a nop.
 *   R s  tc <t cold x16>  tw <t warm x16>  c <A,B cold>  w <A,B warm>
 * A value: one number when all 16 pre-delays agree, else all 16 joined by '/'. No assertions.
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
#define TA 1023
#define TB 700
#define LA 48
#define LB 40
#define NR 22
static const char *const RPRE[NR] = {"pp", "pp", "pp", "pp", "ppp", "ppp", "ii", "pi", "ip", "iii", "pp", "pp", "pp", "pp", "pp", "", "pp", "pp", "pp", "pp", "pp", "pp"};
static const char *const RPOST[NR] = {"", "i", "p", "pi", "", "i", "", "", "", "", "n", "nn", "nni", "nnnn", "nnnni", "", "nnnnp", "nnnnn", "nnnnnn", "nnnnnp", "nnnp", "nnnnnnnn"};

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t buf[BW] __attribute__((aligned(4096)));
static uint32_t ram[0x2000] __attribute__((aligned(4096)));   /* 32 KB of reads: low bits chosen inside a 4 KB page */
static volatile uint32_t out[4];
static uint16_t tc[ND], tw[ND], lc[2][ND], lw[2][ND];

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
static uint32_t ramAt(uint32_t low, uint32_t page) { return ((((uint32_t)ram & ~0xFFFu) + page * 0x1000u) | low); }
static void stB(int k) {   /* form B's stores, the first k of MADR, BCR, CHCR */
    if (k > 0) { emit(ADDIU(AT, A2, TB * 4)); emit(SW(AT, 0x10E0, T0)); }
    if (k > 1) { emit(ADDIU(AT, 0, LB)); emit(SW(AT, 0x10E4, T0)); }
    if (k > 2) { emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0)); }
}
static uint32_t vDicr, vDpcr;
static void stX(const char *q) { for (; *q; q++) { if (*q == 'p') emit(SW(T8, 0x10F0, T0)); else if (*q == 'i') emit(SW(T7, 0x10F4, T0)); else emit(0); } }
static void gen(int r, int d, uint32_t base, uint32_t ob) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, ob); li(A2, base);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    li(T7, vDicr); li(T8, vDpcr);                                    /* DICR (no flag acknowledged), DPCR, as they stand */
    for (int q = 0; q < 16 * d; q++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    otc(TA, LA);
    stX(RPRE[r]); stB(3); stX(RPOST[r]);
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
static void one(const uint16_t *v) {
    int same = 1; for (int d = 1; d < ND; d++) if (v[d] != v[0]) same = 0;
    if (same) printf("%u", (unsigned)v[0]); else for (int d = 0; d < ND; d++) printf(d ? "/%u" : "%u", (unsigned)v[d]);
}
static void lens(const char *k, uint16_t L[2][ND]) { printf("  %s ", k); one(L[0]); printf(","); one(L[1]); }

int main() {
    printf("\ndma/dma-otc-qdicr2\n");
    printf("form A (48 words), then S (see the source: stores S1, B's three, stores S2: R r = [S1, S2] in the source), Timer 2 (t), CHCR6 polled idle: R s  tc x16  tw x16  c <A,B cold>  w <A,B warm>. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); write32(DPCR, dpcr0 | 0x08000000u); vDicr = read32(DICR) & 0x00FFFFFFu; vDpcr = read32(DPCR);
    const uint32_t B = (((uint32_t)buf) & 0x1FFFFFFFu) | 0x80000000u;
    for (int r = 0; r < NR; r++) {
        for (int d = 0; d < ND; d++) {
            gen(r, d, B, (uint32_t)out); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
                if (rep == 0) tc[d] = t; else tw[d] = t;
                (rep == 0 ? lc : lw)[0][d] = lenAt(TA); (rep == 0 ? lc : lw)[1][d] = lenAt(TB);
            }
        }
        printf("R %d", r);
        row("tc", tc); row("tw", tw); lens("c", lc); lens("w", lw);
        printf("\n");
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-qdicr2: Done.\n");
    for (;;) VSync(0);
}
