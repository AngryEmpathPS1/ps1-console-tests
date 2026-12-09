/*
 * dma/dma-otc-rdblk2 - after DMA6's hold, do kseg1 reads wait behind the queued stores always, or only by address? (2026-12-09, the clock-map
 * session, AngryEmpath's project.)
 * WHY. hwtests/dma-otc-rdblk (five consoles alike): kuseg / kseg0 reads go ahead of form B's queued stores (1F8010E0h-E8h) unless they fall in
 * the same 64-byte block (DMA4 CHCR, DMA6 MADR wait), RAM at low bits 0E8h / 0C8h included; but kseg1 RAM at low bits 0E8h and ROM BFC000E8h
 * wait. Both of those had low bits 0E8h. This reads kseg1 at other addresses, and kseg0 / kuseg aliases of ROM and I/O.
 * WHAT IT DOES. As dma-otc-rdblk, R: 0 none; 1-3 kseg1 RAM low bits 0A8h / 0E8h / 100h; 4 kseg1 I_STAT; 5 kseg1 DMA2 CHCR; 6 kseg1 DMA4 CHCR;
 * 7, 8 kseg1 ROM BFC000A8h / BFC000E8h; 9, 10 kseg0 ROM 9FC000A8h / 9FC000E8h; 11 kseg0 I_STAT; 12 kseg0 DMA4 CHCR; 13 kuseg RAM low bits
 * 0E8h; 14 kseg0 RAM, the same word; 15 kuseg I_STAT. Every read an lw.
 *   R r  tc <t cold x16>  tw <t warm x16>  c <A,B cold>  w <A,B warm>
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
static uint32_t addrOf(int r) {
    const uint32_t k1 = 0xA0000000u, k0 = 0x80000000u;
    switch (r) {
    case 1: return (ramAt(0x0A8, 1) & 0x1FFFFFFFu) | k1;   /* kseg1 RAM, low bits 0A8h */
    case 2: return (ramAt(0x0E8, 1) & 0x1FFFFFFFu) | k1;   /* kseg1 RAM, low bits 0E8h (rdblk R 12) */
    case 3: return (ramAt(0x100, 1) & 0x1FFFFFFFu) | k1;   /* kseg1 RAM, low bits 100h */
    case 4: return 0xBF801070u;                            /* kseg1 I_STAT */
    case 5: return 0xBF8010A8u;                            /* kseg1 DMA2 CHCR */
    case 6: return 0xBF8010C8u;                            /* kseg1 DMA4 CHCR */
    case 7: return 0xBFC000A8u;                            /* kseg1 ROM, low bits 0A8h */
    case 8: return 0xBFC000E8u;                            /* kseg1 ROM, low bits 0E8h (rdblk R 13) */
    case 9: return 0x9FC000A8u;                            /* kseg0 ROM 0A8h */
    case 10: return 0x9FC000E8u;                           /* kseg0 ROM 0E8h */
    case 11: return 0x9F801070u;                           /* kseg0 I_STAT */
    case 12: return 0x9F8010C8u;                           /* kseg0 DMA4 CHCR */
    case 13: return ramAt(0x0E8, 2) & 0x1FFFFFFFu;         /* kuseg RAM, low bits 0E8h */
    case 14: return (ramAt(0x0E8, 2) & 0x1FFFFFFFu) | k0;  /* kseg0 RAM, the same word */
    case 15: return 0x1F801070u;                           /* kuseg I_STAT (rdblk R 3) */
    }
    return 0;
}
static void gen(int r, int d, uint32_t base, uint32_t ob) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, ob); li(A2, base);
    if (r) li(T2, addrOf(r));
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int q = 0; q < 16 * d; q++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    otc(TA, LA);
    otc(TB, LB);
    if (r) emit(LW(T8, 0, T2));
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
    printf("\ndma/dma-otc-rdblk2\n");
    printf("form A (48 words), form B's stores (40), the read R (kseg1 / kseg0 / kuseg RAM, ROM and I/O: see the source); Timer 2 (t), CHCR6 polled idle: R r  tc x16  tw x16  c <A,B cold>  w <A,B warm>. No assertions.\n\n");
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
    printf("\ndma/dma-otc-rdblk2: Done.\n");
    for (;;) VSync(0);
}
