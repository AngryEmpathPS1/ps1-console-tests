/*
 * dma/dma-otc-read11 - does the window a read gets ahead of OTC 2 in follow CHCR 2's slot in the queue, or the fresh form (2026-12-04, the clock-map
 * session; main's ask through AngryEmpath: chase land_otcrdq's case until it holds every case).
 *
 * WHY. hwtests/dma-otc-read10 (four consoles byte-identical): a read DMA6's hold delays lets the CPU run on, and the next load goes the moment it
 * returns. Not fresh (OTC 1 takes both of OTC 2's stores; the queue CHCR 2 alone) one read sent after r1 gets ahead of OTC 2; fresh (BCR 2, then
 * CHCR 2) two, for 2 cycles of CHCR slot - more than a window following CHCR 2 gives (scratch land_otl: no one window fits both).
 *   H-slot: the window follows CHCR 2's slot - a DPCR store queued ahead of CHCR 2 widens it as BCR 2 does;
 *   H-fresh: the fresh form widens it - a DPCR store ahead of CHCR 2 changes nothing in the not-fresh form.
 * WHAT IT DOES. As dma-otc-read10, forms F: 0 OTC 1, OTC 2; 1 OTC 1, nop, OTC 2 (fresh); 2 as 0 with an unchanged DPCR store between BCR 2 and
 * CHCR 2; 3 as 1 with it. Then lhu Timer 2 (r1), K more back to back, N nops, lhu Timer 2 (r2). CHCR6 polled idle after.
 *   F f K k N n  t1 t2  w1 w2  idleT
 * t1 / t2 r1 / r2 less a Timer 2 read just before OTC 1's first store. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u
#define TW 64
#define CODE ((volatile uint32_t *)0x80030000)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t tab1[TW] __attribute__((aligned(16)));
static uint32_t pad1[256];
static uint32_t tab2[TW] __attribute__((aligned(16)));
static volatile uint32_t t1out;

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb, int p) {   /* the console fuzzer's form; p: a DPCR store (t3) before the CHCR */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, nb, 0)); emit(SW(AT, 0x10E4, T0));
    if (p) emit(SW(T3, 0x10F0, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int f, int k, int nn, uint32_t t1a, uint32_t dpcr) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T1, t1a >> 16)); emit(ORI(T1, T1, t1a & 0xFFFF));
    emit(LUI(T3, dpcr >> 16)); emit(ORI(T3, T3, dpcr & 0xFFFF));
    emit(LHU(T5, 0x1120, T0));
    otc(A0, A1, 0);
    if (f & 1) emit(0);
    otc(A2, A3, f >> 1);
    emit(LHU(T6, 0x1120, T0));                                       /* r1 */
    for (int i = 0; i < k; i++) emit(LHU(T7, 0x1120, T0));           /* the chain */
    for (int i = 0; i < nn; i++) emit(0);
    emit(LHU(T4, 0x1120, T0));                                       /* r2 */
    emit(SW(T6, 0, T1));                                             /* r1 to t1out, after the measurement */
    emit((T4 << 16) | (T4 << 11) | (16 << 6));                       /* sll t4, t4, 16 */
    emit((T4 << 21) | (T5 << 16) | (V0 << 11) | 0x25);               /* or v0, t4, t5 */
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef uint32_t (*blk_t)(uint32_t, uint32_t, uint32_t, uint32_t);

static void fill() { for (int i = 0; i < TW; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT;
static void waitIdle(uint16_t t0) { idleT = 0xFFFF; for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } } }
static int count(const uint32_t *t) { int k = 0; for (int i = 0; i < TW; i++) if (t[i] != PAT) k++; return k; }

static const int KS[] = { 0, 1, 2 };
static const int NS[] = { 0, 1, 2, 3, 4, 6 };
#define NK ((int)(sizeof(KS) / sizeof(KS[0])))
#define NN ((int)(sizeof(NS) / sizeof(NS[0])))

int main() {
    printf("\ndma/dma-otc-read11\n");
    printf("Reads behind OTC 2, a DPCR store before CHCR 2 or not: F f K k N n  t1 t2  w1 w2  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dpcr = dpcr0 | 0x08000000u; write32(DPCR, dpcr);
    pad1[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF;
    for (int f = 0; f < 4; f++) for (int a = 0; a < NK; a++) for (int b = 0; b < NN; b++) {
        gen(f, KS[a], NS[b], (uint32_t)&t1out, dpcr); ip_flush();
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = ((blk_t)CODE)(A1, 25, A2, 54); waitIdle((uint16_t)res); }
        printf("F %d K %d N %d  %u %u  %d %d  %u\n", f, KS[a], NS[b], (unsigned)(uint16_t)(t1out - (uint16_t)res), (unsigned)(uint16_t)((res >> 16) - (uint16_t)res),
               count(tab1), count(tab2), (unsigned)idleT);
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read11: Done.\n");
    for (;;) VSync(0);
}
