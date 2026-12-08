/*
 * dma/dma-otc-ins3 - RAM and register stores mixed between two packed OTC forms: where each start writes (2026-12-08, the clock-map
 * session, AngryEmpath's project). hwtests/dma-otc-ins2 (four consoles alike): with one DICR store between forms 2 and 3 every later
 * start runs on the next form's MADR (from start 2); with one RAM store the lag begins a start later (start 3). r3 900010-4 shrinks
 * on the 7001 to a swc2 AND a DICR store between forms 2 and 3, and there the console lags as with the DICR alone (start 4 48 words)
 * where a core giving the RAM store a 6-cycle slot in DMA6's store queue does not. This decides what a RAM store costs in that queue,
 * and whether its order against a register store matters.
 *
 * WHAT IT DOES. As dma-otc-ins2 (same layout): each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm;
 * tables A5A5A5A5h before each), COP2 on, DPCR channel 6 on. 16 x D nops, Timer 2 (t0), five forms (21, 18, 48, 7, 28 words at tops
 * 040h-140h words), with the sequence's stores between forms 2 and 3, CHCR6 polled until Start/Busy clears, Timer 2 (e). Stores:
 * d DICR (0A39802Eh, the r3 case's), r sw to RAM (kseg1), g swc2 to RAM (kseg1, the r3 case's), x DMA0 MADR.
 *   A -    B d    C r    D rd    E dr    F rr    G g    H gd    I rrr    J dd    K rx    L xr
 *   Q x  c <e cold x16>  w <e warm x16>  rc <top:len[e] ...>  rw <top:len[e] ...>  <1 if any D's runs differ>
 * e less t0; runs at D 0, tops as word offsets (hex). No assertions.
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
#define NT 6
#define MR 12

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t ramw[4] __attribute__((aligned(16)));
static const int TOP[NT] = { 0x040, 0x080, 0x0C0, 0x100, 0x140, 0x180 }, LEN[NT] = { 21, 18, 48, 7, 28, 10 };
struct Seq { char name; const char *ins; };   /* the stores between forms 2 and 3 */
static const Seq SEQ[] = { { 'A', "" }, { 'B', "d" }, { 'C', "r" }, { 'D', "rd" }, { 'E', "dr" }, { 'F', "rr" },
                           { 'G', "g" }, { 'H', "gd" }, { 'I', "rrr" }, { 'J', "dd" }, { 'K', "rx" }, { 'L', "xr" } };
#define NQ ((int)(sizeof(SEQ) / sizeof(SEQ[0])))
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
#define SWC2(rt, off, rs) I(0x3A, rs, rt, off)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24, T9 = 25 };
static const int MREG[NT] = { A0, A1, A2, A3, T2, T4 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void li(int r, uint32_t v) { emit(LUI(r, v >> 16)); emit(ORI(r, r, v & 0xFFFF)); }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(const Seq &q, int d, uint32_t base, uint32_t o, uint32_t ram) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, o); li(T8, ram); li(T9, 0x0A39802Eu);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    for (int i = 0; i < NT; i++) li(MREG[i], base + 4 * TOP[i]);
    for (int k = 0; k < 16 * d; k++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    for (int i = 0; i < 5; i++) {
        otc(MREG[i], LEN[i]);
        if (i == 1) for (const char *c = q.ins; *c; c++) {
            if (*c == 'd') emit(SW(T9, 0x10F4, T0));
            else if (*c == 'r') emit(SW(T9, 0, T8));
            else if (*c == 'g') emit(SWC2(28, 4, T8));
            else if (*c == 'x') emit(SW(T9, 0x1080, T0));
        }
    }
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

int main() {
    printf("\ndma/dma-otc-ins3\n");
    printf("Five packed OTC starts (21, 18, 48, 7, 28 words) with RAM / register stores between forms 2 and 3 (d DICR, r sw RAM, g swc2 RAM, x DMA0 MADR); every run of written words cold and warm, and the chain's end at 16 pre-delays D: Q x  c x16  w x16  rc top:len[e]..  rw top:len[e]..  differ. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    dicrRest = dicr0 & 0x00FF7FFFu;
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, RAM = (((uint32_t)ramw) & 0x1FFFFFFFu) | 0xA0000000u;
    for (int q = 0; q < NQ; q++) {
        Runs rc, rw, x; int differ = 0;
        for (int d = 0; d < ND; d++) {
            gen(SEQ[q], d, B, (uint32_t)out, RAM); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t e = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
                if (rep == 0) ec[d] = e; else ew[d] = e;
                Runs &ref = rep == 0 ? rc : rw;
                if (d == 0) runs(ref); else { runs(x); if (!same(x, ref)) differ = 1; }
            }
        }
        printf("Q %c  c", SEQ[q].name);
        for (int d = 0; d < ND; d++) printf(" %u", (unsigned)ec[d]);
        printf("  w");
        for (int d = 0; d < ND; d++) printf(" %u", (unsigned)ew[d]);
        printf("  rc"); show(rc);
        printf("  rw"); show(rw);
        printf("  %d\n", differ);
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-ins3: Done.\n");
    for (;;) VSync(0);
}
