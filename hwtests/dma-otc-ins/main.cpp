/*
 * dma/dma-otc-ins - five OTC starts packed in the console fuzzer's form with one store between two of them: which registers does each
 * start take? (2026-12-08, the clock-map session, AngryEmpath's project.) The SCPH-7001 scoreboard's r3 case 900010-4 shrinks on the
 * console (tools/modelscore.js shrink --min-diff=30 --side=early) to five OTC starts of 21, 18, 48, 7 and 28 words with a DICR store
 * between the second and third; its verbose run: on the console the fourth start never writes its own 7-word table - warm it runs from
 * its own MADR for 48 words (the third start's BCR), cold its table is untouched - and the chain ends 64 cycles later than on this core
 * (warm 146 against 82), which takes both of the fourth start's stores. This measures the chain's end and what each start wrote, cold
 * and warm, for eight sequences.
 *
 * WHAT IT DOES. Each block built in RAM and run twice after an I-cache flush (rep 0 cold, rep 1 warm; tables A5A5A5A5h before each),
 * COP2 on, DPCR channel 6 on. 16 x D nops, a Timer 2 read (t0), the OTC forms (tables 21, 18, 48, 7, 28 words at tops 040h, 080h, 0C0h,
 * 100h, 140h words), then CHCR6 polled until Start/Busy clears (lw, and, bne), lhu Timer 2 (e). Sequences Q:
 *   0 five forms, nothing between            1 five forms, DICR store 0A39802Eh (the case's) between forms 2 and 3
 *   2 as 1, DICR store of DICR's own value   3 as 1, DPCR store of DPCR's own value
 *   4 as 1, DMA0 MADR store                  5 as 1, RAM store (kseg1)
 *   6 as 1, four forms (no fifth)            7 five forms, DICR store 0A39802Eh between forms 3 and 4
 *   Q q  c <e cold x16>  w <e warm x16>  tc <l1 .. l5 x>  tw <l1 .. l5 x>  <1 if any D's tables differ>
 * e less t0; l the words a table holds from its top down to its FFFFFFh end (0 none), x every word written anywhere. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define ISTAT 0x1F801070u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)
#define ND 16
#define NQ 8
#define NT 5

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t ramw[4] __attribute__((aligned(16)));
static const int TOP[NT] = { 0x040, 0x080, 0x0C0, 0x100, 0x140 }, LEN[NT] = { 21, 18, 48, 7, 28 };
static volatile uint32_t out[4];
static uint16_t ec[ND], ew[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24, T9 = 25 };
static const int MREG[NT] = { A0, A1, A2, A3, T2 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void li(int r, uint32_t v) { emit(LUI(r, v >> 16)); emit(ORI(r, r, v & 0xFFFF)); }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void ins(int q) {
    switch (q) {
    case 1: case 6: case 7: case 2: emit(SW(T9, 0x10F4, T0)); break;   /* DICR (T9 holds the value) */
    case 3: emit(SW(T9, 0x10F0, T0)); break;                            /* DPCR */
    case 4: emit(SW(T9, 0x1080, T0)); break;                            /* DMA0 MADR */
    case 5: emit(SW(T9, 0, T8)); break;                                 /* RAM */
    default: break;
    }
}
static void gen(int q, int d, uint32_t base, uint32_t o, uint32_t ram, uint32_t val) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, o); li(T8, ram); li(T9, val);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int i = 0; i < NT; i++) li(MREG[i], base + 4 * TOP[i]);
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    const int nf = q == 6 ? 4 : 5, at = q == 7 ? 3 : 2;
    for (int i = 0; i < nf; i++) { otc(MREG[i], LEN[i]); if (i + 1 == at) ins(q); }
    const int loop = n;                                              /* poll CHCR6 until Start/Busy clears */
    emit(LW(T6, 0x10E8, T0));
    emit(0);
    emit(AND(AT, T6, T1));
    emit(BNE(AT, 0, (uint32_t)(loop - (n + 1))));
    emit(0);
    emit(LHU(T7, 0x1120, T0));                                       /* e */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T7, 4, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static uint32_t dicrRest;
static void settle() {
    for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break;
    write32(DICR, dicrRest | 0x7F000000u);                            /* the forced IRQ flag off, every channel flag acknowledged */
    write32(ISTAT, ~0x08u);                                           /* and the DMA interrupt it raised */
}
static int len(uint32_t B, int top) {
    int k = 0;
    for (int j = 0; j <= top && j < 64; j++) {
        const uint32_t w = buf[top - j];
        if (w == PAT) break;
        k++;
        if (w == 0x00FFFFFFu || w != ((B + 4 * (top - j - 1)) & 0xFFFFFFu)) break;
    }
    return k;
}
static void tables(uint32_t B, int *l) { for (int i = 0; i < NT; i++) l[i] = len(B, TOP[i]); int x = 0; for (int i = 0; i < BW; i++) if (buf[i] != PAT) x++; l[NT] = x; }

int main() {
    printf("\ndma/dma-otc-ins\n");
    printf("Five OTC starts packed (21, 18, 48, 7, 28 words) with sequence Q's store between two; CHCR6 polled idle, Timer 2; cold and warm at 16 pre-delays D (16 nops apart): Q q  c x16  w x16  tc l1..l5 x  tw l1..l5 x  differ. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    dicrRest = dicr0 & 0x00FF7FFFu;
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, RAM = (((uint32_t)ramw) & 0x1FFFFFFFu) | 0xA0000000u;
    for (int q = 0; q < NQ; q++) {
        const uint32_t val = q == 2 ? dicrRest : q == 3 ? dp : q == 4 ? 0 : q == 5 ? 0x12345678u : 0x0A39802Eu;
        int tc[NT + 1], tw[NT + 1], differ = 0;
        for (int d = 0; d < ND; d++) {
            gen(q, d, B, (uint32_t)out, RAM, val); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t e = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
                int l[NT + 1]; tables(B, l);
                if (rep == 0) ec[d] = e; else ew[d] = e;
                int *ref = rep == 0 ? tc : tw;
                for (int i = 0; i <= NT; i++) { if (d == 0) ref[i] = l[i]; else if (l[i] != ref[i]) differ = 1; }
            }
        }
        printf("Q %d  c", q);
        for (int d = 0; d < ND; d++) printf(" %u", (unsigned)ec[d]);
        printf("  w");
        for (int d = 0; d < ND; d++) printf(" %u", (unsigned)ew[d]);
        printf("  tc");
        for (int i = 0; i <= NT; i++) printf(" %d", tc[i]);
        printf("  tw");
        for (int i = 0; i <= NT; i++) printf(" %d", tw[i]);
        printf("  %d\n", differ);
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-ins: Done.\n");
    for (;;) VSync(0);
}
