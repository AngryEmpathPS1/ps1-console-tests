/*
 * dma/dma-otc-ramrd3 - a read while OTC 1 runs, BEFORE the next start's stores: does the read after OTC 2's start still go first?
 * (2026-12-08, the clock-map session, AngryEmpath's project.) hwtests/dma-otc-ramrd / ramrd2 (four consoles alike) put the read behind two
 * starts in the console fuzzer's packed form. The SCPH-7001 scoreboard's r3 case 900012-92 (warm +99) shrinks on the 7001 to OTC 1 (59
 * words), lw RAM, OTC 2 (51 words), lw DMA2 CHCR - the read sits BETWEEN the forms - and there the 7001 reads 87 warm and the core 152:
 * the core's DMA2 CHCR read waits out OTC 2, the console's does not. This grids OTC 1's length, the middle read M and the read R after OTC 2.
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm; tables A5A5A5A5h before each), COP2 on,
 * DPCR channel 6 on. 16 x D nops, Timer 2 (t0), OTC 1 (A words at top 040h), the middle read M, OTC 2 (51 words at top 080h; no nops), the
 * read R, then (J 1) a j to the next instruction pair (the fuzz host's jr ra; nop), lhu Timer 2 (t), CHCR6 polled until Start/Busy
 * clears, lhu Timer 2 (e). A: 25, 46, 59. M: 0 none, 1 lw RAM, 2 lw DMA0 MADR, 3 lw scratchpad. R: 0 none, 1 lw DMA2 CHCR, 2 lbu RAM,
 * 3 lw DMA0 MADR.
 *   A a M m R r J j  tc <t cold x16>  tw <t warm x16>  ew <e warm x16>  rc <top:len[e] ...>  rw <top:len[e] ...>  <1 if any D's runs differ>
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
#define NA 3
#define NM 4
#define NR 4
#define MR 12

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t ramw[4] __attribute__((aligned(16)));
static const int ALEN[NA] = { 25, 46, 59 };
static const int TOP[2] = { 0x040, 0x080 };
static volatile uint32_t out[4];
static uint16_t tc[ND], tw[ND], ew[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LBU(rt, off, rs) I(0x24, rs, rt, off)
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
static void gen(int a, int m, int r, int j, int d, uint32_t base, uint32_t o, uint32_t ram) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, o); li(T8, ram);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int i = 0; i < 2; i++) li(MREG[i], base + 4 * TOP[i]);
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    otc(MREG[0], ALEN[a]);
    switch (m) {
    case 1: emit(LW(V0, 4, T8)); break;                               /* RAM (the case's lw a3, 780h(s3)) */
    case 2: emit(LW(V0, 0x1080, T0)); break;                          /* DMA0 MADR */
    case 3: emit(LW(V0, 0x0010, T0)); break;                          /* scratchpad */
    default: break;
    }
    otc(MREG[1], 51);
    switch (r) {
    case 1: emit(LW(T9, 0x10A8, T0)); break;                          /* DMA2 CHCR (the case's) */
    case 2: emit(LBU(T9, 1, T8)); break;                              /* RAM */
    case 3: emit(LW(T9, 0x1080, T0)); break;                          /* DMA0 MADR */
    default: break;
    }
    if (j) { const uint32_t to = 0x80030000u + 4u * (uint32_t)(n + 2); emit(0x08000000u | ((to >> 2) & 0x03FFFFFFu)); emit(0); }   /* j to the next pair */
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
    printf("\ndma/dma-otc-ramrd3\n");
    printf("OTC 1 (A words), read M (0 none, 1 lw RAM, 2 DMA0 MADR, 3 scratchpad), OTC 2 (51 words), read R (0 none, 1 DMA2 CHCR, 2 lbu RAM, 3 DMA0 MADR), J 1 a jump, Timer 2 (t), CHCR6 polled idle, Timer 2 (e); at 16 pre-delays D: A a M m R r J j  tc x16  tw x16  ew x16  rc ..  rw ..  differ. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, RAM = (((uint32_t)ramw) & 0x1FFFFFFFu) | 0x80000000u;
    for (int a = 0; a < NA; a++) for (int m = 0; m < NM; m++) for (int r = 0; r < NR; r++) for (int j = 0; j < 2; j++) {
        Runs rc, rw, x; int differ = 0;
        for (int d = 0; d < ND; d++) {
            gen(a, m, r, j, d, B, (uint32_t)out, RAM); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]), e = (uint16_t)((uint16_t)out[2] - (uint16_t)out[0]);
                if (rep == 0) tc[d] = t; else { tw[d] = t; ew[d] = e; }
                Runs &ref = rep == 0 ? rc : rw;
                if (d == 0) runs(ref); else { runs(x); if (!same(x, ref)) differ = 1; }
            }
        }
        printf("A %d M %d R %d J %d", ALEN[a], m, r, j);
        row("tc", tc); row("tw", tw); row("ew", ew);
        printf("  rc"); show(rc);
        printf("  rw"); show(rw);
        printf("  %d\n", differ);
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-ramrd3: Done.\n");
    for (;;) VSync(0);
}
