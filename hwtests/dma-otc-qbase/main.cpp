/*
 * dma/dma-otc-qbase - where does a read after DMA6's hold sample, with and without stores queued behind it? (2026-12-09, the clock-map
 * session, AngryEmpath's project.)
 * WHY. dma-otc-qdepth and -rdblk (five consoles alike): a Timer 2 read right after form A's OTC, form B's three stores queued behind its
 * hold, reads 62 warm; the core 72, and every read-first row is ~10 high (K1-K3 70 against 80). Whether that is the read's place after
 * the hold or what the queued stores do to A is what this separates.
 * WHAT IT DOES. Form A (MADR, BCR 48, CHCR at 1023), then S, then lhu Timer 2 (t), CHCR6 polled idle: S 0 nothing; 1 B's MADR; 2 B's MADR,
 * BCR; 3 B's three (dma-otc-rdblk R 0); 4 one DMA2 MADR store; 5 one cached RAM store; 6 one Timer 1 target store; 7, 15, 8, 9 three, four,
 * six, seven DMA2 MADR stores; 10 four nops; 11 form A of 40 words, nothing after; 12, 13 one, two DMA2 MADR stores then B's three; 14 one
 * DMA2 MADR store, four nops.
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
#define NR 16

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
static void gen(int r, int d, uint32_t base, uint32_t ob) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, ob); li(A2, base);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int q = 0; q < 16 * d; q++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    otc(TA, r == 11 ? LB : LA);
    switch (r) {
    case 1: stB(1); break;
    case 2: stB(2); break;
    case 3: stB(3); break;
    case 4: emit(SW(A2, 0x10A0, T0)); break;                         /* DMA2 MADR (channel 2 idle) */
    case 5: emit(SW(0, 400, A2)); break;                             /* cached RAM, buf[100] */
    case 6: emit(SW(0, 0x1118, T0)); break;                          /* Timer 1 target */
    case 7: for (int k = 0; k < 3; k++) emit(SW(A2, 0x10A0, T0)); break;
    case 8: for (int k = 0; k < 6; k++) emit(SW(A2, 0x10A0, T0)); break;
    case 9: for (int k = 0; k < 7; k++) emit(SW(A2, 0x10A0, T0)); break;
    case 10: for (int k = 0; k < 4; k++) emit(0); break;
    case 12: emit(SW(A2, 0x10A0, T0)); stB(3); break;                /* one filler, then B: A keeps its own registers */
    case 13: emit(SW(A2, 0x10A0, T0)); emit(SW(A2, 0x10A0, T0)); stB(3); break;
    case 14: emit(SW(A2, 0x10A0, T0)); emit(0); emit(0); emit(0); emit(0); break;
    case 15: for (int k = 0; k < 4; k++) emit(SW(A2, 0x10A0, T0)); break;
    }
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
    printf("\ndma/dma-otc-qbase\n");
    printf("form A (48 words), then S (see the source: B's stores, DMA2 MADR / RAM / Timer 1 stores, nops), Timer 2 (t), CHCR6 polled idle: R s  tc x16  tw x16  c <A,B cold>  w <A,B warm>. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); write32(DPCR, dpcr0 | 0x08000000u);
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
    printf("\ndma/dma-otc-qbase: Done.\n");
    for (;;) VSync(0);
}
