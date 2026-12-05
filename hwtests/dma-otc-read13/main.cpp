/*
 * dma/dma-otc-read13 - what a CHCR6 read right behind a held Timer 2 read sees when a replayed OTC 3 is about to start (2026-12-04, the clock-map
 * session; main's ask through AngryEmpath: the CPU running on through a held I/O read, re-measured with the full-queue path).
 *
 * WHY. dma-otc-read10: an I/O read DMA6's hold delays lets the CPU run on, and the next load goes as it returns. Modelled so (scratch land_otl),
 * the CHCR6 poll behind read7 F 2 / read8 A 1 / read12 Q 3 (OTC 3 queued behind OTC 2) reads ~20 late, one poll loop: its first CHCR6 read lands
 * before the replayed OTC 3 takes the bus, and DMA_OTC_READ_EDGE (measured on a start the CPU's own CHCR store made) returns Busy. The blocking
 * core reads those idle times right. Which is it:
 *   H-edge: the first CHCR6 read reads Busy, returning at OTC 3's end (the loop then reads idle one round later);
 *   H-wait: it waits OTC 3 out and reads idle;
 *   H-block: the held read stops the CPU after all when a third start is queued (no read runs ahead).
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. Forms Q: 0 OTC 1,
 * OTC 2 (the queue C2); 2 OTC 1, OTC 2, OTC 3 (C2 M3 B3 C3, four); 3 OTC 1, nop, OTC 2, OTC 3 (B2 C2 M3 B3 C3, five), in the console fuzzer's store
 * form. Then 4 nops, lhu Timer 2 (r), N nops, lw CHCR6 (c), lhu Timer 2 (r2).
 *   Q q N n  t  c  t2  w1 w2 w3
 * t / t2 r / r2 less a Timer 2 read just before OTC 1's first store; c CHCR6's value. No assertions.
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
enum { AT = 1, V0 = 2, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, nb, 0)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int q, int nn, uint32_t a3, uint32_t o) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T1, a3 >> 16)); emit(ORI(T1, T1, a3 & 0xFFFF)); emit(ADDIU(T2, 0, 40));
    emit(LUI(T3, o >> 16)); emit(ORI(T3, T3, o & 0xFFFF));
    emit(LHU(T5, 0x1120, T0));
    otc(A0, A1);
    if (q == 3) emit(0);
    otc(A2, A3);
    if (q >= 2) otc(T1, T2);
    for (int i = 0; i < 4; i++) emit(0);
    emit(LHU(T4, 0x1120, T0));                                       /* r */
    for (int i = 0; i < nn; i++) emit(0);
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

static const int QS[] = { 0, 2, 3 };
static const int NS[] = { 0, 1, 2, 4, 8, 16 };
#define NQ ((int)(sizeof(QS) / sizeof(QS[0])))
#define NN ((int)(sizeof(NS) / sizeof(NS[0])))

int main() {
    printf("\ndma/dma-otc-read13\n");
    printf("A CHCR6 read right behind a held read: Q q N n  t  c  t2  w1 w2 w3. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, A1 = B + T1TOP, A2 = B + T2TOP, A3 = B + T3TOP;
    for (int a = 0; a < NQ; a++) for (int b = 0; b < NN; b++) {
        gen(QS[a], NS[b], A3, (uint32_t)out); ip_flush();
        for (int rep = 0; rep < 2; rep++) { fill(); ((blk_t)CODE)(A1, 25, A2, 54); waitIdle(); }
        const uint16_t t0 = (uint16_t)out[0];
        printf("Q %d N %d  %u  %08x  %u  %d %d %d\n", QS[a], NS[b], (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)out[2],
               (unsigned)(uint16_t)((uint16_t)out[3] - t0), count(T1TOP), count(T2TOP), QS[a] >= 2 ? count(T3TOP) : 0);
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read13: Done.\n");
    for (;;) VSync(0);
}
