/*
 * dma/dma-otc-bcrlate - a second OTC form stored while the first still runs: which count does the second start with?
 * (2026-12-08, the clock-map session, AngryEmpath's project.)
 * hwtests/dma-otc-chain3r on the SCPH-7001 (V 0 P 6, warm): the form at 768h ran 57 words - the count of the form before it - where
 * its own BCR said 22; r3 900012-511 shrinks (console fuzzer 3, da8833143) to eight packed OTC forms whose cold run on the 7001 lays
 * down a list from 650h for 54 words: op 4's MADR with op 3's count (op 4's own: 17). In v0.377.420 both BCR stores land while the
 * form before is still transferring (the core queues them and replays them in order, so each form gets its own count). This times
 * the second form's stores against the first form's transfer and reads the count the second form ran with.
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm; the table A5A5A5A5h before each),
 * DPCR channel 6 on. 16 x D nops, Timer 2 (t0); form A: MADR = word 255 of the table, BCR = L, CHCR = 11000002h; G nops; form B:
 * its three stores in order O (0 MADR, BCR, CHCR; 1 BCR, MADR, CHCR; 2 MADR, BCR, 8 nops, CHCR) with MADR = word 767, BCR = 9;
 * lhu Timer 2 (t); CHCR6 polled until Start/Busy clears; lhu Timer 2 (e). Then the table is read: form A's run under word 255
 * and form B's under word 767 (its length; a top other than 767 is printed). L 4 / 16 / 48 / 96, G 0 / 4 / 16.
 *   L l G g O o  tc <t cold x16>  tw <t warm x16>  ac <A len cold x16>  aw <A len warm x16>  bc <B len cold x16>  bw <B len warm x16>
 *   [bt <B top, cold/warm, where not 767>]
 * Lengths count the words down to and with the end marker (00FFFFFFh): B with its own count reads 9, with A's reads L. No assertions.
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
#define TOPA 255
#define TOPB 767
#define BW 1024

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t out[4];
static uint16_t tc[ND], tw[ND], ac[ND], aw[ND], bc[ND], bw[ND], btc[ND], btw[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void li(int r, uint32_t v) { emit(LUI(r, v >> 16)); emit(ORI(r, r, v & 0xFFFF)); }
static void madr(int top) { emit(ADDIU(AT, A2, top * 4)); emit(SW(AT, 0x10E0, T0)); }   /* the console fuzzer's form: addiu at, s0, off */
static void bcr(int nb) { emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0)); }
static void chcr() { emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0)); }
static void gen(int l, int g, int o, int d, uint32_t base, uint32_t ob) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, ob); li(A2, base);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    madr(TOPA); bcr(l); chcr();                                      /* form A */
    for (int k = 0; k < g; k++) emit(0);
    if (o == 1) { bcr(9); madr(TOPB); chcr(); }                      /* form B */
    else { madr(TOPB); bcr(9); if (o == 2) for (int k = 0; k < 8; k++) emit(0); chcr(); }
    emit(LHU(T4, 0x1120, T0));                                       /* t */
    const int loop = n;                                              /* poll CHCR6 until Start/Busy clears */
    emit(LW(T6, 0x10E8, T0));
    emit(0);
    emit(AND(AT, T6, T1));
    emit(BNE(AT, 0, (uint32_t)(loop - (n + 1))));
    emit(0);
    emit(LHU(T7, 0x1120, T0));                                       /* e */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(T7, 8, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void settle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
/* the run of written words whose highest word is the first written one at or under top (within 256 words): its top and length */
static void runAt(int top, uint16_t &len, uint16_t &at) {
    int i = top; while (i > top - 256 && buf[i] == PAT) i--;
    at = (uint16_t)i; int j = i; while (j > top - 256 && buf[j] != PAT) j--;
    len = (uint16_t)(i - j);
}
static void row(const char *k, const uint16_t *v) { printf("  %s", k); for (int d = 0; d < ND; d++) printf(" %u", (unsigned)v[d]); }

int main() {
    static const int LS[4] = { 4, 16, 48, 96 }, GS[3] = { 0, 4, 16 };
    printf("\ndma/dma-otc-bcrlate\n");
    printf("form A (MADR word 255, BCR L), G nops, form B in order O (0 MADR BCR CHCR; 1 BCR MADR CHCR; 2 MADR BCR 8 nops CHCR; MADR word 767, BCR 9), Timer 2 (t), CHCR6 polled idle; the lengths A and B ran (B's own count 9, A's L): L l G g O o  tc x16  tw x16  ac x16  aw x16  bc x16  bw x16  [bt <B top cold/warm where not 767>]. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); write32(DPCR, dpcr0 | 0x08000000u);
    const uint32_t B = (((uint32_t)buf) & 0x1FFFFFFFu) | 0x80000000u;
    for (int li_ = 0; li_ < 4; li_++) for (int gi = 0; gi < 3; gi++) for (int o = 0; o < 3; o++) {
        const int l = LS[li_], g = GS[gi]; int odd = 0;
        for (int d = 0; d < ND; d++) {
            gen(l, g, o, d, B, (uint32_t)out); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
                uint16_t al, at, bl, bt; runAt(TOPA, al, at); runAt(TOPB, bl, bt);
                if (bt != TOPB) odd = 1;
                if (rep == 0) { tc[d] = t; ac[d] = al; bc[d] = bl; btc[d] = bt; } else { tw[d] = t; aw[d] = al; bw[d] = bl; btw[d] = bt; }
            }
        }
        printf("L %d G %d O %d", l, g, o);
        row("tc", tc); row("tw", tw); row("ac", ac); row("aw", aw); row("bc", bc); row("bw", bw);
        if (odd) { printf("  bt"); for (int d = 0; d < ND; d++) printf(" %u/%u", (unsigned)btc[d], (unsigned)btw[d]); }
        printf("\n");
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-bcrlate: Done.\n");
    for (;;) VSync(0);
}
