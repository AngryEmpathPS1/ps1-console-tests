/*
 * dma/dma-otc-read10 - does DMA6's store queue land only once the CPU stops reading, or in a fixed window after the hold (2026-12-04, the clock-map
 * session; main's ask through AngryEmpath: chase land_otcrdq's case until it holds every case).
 *
 * WHY. hwtests/dma-otc-read (four consoles alike), its R 2 rows: OTC 1 (25), X, OTC 2 (54), then two Timer 2 reads back to back - both come back at
 * OTC 1's end (50), where the core lands the queue (BCR 2, CHCR 2) inside the first read and holds the second for OTC 2 (108). And dma-otc-read7's F 1
 * (fresh): a read D 32 nops behind waits for OTC 2 (111), and the core's OTC 2 ends ~4 early against an OTC 1 ending ~5 late. Two readings:
 *   H-starve: a read the CPU sends while a read is being served goes ahead of the queued stores; the queue lands at the first cycle the CPU
 *     is not reading, so OTC 2 starts after the last read of a chain;
 *   H-window: the queue lands at once after the hold; a read gets ahead of OTC 2 only inside a fixed window before its take.
 * They part on K reads chained behind the first, then N nops, then a last read.
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on: OTC 1 (MADR 1, 25),
 * F nops (0 not fresh: OTC 1 takes both of OTC 2's stores; 1 fresh: OTC 1 takes MADR 2, BCR 2 after), OTC 2 (MADR 2, 54) in the console fuzzer's
 * store form, then lhu Timer 2 (r1), K more lhu Timer 2 back to back, N nops, lhu Timer 2 (r2). CHCR6 polled idle after.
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
enum { AT = 1, V0 = 2, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T4 = 12, T5 = 13, T6 = 14, T7 = 15 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, nb, 0)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int f, int k, int nn, uint32_t t1a) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T1, t1a >> 16)); emit(ORI(T1, T1, t1a & 0xFFFF));
    emit(LHU(T5, 0x1120, T0));
    otc(A0, A1);
    for (int i = 0; i < f; i++) emit(0);
    otc(A2, A3);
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

static const int KS[] = { 0, 1, 3 };
static const int NS[] = { 0, 1, 2, 3, 4, 6, 8 };
#define NK ((int)(sizeof(KS) / sizeof(KS[0])))
#define NN ((int)(sizeof(NS) / sizeof(NS[0])))

int main() {
    printf("\ndma/dma-otc-read10\n");
    printf("Reads chained behind a fresh / not-fresh OTC 2: F f K k N n  t1 t2  w1 w2  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    pad1[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF;
    for (int f = 0; f < 2; f++) for (int a = 0; a < NK; a++) for (int b = 0; b < NN; b++) {
        gen(f, KS[a], NS[b], (uint32_t)&t1out); ip_flush();
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = ((blk_t)CODE)(A1, 25, A2, 54); waitIdle((uint16_t)res); }
        printf("F %d K %d N %d  %u %u  %d %d  %u\n", f, KS[a], NS[b], (unsigned)(uint16_t)(t1out - (uint16_t)res), (unsigned)(uint16_t)((res >> 16) - (uint16_t)res),
               count(tab1), count(tab2), (unsigned)idleT);
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read10: Done.\n");
    for (;;) VSync(0);
}
