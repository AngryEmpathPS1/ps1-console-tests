/*
 * dma/dma-otc-ramrd5 - does an UNCACHED (kseg1) RAM read go first where a kseg0 one does? (2026-12-08, the clock-map session, AngryEmpath's project.)
 * hwtests/dma-otc-ramrd / ramrd2 / ramrd3 (four consoles alike): an lw / lbu from RAM goes first in three places - right behind a fresh DMA6
 * start (inside its skip window), behind two starts in the console fuzzer's packed form (the read first), and between two forms. The SCPH-7001
 * scoreboard's r3 case 900011-48 shrinks to two packed starts (30, 63 words) and lwc2 r9 from RAM through kseg1 (the fuzz host's s3): the 7001 159 warm - it waits out
 * OTC 2; hwtests/dma-otc-ramrd4 (four consoles alike) found an lwc2 through kseg0 going first as an lw does (93 against 92). This puts kseg0
 * and kseg1 side by side in all three places.
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm; tables A5A5A5A5h before each), COP2 on,
 * DPCR channel 6 on. 16 x D nops, Timer 2 (t0), then the shape S:
 *   0 OTC 1 (59 words at top 040h), the load L                         - a fresh start's skip window
 *   1 OTC 1 (30 words at 040h), OTC 2 (63 words at 080h), the load L    - the packed read first (900011-48's)
 *   2 OTC 1 (59 words at 040h), the load L, OTC 2 (51 words at 080h), lw DMA2 CHCR   - ramrd3's M, the read after OTC 2's start
 * then lhu Timer 2 (t), CHCR6 polled until Start/Busy clears, lhu Timer 2 (e). L: 0 none, 1 lw RAM kseg0, 2 lw RAM kseg1, 3 lwc2 RAM kseg1 (the fuzz host s3, DATA uncached).
 *   S s L l  tc <t cold x16>  tw <t warm x16>  ew <e warm x16>  rc <top:len[e] ...>  rw <top:len[e] ...>  <1 if any D's runs differ>
 * t, e less t0; runs at D 0, tops as word offsets (hex). No assertions.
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
#define NS 3
#define NL 4
#define MR 12

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t ramw[4] __attribute__((aligned(16)));
static const int TOP[2] = { 0x040, 0x080 };
static volatile uint32_t out[4];
static uint16_t tc[ND], tw[ND], ew[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LWC2(rt, off, rs) I(0x32, rs, rt, off)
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
static void load(int l) {
    switch (l) {
    case 1: emit(LW(V0, 4, T8)); break;                               /* RAM through kseg0 */
    case 2: emit(LW(V0, 4, T7)); break;                               /* RAM through kseg1 */
    case 3: emit(LWC2(9, 4, T7)); break;                              /* RAM through kseg1 into GTE r9 (900011-48's lwc2 r9, 7D0h(s3)) */
    default: break;
    }
}
static void gen(int sh, int l, int d, uint32_t base, uint32_t o, uint32_t ram) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, o); li(T8, ram); li(T7, (ram & 0x1FFFFFFFu) | 0xA0000000u);   /* T7 = the same word through kseg1 (T7 is free until e) */
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int i = 0; i < 2; i++) li(MREG[i], base + 4 * TOP[i]);
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    if (sh == 0) { otc(MREG[0], 59); load(l); }
    else if (sh == 1) { otc(MREG[0], 30); otc(MREG[1], 63); load(l); }
    else { otc(MREG[0], 59); load(l); otc(MREG[1], 51); emit(LW(T9, 0x10A8, T0)); }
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
struct Runs { int k; uint16_t top[MR], len[MR]; uint8_t end[MR]; };
static void runs(Runs &r) {
    r.k = 0;
    for (int i = BW - 1; i >= 0; i--) {
        if (buf[i] == PAT) continue;
        int j = i; while (j >= 0 && buf[j] != PAT) j--;
        if (r.k < MR) { r.top[r.k] = (uint16_t)i; r.len[r.k] = (uint16_t)(i - j); r.end[r.k] = buf[j + 1] == 0x00FFFFFFu; r.k++; }
        i = j + 1;
    }
}
static int same(const Runs &a, const Runs &b) {
    if (a.k != b.k) return 0;
    for (int i = 0; i < a.k; i++) if (a.top[i] != b.top[i] || a.len[i] != b.len[i] || a.end[i] != b.end[i]) return 0;
    return 1;
}
static void show(const Runs &r) { for (int i = 0; i < r.k; i++) printf(" %x:%d%s", r.top[i], r.len[i], r.end[i] ? "e" : ""); }
static void row(const char *k, const uint16_t *v) { printf("  %s", k); for (int d = 0; d < ND; d++) printf(" %u", (unsigned)v[d]); }

int main() {
    printf("\ndma/dma-otc-ramrd5\n");
    printf("shape S (0 OTC 1 then L; 1 two packed OTCs then L; 2 OTC 1, L, OTC 2, lw DMA2 CHCR), load L (0 none, 1 lw kseg0, 2 lw kseg1, 3 lwc2 kseg1), Timer 2 (t), CHCR6 polled idle, Timer 2 (e); at 16 pre-delays D: S s L l  tc x16  tw x16  ew x16  rc ..  rw ..  differ. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, RAM = (((uint32_t)ramw) & 0x1FFFFFFFu) | 0x80000000u;
    for (int sh = 0; sh < NS; sh++) for (int l = 0; l < NL; l++) {
        Runs rc, rw, x; int differ = 0;
        for (int d = 0; d < ND; d++) {
            gen(sh, l, d, B, (uint32_t)out, RAM); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]), e = (uint16_t)((uint16_t)out[2] - (uint16_t)out[0]);
                if (rep == 0) tc[d] = t; else { tw[d] = t; ew[d] = e; }
                Runs &ref = rep == 0 ? rc : rw;
                if (d == 0) runs(ref); else { runs(x); if (!same(x, ref)) differ = 1; }
            }
        }
        printf("S %d L %d", sh, l);
        row("tc", tc); row("tw", tw); row("ew", ew);
        printf("  rc"); show(rc);
        printf("  rw"); show(rw);
        printf("  %d\n", differ);
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-ramrd5: Done.\n");
    for (;;) VSync(0);
}
