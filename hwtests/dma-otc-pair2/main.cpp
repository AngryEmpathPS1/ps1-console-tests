/*
 * dma/dma-otc-pair2 - dma-otc-pair with OTC 1's own MADR and BCR stored S nops before its CHCR (2026-12-03, the dma-bus session;
 * STATUS "hwtests/dma-otc-pair on five consoles", its KNOWN-OPEN).
 *
 * WHY. Two tests disagree on how many of the stores behind an OTC start it takes. dma-otc-pair (OTC 1's MADR, BCR and CHCR stored back
 * to back, K nops, then OTC 2's two register stores; five consoles byte-identical): OTC 1 takes the FIRST of OTC 2's stores at K 0-4,
 * never the second, from K 5 neither. dma-otc-latch (OTC 1's MADR / BCR stored long before its CHCR): both stores taken at K 0-1, the
 * first alone at K 2-3. This core reads dma-otc-latch exactly and dma-otc-pair wrong (both at K 0-1, OTC 2 lost at K 4). The one
 * difference between the two shapes is what was stored just before the start's CHCR. If a backlog of on-die stores (the write
 * queue: the CPU runs on, the stores land at a pitch) is what moves the second store past the take, OTC 1's MADR / BCR stored S
 * nops ahead of its CHCR turns pair's rows into latch's as S grows; if the rows do not move with S, the take is not a queue effect.
 * WHAT IT DOES. As dma-otc-pair, n1 = 1 only, warm (each trial run twice, the second kept), DMA6 enabled: OTC 1's MADR A1, BCR 1,
 * S nops (0, 1, 2, 4, 8, 16), CHCR 11000002h, K nops (0-6), OTC 2's two stores in order v (v0 MADR, BCR; v1 BCR, MADR), its CHCR;
 * CHCR polled idle (bounded), the two tables read back (both filled with A5A5A5A5h first).
 *   Q v S K  w1 w2 top2 low2off  bcr madr  idleT chcr0
 * w1: words written in OTC 1's table (31: OTC 1 took OTC 2's BCR; 0: it took OTC 2's MADR; 1: neither); w2 OTC 2's (31, 0 if lost).
 * idleT: Timer 2 from just before OTC 1's first store to the first CHCR read showing idle, chcr0 that first read. No assertions.
 * THE RULE: run here first: `node tools/hwrunner.js experiments/dma-otc-pair2-<sha>.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u

static uint32_t tab1[64] __attribute__((aligned(16)));
static uint32_t tab2[64] __attribute__((aligned(16)));

#define STR_(x) #x
#define STR(x) STR_(x)
/* a0 = A1, a1 = n1, a2 = A2, a3 = n2; returns Timer 2 read just before OTC 1's stores */
#define PAIR(name, S, K, V) extern "C" uint32_t name(uint32_t a1, uint32_t n1, uint32_t a2, uint32_t n2); \
  __asm__(".set push\n.set noreorder\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    " lui $t0, 0x1F80\n lui $t1, 0x1100\n ori $t1, $t1, 2\n lhu $v0, 0x1120($t0)\n" \
    " sw $a0, 0x10E0($t0)\n sw $a1, 0x10E4($t0)\n" \
    ".rept " STR(S) "\n nop\n.endr\n" \
    " sw $t1, 0x10E8($t0)\n" \
    ".rept " STR(K) "\n nop\n.endr\n" \
    V \
    " sw $t1, 0x10E8($t0)\n" \
    " jr $ra\n nop\n.set pop\n");
#define V0 " sw $a2, 0x10E0($t0)\n sw $a3, 0x10E4($t0)\n"
#define V1 " sw $a3, 0x10E4($t0)\n sw $a2, 0x10E0($t0)\n"
#define KS_(P, S, V) PAIR(P##_0, S, 0, V) PAIR(P##_1, S, 1, V) PAIR(P##_2, S, 2, V) PAIR(P##_3, S, 3, V) PAIR(P##_4, S, 4, V) \
                     PAIR(P##_5, S, 5, V) PAIR(P##_6, S, 6, V)
#define ALLS(P, V) KS_(P##s0, 0, V) KS_(P##s1, 1, V) KS_(P##s2, 2, V) KS_(P##s4, 4, V) KS_(P##s8, 8, V) KS_(P##s16, 16, V)
ALLS(qa, V0) ALLS(qb, V1)
typedef uint32_t (*pair_t)(uint32_t, uint32_t, uint32_t, uint32_t);
#define TAB(P) { P##_0, P##_1, P##_2, P##_3, P##_4, P##_5, P##_6 }
static const pair_t QA[6][7] = { TAB(qas0), TAB(qas1), TAB(qas2), TAB(qas4), TAB(qas8), TAB(qas16) };
static const pair_t QB[6][7] = { TAB(qbs0), TAB(qbs1), TAB(qbs2), TAB(qbs4), TAB(qbs8), TAB(qbs16) };
static const int SS[6] = { 0, 1, 2, 4, 8, 16 };

static void fill() { for (int i = 0; i < 64; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT, chcr0;
static void waitIdle(uint32_t t0) {
    chcr0 = 0xFFFFFFFFu; idleT = 0xFFFF;
    for (int i = 0; i < 2000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (i == 0) chcr0 = c; if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } }
    if (chcr0 & 0x01000000u && idleT == 0xFFFF) write32(0x1F8010E8u, 0);   /* bounded: a transfer that never ends is a row, not a hang */
}

int main() {
    printf("\ndma/dma-otc-pair2\n");
    printf("OTC 1's MADR / BCR S nops before its CHCR, K nops, OTC 2: Q v S K  w1 w2 top2 low2off  bcr madr  idleT chcr0. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t dpcr = read32(DPCR);
    write32(DPCR, dpcr | 0x08000000u);
    const uint32_t A1 = ((uint32_t)&tab1[32]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[62]) & 0xFFFFFF;
    for (int v = 0; v < 2; v++) for (int si = 0; si < 6; si++) for (int k = 0; k < 7; k++) {
        const pair_t f = v ? QB[si][k] : QA[si][k];
        for (int rep = 0; rep < 2; rep++) {
            fill();
            const uint32_t t0 = f(A1, 1, A2, 31);
            waitIdle(t0);
        }
        int w1 = 0, w2 = 0, low = -1;
        for (int i = 0; i < 64; i++) { if (tab1[i] != PAT) w1++; if (tab2[i] != PAT) { w2++; if (low < 0) low = i; } }
        printf("Q %d %d %d  %d %d %06x %d  %08x %06x  %u %08x\n", v, SS[si], k, w1, w2, (unsigned)(tab2[62] & 0xFFFFFF),
               low < 0 ? -1 : (62 - low) * 4, (unsigned)read32(0x1F8010E4u), (unsigned)read32(0x1F8010E0u), (unsigned)idleT, (unsigned)chcr0);
    }
    write32(DPCR, dpcr);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-pair2: Done.\n");
    for (;;) VSync(0);
}
