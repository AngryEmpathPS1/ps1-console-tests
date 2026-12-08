/*
 * dma/dma-otc-rrchain - behind two packed OTC starts, a RAM read then a DMA0 register read: when does the register read end, and when does
 * the transfer? (2026-12-08, the clock-map session, AngryEmpath's project.)
 * hwtests/dma-otc-chain3r (four consoles alike): r3 900014-518's three packed forms behind OTC 5 / OTC 28, lhu RAM, lw DMA0 CHCR start 28
 * cycles sooner on the console when 48 nops follow the reads (V 7: P 5 116, v0.377.417 144). The core holds the DMA0 read to OTC 2's end
 * (land_otcrr: an I/O read within DMA_OTC_RR_BCR of a RAM read first ends at OTC 2's end, measured with a Timer 2 read - dma-otc-s0b) and
 * re-runs OTC 1's 28 words from the queued CHCR. This times the reads themselves.
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm; the table A5A5A5A5h before each),
 * DPCR channel 6 on. 16 x D nops, Timer 2 (t0), two forms in the fuzzer's packed form (A: 0 = 5 words at 77Ch then 28 at 740h - 518's;
 * 1 = 46 at 77Ch then 47 at 740h - dma-otc-ramrd2's), the reads R, lhu Timer 2 (t), CHCR6 polled until Start/Busy clears, lhu Timer 2 (e).
 * R: 0 none; 1 lhu RAM; 2 lw DMA0 CHCR; 3 lhu RAM, lw DMA0 CHCR; 4 the same and 48 nops; 5 lhu RAM, lw scratchpad; 6 lhu RAM, lw DMA0 MADR;
 * 7 lw DMA0 CHCR, lhu RAM.
 *   A a R r  tc <t cold x16>  tw <t warm x16>  ew <e warm x16>  rc <top:len[e] ...>  rw <top:len[e] ...>  <1 if any D's runs differ>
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
#define NA 2
#define NR 8
#define MR 12

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t out[4];
static uint16_t tc[ND], tw[ND], ew[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16, S2 = 18, T8 = 24, T9 = 25 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void li(int r, uint32_t v) { emit(LUI(r, v >> 16)); emit(ORI(r, r, v & 0xFFFF)); }
static void otc(int off, int nb) {   /* the console fuzzer's form: addiu at, s0 (here a2), off; MADR, BCR, CHCR */
    emit(ADDIU(AT, A2, off)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int a, int r, int d, uint32_t base, uint32_t o) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, o); li(A2, base); li(A3, 0x1F800000u);   /* a2 = the fuzz host's s0 (DATA through kseg0), a3 the scratchpad */
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    if (a == 0) { otc(0x77C, 5); otc(0x740, 28); } else { otc(0x77C, 46); otc(0x740, 47); }
    switch (r) {
    case 1: emit(LHU(V1, 0x5C, A2)); break;
    case 2: emit(LW(T8, 0x1088, T0)); break;
    case 3: emit(LHU(V1, 0x5C, A2)); emit(LW(T8, 0x1088, T0)); break;
    case 4: emit(LHU(V1, 0x5C, A2)); emit(LW(T8, 0x1088, T0)); for (int k = 0; k < 48; k++) emit(0); break;
    case 5: emit(LHU(V1, 0x5C, A2)); emit(LW(T8, 0x40, A3)); break;
    case 6: emit(LHU(V1, 0x5C, A2)); emit(LW(T8, 0x1080, T0)); break;
    case 7: emit(LW(T8, 0x1088, T0)); emit(LHU(V1, 0x5C, A2)); break;
    default: break;
    }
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
    printf("\ndma/dma-otc-rrchain\n");
    printf("forms A (0 5 + 28 words, 1 46 + 47), reads R (0 none; 1 lhu RAM; 2 lw DMA0 CHCR; 3 lhu, DMA0 CHCR; 4 the same + 48 nops; 5 lhu, scratchpad; 6 lhu, DMA0 MADR; 7 DMA0 CHCR, lhu), Timer 2 (t), CHCR6 polled idle, Timer 2 (e); at 16 pre-delays D: A a R r  tc x16  tw x16  ew x16  rc ..  rw ..  differ. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = (((uint32_t)buf) & 0x1FFFFFFFu) | 0x80000000u;
    for (int a = 0; a < NA; a++) for (int r = 0; r < NR; r++) {
        Runs rc, rw, x; int differ = 0;
        for (int d = 0; d < ND; d++) {
            gen(a, r, d, B, (uint32_t)out); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]), e = (uint16_t)((uint16_t)out[2] - (uint16_t)out[0]);
                if (rep == 0) tc[d] = t; else { tw[d] = t; ew[d] = e; }
                Runs &ref = rep == 0 ? rc : rw;
                if (d == 0) runs(ref); else { runs(x); if (!same(x, ref)) differ = 1; }
            }
        }
        printf("A %d R %d", a, r);
        row("tc", tc); row("tw", tw); row("ew", ew);
        printf("  rc"); show(rc);
        printf("  rw"); show(rw);
        printf("  %d\n", differ);
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-rrchain: Done.\n");
    for (;;) VSync(0);
}
