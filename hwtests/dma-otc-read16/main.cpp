/*
 * dma/dma-otc-read16 - the edge of "fresh" a cycle at a time: OTC 1, K nops, OTC 2 with J nops between its MADR and BCR stores, OTC 3 right behind;
 * which MADR / BCR each start takes (2026-12-05, the clock-map session; dma-otc-read15's K 3 and r2 900006-71 on 401 + land_otcql).
 *
 * WHY. read15 (four consoles): with 3-4 nops between OTC 1 and OTC 2, the start that writes the third table takes OTC 3's MADR with OTC 2's BCR
 * (54 words); 400 and land_otcql take OTC 3's own (40). On the core that row's queue is M2 (fresh) B2 C2 M3 B3 and the replayed start latches the
 * cycle B3 lands. r2 900006-71 has the same queue on the core and the 7001 takes B3 there. Which side of "fresh" (OTC 1's latch .. take) M2 and B2
 * land on is what the core decides in whole cycles; K moves both, J moves B2 alone.
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. Rows:
 *   K 1-4 x J 0-3, OTC 1 of 25 words;
 *   S 1: OTC 1 of 49 words, then mflo ; mfhi (900006-71's pair, into t6 / v0), no multiply pending;
 *   S 2: the same with a multiply issued just before OTC 1 (the mflo waits for it);
 *   S 3: OTC 1 of 41 words, then GTE DCPL (4A07C029h, 900005-0's word).
 * Then 4 nops, lhu Timer 2 (r), lw CHCR6 (c), lhu Timer 2 (r2).
 *   K k J j  t  c  t2  w1 w2 w3      (S rows: S s - ...)
 * t / t2 r / r2 less a Timer 2 read just before OTC 1's first store; c CHCR6's value; w the words written below each table's top. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 768
static uint32_t buf[BW] __attribute__((aligned(1024)));
#define T1TOP 0x900
#define T2TOP 0x500
#define T3TOP 0xB00
static volatile uint32_t out[4];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define MULT(rs, rt) (((rs) << 21) | ((rt) << 16) | 0x18)
enum { AT = 1, V0 = 2, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb, int j) {   /* the console fuzzer's form, j nops between the MADR and BCR stores */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    for (int i = 0; i < j; i++) emit(0);
    emit(ADDIU(AT, nb, 0)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
/* s 0: K k nops, J j; s 1-3: the shrunk cases' gaps */
static void gen(int s, int k, int j, uint32_t a3, uint32_t o) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T1, a3 >> 16)); emit(ORI(T1, T1, a3 & 0xFFFF)); emit(ADDIU(T2, 0, 40));
    emit(LUI(T3, o >> 16)); emit(ORI(T3, T3, o & 0xFFFF));
    if (s == 2) { emit(LUI(T6, 0x7FFF)); emit(ORI(T6, T6, 0xFFFF)); }
    emit(LHU(T5, 0x1120, T0));
    if (s == 2) emit(MULT(T6, T6));
    otc(A0, A1, 0);
    if (s == 0) for (int i = 0; i < k; i++) emit(0);
    if (s == 1 || s == 2) { emit(0x00007012u); emit(0x00001010u); }   /* mflo t6 ; mfhi v0 (r2 900006-71's mflo / mfhi; its s7 / t5 are this test's) */
    if (s == 3) emit(0x4A07C029u);                                      /* DCPL (r2 900005-0) */
    otc(A2, A3, s == 0 ? j : 0);
    otc(T1, T2, 0);
    for (int i = 0; i < 4; i++) emit(0);
    emit(LHU(T4, 0x1120, T0));                                       /* r */
    emit(LW(T6, 0x10E8, T0));                                        /* c */
    emit(LHU(T7, 0x1120, T0));                                       /* r2 */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(T6, 8, T3)); emit(SW(T7, 12, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef uint32_t (*blk_t)(uint32_t, uint32_t, uint32_t, uint32_t);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void waitIdle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
static int count(int topByte) { int k = 0; for (int i = 0; i < 64; i++) { const int w = (topByte >> 2) - i; if (w >= 0 && buf[w] != PAT) k++; } return k; }

static void row(int s, int k, int j, int l, uint32_t A1, uint32_t A2, uint32_t A3) {
    gen(s, k, j, A3, (uint32_t)out); ip_flush();
    for (int rep = 0; rep < 2; rep++) { fill(); ((blk_t)CODE)(A1, l, A2, 54); waitIdle(); }
    const uint16_t t0 = (uint16_t)out[0];
    if (s) printf("S %d -  ", s); else printf("K %d J %d  ", k, j);
    printf("%u  %08x  %u  %d %d %d\n", (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)out[2],
           (unsigned)(uint16_t)((uint16_t)out[3] - t0), count(T1TOP), count(T2TOP), count(T3TOP));
}

int main() {
    printf("\ndma/dma-otc-read16\n");
    printf("OTC 1, K nops, OTC 2 (J nops inside), OTC 3: K k J j  t  c  t2  w1 w2 w3. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, A1 = B + T1TOP, A2 = B + T2TOP, A3 = B + T3TOP;
    for (int k = 1; k <= 4; k++) for (int j = 0; j <= 3; j++) row(0, k, j, 25, A1, A2, A3);
    row(1, 0, 0, 49, A1, A2, A3);
    row(2, 0, 0, 49, A1, A2, A3);
    row(3, 0, 0, 41, A1, A2, A3);
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read16: Done.\n");
    for (;;) VSync(0);
}
