/*
 * dma/dma-otc-fresh - how long before an OTC start must MADR / BCR have been stored for a cold read behind the start to wait out the transfer?
 * (2026-12-22, the cold-io session, AngryEmpath's project; clock-map's ask.)
 *
 * WHY. hwtests/dma-otc-rdword2 (SCPH-7502 = 7501-u2): the read right behind a lone start waits (+60), behind a start whose BCR was stored just before it
 * it passes. Knob OTS 2 (experiments/coldio/rside/mk_ots.js) borrows the edge from another rule (DMA_OTC_FRESH, 12 cycles); this measures it.
 *
 * WHAT IT DOES. As dma-otc-rdword2 (cold, then warm; 16 pre-delays D), one block: OTC MADR and BCR stores (47 words) and 16 nops, Timer 2 (t0) at word
 * 0, 7 nops and more to place what follows, register R again with its own value (0 MADR, 1 BCR, 2 none), G nops, the CHCR6 start, lhu Timer 2
 * (t) at word W, 9 nops, CHCR6 polled until Start/Busy clears.
 *   R r W w G g  tc <t cold x16>  tw <t warm x16>      t less t0. No assertions.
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
static void gen(int r, int w, int g, int d, uint32_t base, uint32_t o) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, o); li(A0, base + 4 * 0x040); li(V0, 0x11000002u);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    emit(ADDIU(A3, 0, 47));
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(SW(A0, 0x10E0, T0)); emit(SW(A3, 0x10E4, T0));
    for (int k = 0; k < 16; k++) emit(0);                            /* both stores out of the way */
    while (n & 3) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    for (int k = 0; k < 7; k++) emit(0);
    while (((n + 1 + g + 1) & 3) != w) emit(0);                      /* CODE is line aligned */
    emit(r == 0 ? SW(A0, 0x10E0, T0) : r == 1 ? SW(A3, 0x10E4, T0) : 0u);
    for (int k = 0; k < g; k++) emit(0);
    emit(SW(V0, 0x10E8, T0));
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
    printf("\ndma/dma-otc-fresh\n");
    printf("one OTC start (47 words) G nops behind a store of register R (0 MADR, 1 BCR, 2 none), Timer 2 read right behind it at word W, cold: R r W w G g  tc x16  tw x16. No assertions.\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF;
    for (int r = 0; r < 3; r++) for (int w = 1; w < 3; w++) for (int g = 0; g < 17; g++) {
        if (r == 2 && (g & 3)) continue;                             /* the control: no store, one row a line */
        for (int d = 0; d < ND; d++) {
            gen(r, w, g, d, B, (uint32_t)out); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
                if (rep == 0) tc[d] = t; else tw[d] = t;
            }
        }
        printf("R %d W %d G %d", r, w, g);
        row("tc", tc); row("tw", tw);
        printf("\n");
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-fresh: Done.\n");
    for (;;) VSync(0);
}
