/*
 * dma/dma-otc-long - an OTC started right behind a LONG one, warm, its stores in the console fuzzer's own form (2026-12-04, the clock-map session;
 * the SCPH-7001 scoreboard r2's warm DMA misses: the console fuzzer's shrinks a8da660c1, all four back-to-back OTCs, times alone differing by 40-60).
 *
 * WHY. dma-otc-pair / -pair2 / -latch (the dma-bus session, five consoles alike) measured the second OTC's register stores behind a first OTC of 1 or 16
 * words with nops between. r2's shrinks (900006-98: OTC 25 words, ctc2, OTC 54, a DMA read - console 52 / this core 111; 900009-23 and 900007-34: three
 * or four OTCs of 20-61 words - this core 40-60 early) have a first OTC long enough that the second's stores land while it runs, and an ALU
 * instruction between each store (addiu / lui / ori). Their tables' memory cannot say which OTC ran (the cold pass wrote the same words first).
 * WHAT IT DOES. Warm (each trial run twice, the second kept; both tables filled with A5A5A5A5h first), DMA6 enabled: OTC 1 as the fuzzer stores it
 * (addiu; sw MADR A1; addiu; sw BCR n1; lui; ori; sw CHCR 11000002h), K nops (0 .. 48), OTC 2 the same (MADR A2, BCR 31), then CHCR polled idle
 * (bounded) and both tables read back: w1 / w2 the words each table got, top1 / top2 their top words (an OTC's top word is the next entry's address,
 * FFFFFFh at its last), low1 / low2 the lowest written word's offset below the top, then BCR / MADR, the cycles from just before OTC 1's stores to the
 * first CHCR read that shows it idle (Timer 2), and that first read's value.
 *   L n1 K  w1 w2  top1 top2  low1 low2  bcr madr  idleT chcr0
 * No assertions. THE RULE: run here first: `node hwtests/run.js dma-otc-long`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u
#define TW 72

static uint32_t tab1[TW] __attribute__((aligned(16)));
static uint32_t tab2[TW] __attribute__((aligned(16)));

#define STR_(x) #x
#define STR(x) STR_(x)
/* a0 = A1, a1 = n1, a2 = A2, a3 = n2; v0 = Timer 2 just before OTC 1's stores. Each OTC as the fuzzer's op: the value built in $at by one ALU
 * instruction before each store (addiu / lui+ori). */
#define OTCF(MA, NB) " addiu $at, " MA ", 0\n sw $at, 0x10E0($t0)\n addiu $at, " NB ", 0\n sw $at, 0x10E4($t0)\n lui $at, 0x1100\n ori $at, $at, 2\n sw $at, 0x10E8($t0)\n"
#define LONG(name, K) extern "C" uint32_t name(uint32_t a1, uint32_t n1, uint32_t a2, uint32_t n2); \
  __asm__(".set push\n.set noreorder\n.set noat\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    " lui $t0, 0x1F80\n lhu $v0, 0x1120($t0)\n" \
    OTCF("$a0", "$a1") \
    ".rept " STR(K) "\n nop\n.endr\n" \
    OTCF("$a2", "$a3") \
    " jr $ra\n nop\n.set pop\n");
LONG(lk0, 0) LONG(lk1, 1) LONG(lk2, 2) LONG(lk3, 3) LONG(lk4, 4) LONG(lk6, 6) LONG(lk8, 8) LONG(lk12, 12) LONG(lk16, 16) LONG(lk24, 24)
LONG(lk32, 32) LONG(lk48, 48)
typedef uint32_t (*long_t)(uint32_t, uint32_t, uint32_t, uint32_t);
#define NK 12
static const long_t LK[NK] = { lk0, lk1, lk2, lk3, lk4, lk6, lk8, lk12, lk16, lk24, lk32, lk48 };
static const int KS[NK] = { 0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48 };

static void fill() { for (int i = 0; i < TW; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT, chcr0;
static void waitIdle(uint32_t t0) {
    chcr0 = 0xFFFFFFFFu; idleT = 0xFFFF;
    for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (i == 0) chcr0 = c; if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } }
}
static void scan(const uint32_t *tab, int top, int *w, int *low) { *w = 0; *low = -1; for (int i = 0; i < TW; i++) if (tab[i] != PAT) { (*w)++; if (*low < 0) *low = i; } if (*low >= 0) *low = (top - *low) * 4; }

int main() {
    printf("\ndma/dma-otc-long\n");
    printf("An OTC right behind a long one, warm, the fuzzer's store form: L n1 K  w1 w2  top1 top2  low1 low2  bcr madr  idleT chcr0. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t dpcr = read32(DPCR);
    write32(DPCR, dpcr | 0x08000000u);
    const int T1 = TW - 2, T2 = TW - 2;
    const uint32_t A1 = ((uint32_t)&tab1[T1]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[T2]) & 0xFFFFFF;
    static const uint32_t N1[4] = { 1, 16, 32, 48 };
    for (int ni = 0; ni < 4; ni++) for (int k = 0; k < NK; k++) {
        const uint32_t n1 = N1[ni];
        for (int rep = 0; rep < 2; rep++) { fill(); const uint32_t t0 = LK[k](A1, n1, A2, 31); waitIdle(t0); }
        int w1, w2, l1, l2; scan(tab1, T1, &w1, &l1); scan(tab2, T2, &w2, &l2);
        printf("L %u %d  %d %d  %06x %06x  %d %d  %08x %06x  %u %08x\n", (unsigned)n1, KS[k], w1, w2, (unsigned)(tab1[T1] & 0xFFFFFF), (unsigned)(tab2[T2] & 0xFFFFFF),
               l1, l2, (unsigned)read32(0x1F8010E4u), (unsigned)read32(0x1F8010E0u), (unsigned)idleT, (unsigned)chcr0);
    }
    write32(DPCR, dpcr);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-long: Done.\n");
    for (;;) VSync(0);
}
