/*
 * dma/dma-otc-rdblk - which reads wait behind stores queued behind a DMA6 hold: the read's own 64-byte block, or its low address bits?
 * (2026-12-09, the clock-map session, AngryEmpath's project.)
 * WHY. hwtests/dma-otc-qdepth (five consoles alike): after a DMA6 hold a read of Timer 2, DMA2 CHCR or cached RAM is served ahead of the
 * stores queued behind the hold, a read of CHCR6 (its own store queued) waits. hwtests/dma-otc-rfreg (four consoles): channels 0-3 (080h-0BFh)
 * read first, channels 4-6, DPCR, DICR (0C0h-0FFh) wait - a split at address bit 6. One reading: a read waits when a queued store sits in its
 * 64-byte block (the queued stores are 0E0h-0E8h). Then every other I/O read and every RAM read goes first; if the compare uses only the low
 * address bits, RAM / ROM / other I/O at an address whose low bits are 0C0h-0FFh waits too.
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm; the table A5A5A5A5h first), DPCR channel 6
 * on. 16 x D nops, Timer 2 (t0); form A (top word 1023, 48 words); form B's three stores (top word 700, 40 words); the read R; lhu Timer 2 (t);
 * CHCR6 polled idle. R: 0 none; 1 lw DMA2 CHCR (1F8010A8h); 2 lw DMA4 CHCR (1F8010C8h); 3 lw I_STAT (1F801070h); 4 lhu Timer 0 count
 * (1F801100h); 5 lw GPUSTAT (1F801814h); 6 lw MDEC status (1F801824h); 7 lhu SPUSTAT (1F801DAEh); 8 lw RAM at low bits 0E8h of a 4 KB page;
 * 9 lw RAM at low bits 0C8h; 10 lw RAM at low bits 0A8h; 11 lw RAM at 0E8h of a 64 KB block (phys 0x1100E8 region); 12 lw kseg1 RAM, low
 * bits 0E8h; 13 lw BIOS ROM BFC000E8h; 14 lw scratchpad 1F8000E8h; 15 lw 1F8000E8h + 1000h's low bits through EXP1? no - lw DMA6 MADR (1F8010E0h).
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
    switch (r) {
    case 1: return 0x1F8010A8u; case 2: return 0x1F8010C8u; case 3: return 0x1F801070u; case 4: return 0x1F801100u;
    case 5: return 0x1F801814u; case 6: return 0x1F801824u; case 7: return 0x1F801DAEu;
    case 8: return ramAt(0x0E8, 1); case 9: return ramAt(0x0C8, 1); case 10: return ramAt(0x0A8, 1);
    case 11: { uint32_t a = ramAt(0x0E8, 2); return a; }
    case 12: return (ramAt(0x0E8, 3) & 0x1FFFFFFFu) | 0xA0000000u;
    case 13: return 0xBFC000E8u; case 14: return 0x1F8000E8u; case 15: return 0x1F8010E0u;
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
    if (r) emit((r == 4 || r == 7) ? LHU(T8, 0, T2) : LW(T8, 0, T2));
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
    printf("\ndma/dma-otc-rdblk\n");
    printf("form A (48 words), form B's stores (40), the read R (0 none; 1 DMA2 CHCR; 2 DMA4 CHCR; 3 I_STAT; 4 T0 count; 5 GPUSTAT; 6 MDEC status; 7 SPUSTAT; 8-10 RAM low bits 0E8h/0C8h/0A8h; 11 RAM 0E8h another page; 12 kseg1 RAM 0E8h; 13 ROM BFC000E8h; 14 scratchpad 0E8h; 15 DMA6 MADR); Timer 2 (t), CHCR6 polled idle: R r  tc x16  tw x16  c <A,B cold>  w <A,B warm>. No assertions.\n\n");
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
    printf("\ndma/dma-otc-rdblk: Done.\n");
    for (;;) VSync(0);
}
