/*
 * dma/dma-otc-pair - an OTC started right behind another, warm: which of the second OTC's register stores take (2026-12-03, the dma-bus
 * session; the SCPH-7001 scoreboard r1, case 900000-23, the console fuzzer's verbose run C:/psx-fuzz/score/r1/verbose-1796322222773).
 *
 * WHY. In 900000-23's warm run the 7001 ran `OTC (614h, BCR 1)` then at once `MADR 7FCh, BCR 1Fh, CHCR 11000002h`: the console wrote ONE word,
 * FFFFFFh at 7FCh - the second OTC's MADR took, its BCR did not (the first's 1 was used) - where this core wrote all 31 (784h-7FCh). And a CHCR
 * read three instructions behind the NEXT OTC's start read it done on the console, busy here. psx-spx: an OTC (SyncMode 0, no chopping) changes
 * neither MADR nor BCR. So: when is the second OTC's BCR (or MADR) store lost?
 * WHAT IT DOES. Warm (each trial run twice, the second kept), DMA6 enabled: OTC 1 (MADR A1, BCR n1, CHCR 11000002h), K nops (0-12), then
 * OTC 2's three stores in order v: v0 MADR, BCR, CHCR; v1 BCR, MADR, CHCR; then CHCR polled idle (bounded), BCR / MADR read, and the two tables
 * read back (both filled with A5A5A5A5h first): how many words OTC 2's table got (w2), its top word, its lowest written word's address, and
 * whether OTC 1's table was written (w1). A2's table is 31 words (BCR 1Fh), A1's n1 words. Also the cycles from just before OTC 1's stores to the
 * first CHCR read that shows it idle, and that first read's value (Timer 2).
 *   P v n1 K  w1 w2 top2 low2off  bcr madr  idleT chcr0
 * No assertions. THE RULE: run here first: `node hwtests/run.js dma-otc-pair`.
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
/* a0 = A1, a1 = n1, a2 = A2, a3 = n2; returns Timer 2 read just before OTC 1's stores in v0, the first CHCR read in v1 is done in C */
#define PAIR(name, K, V) extern "C" uint32_t name(uint32_t a1, uint32_t n1, uint32_t a2, uint32_t n2); \
  __asm__(".set push\n.set noreorder\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    " lui $t0, 0x1F80\n lui $t1, 0x1100\n ori $t1, $t1, 2\n lhu $v0, 0x1120($t0)\n" \
    " sw $a0, 0x10E0($t0)\n sw $a1, 0x10E4($t0)\n sw $t1, 0x10E8($t0)\n" \
    ".rept " STR(K) "\n nop\n.endr\n" \
    V \
    " sw $t1, 0x10E8($t0)\n" \
    " jr $ra\n nop\n.set pop\n");
#define V0 " sw $a2, 0x10E0($t0)\n sw $a3, 0x10E4($t0)\n"
#define V1 " sw $a3, 0x10E4($t0)\n sw $a2, 0x10E0($t0)\n"
#define ROWS(P, V) PAIR(P##0, 0, V) PAIR(P##1, 1, V) PAIR(P##2, 2, V) PAIR(P##3, 3, V) PAIR(P##4, 4, V) PAIR(P##5, 5, V) PAIR(P##6, 6, V) \
                   PAIR(P##8, 8, V) PAIR(P##10, 10, V) PAIR(P##12, 12, V)
ROWS(pa, V0) ROWS(pb, V1)
typedef uint32_t (*pair_t)(uint32_t, uint32_t, uint32_t, uint32_t);
static const pair_t PA[10] = { pa0, pa1, pa2, pa3, pa4, pa5, pa6, pa8, pa10, pa12 };
static const pair_t PB[10] = { pb0, pb1, pb2, pb3, pb4, pb5, pb6, pb8, pb10, pb12 };
static const int KS[10] = { 0, 1, 2, 3, 4, 5, 6, 8, 10, 12 };

static void fill() { for (int i = 0; i < 64; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT, chcr0;
static void waitIdle(uint32_t t0) {
    chcr0 = 0xFFFFFFFFu; idleT = 0xFFFF;
    for (int i = 0; i < 2000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (i == 0) chcr0 = c; if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } }
}

int main() {
    printf("\ndma/dma-otc-pair\n");
    printf("Two OTCs back to back, warm: P v n1 K  w1 w2 top2 low2off  bcr madr  idleT chcr0. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t dpcr = read32(DPCR);
    write32(DPCR, dpcr | 0x08000000u);
    const uint32_t A1 = ((uint32_t)&tab1[32]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[62]) & 0xFFFFFF;
    static const uint32_t N1[2] = { 1, 16 };
    for (int v = 0; v < 2; v++) for (int ni = 0; ni < 2; ni++) for (int k = 0; k < 10; k++) {
        const pair_t f = v ? PB[k] : PA[k];
        const uint32_t n1 = N1[ni];
        for (int rep = 0; rep < 2; rep++) {
            fill();
            const uint32_t t0 = f(A1, n1, A2, 31);
            waitIdle(t0);
        }
        int w1 = 0, w2 = 0, low = -1;
        for (int i = 0; i < 64; i++) { if (tab1[i] != PAT) w1++; if (tab2[i] != PAT) { w2++; if (low < 0) low = i; } }
        printf("P %d %u %d  %d %d %06x %d  %08x %06x  %u %08x\n", v, (unsigned)n1, KS[k], w1, w2, (unsigned)(tab2[62] & 0xFFFFFF),
               low < 0 ? -1 : (62 - low) * 4, (unsigned)read32(0x1F8010E4u), (unsigned)read32(0x1F8010E0u), (unsigned)idleT, (unsigned)chcr0);
    }
    write32(DPCR, dpcr);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-pair: Done.\n");
    for (;;) VSync(0);
}
