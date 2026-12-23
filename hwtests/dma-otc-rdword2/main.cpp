/*
 * dma/dma-otc-rdword2 - where does a cold Timer 2 read go that passes a held OTC start store, by its word in the line and by the store's
 * place in the write queue? (2026-12-22, the cold-io session, AngryEmpath's project; with clock-map's CDW6.)
 *
 * THIS ONE, after dma-otc-rdword (SCPH-7502 = 7501-u2): there every core was ~3 fast on rows where all agreed, and nothing said whether that was
 * the lead-in. So: a control (S 0: the same CHCR6 store without Start/Busy, no transfer), the lead-in stores before t0, and Q to 3.
 * WHY. land_cdw6's read side. Read off the consoles' logs of eight dma-otc programs (experiments/coldio/rside/rwantscore.js), such a read
 * comes back at once at word 0 and 6 / 5 / 4 cycles later at words 1 / 2 / 3: either 3 after the next line's miss, or 1 after the store's
 * own slot. Those programs pair each word with one slot, so no log tells the two apart. This moves them one at a time.
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm). 16 x D nops, OTC MADR and BCR stores (47
 * words), 16 nops, Timer 2 (t0) at word 0, 7 nops and more to place what follows, Q more BCR stores back to back (the same value), the CHCR6 store (S 1 11000002h, S 0 00000002h),
 * B nops, lhu Timer 2 (t) at word W of its line, 9 nops (straight code: the next line's fill is coming), CHCR6 polled until Start/Busy clears.
 *   S s W w B b Q q  tc <t cold x16>  tw <t warm x16>      t less t0. No assertions.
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
static volatile uint32_t out[4];
static uint16_t tc[ND], tw[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LBU(rt, off, rs) I(0x24, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24, T9 = 25 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void li(int r, uint32_t v) { emit(LUI(r, v >> 16)); emit(ORI(r, r, v & 0xFFFF)); }
static void gen(int s, int w, int b, int q, int d, uint32_t base, uint32_t o) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, o); li(A0, base + 4 * 0x040); li(V0, s ? 0x11000002u : 0x00000002u);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    emit(ADDIU(A3, 0, 47));
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(SW(A0, 0x10E0, T0)); emit(SW(A3, 0x10E4, T0));
    for (int k = 0; k < 16; k++) emit(0);                            /* both stores out of the way */
    while (n & 3) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    for (int k = 0; k < 7; k++) emit(0);
    while (((n + q + 1 + b) & 3) != w) emit(0);                      /* CODE is line aligned */
    for (int k = 0; k < q; k++) emit(SW(A3, 0x10E4, T0));
    emit(SW(V0, 0x10E8, T0));
    for (int k = 0; k < b; k++) emit(0);
    emit(LHU(T4, 0x1120, T0));                                       /* t */
    for (int k = 0; k < 9; k++) emit(0);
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
static void row(const char *k, const uint16_t *v) { printf("  %s", k); for (int d = 0; d < ND; d++) printf(" %u", (unsigned)v[d]); }

int main() {
    printf("\ndma/dma-otc-rdword2\n");
    printf("one OTC start (47 words) behind Q back-to-back stores, B nops, Timer 2 read at word W, the next line cold; S 0 = the store without Start: S s W w B b Q q  tc x16  tw x16. No assertions.\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF;
    for (int s = 0; s < 2; s++) for (int w = 0; w < 4; w++) for (int b = 0; b < 3; b++) for (int q = 0; q < 4; q++) {
        for (int d = 0; d < ND; d++) {
            gen(s, w, b, q, d, B, (uint32_t)out); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
                if (rep == 0) tc[d] = t; else tw[d] = t;
            }
        }
        printf("S %d W %d B %d Q %d", s, w, b, q);
        row("tc", tc); row("tw", tw);
        printf("\n");
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-rdword2: Done.\n");
    for (;;) VSync(0);
}
