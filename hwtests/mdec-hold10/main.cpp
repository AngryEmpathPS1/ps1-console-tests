/*
 * mdec/mdec-hold10 - DOES A RELEASED MONO BLOCK COME OUT HALF AT ONCE, OR A WORD AT A TIME? (2026-12-20, the zero-reach session; the
 * owner is AngryEmpath; KNOWN-OPEN 38254bd9.)
 *
 * WHY. hwtests/mdec-hold8 / hold9 (7001 = 7501-u2 = 7502): one word past 32 out, status bit 27 comes back 18-25 cycles on, whoever
 * reads and however the command came - the released block's first word at once. hwtests/mdec-dma1late2: DMA1 at 24 words waits
 * ~150 for its 4th block, which needs 8 more words visible. Half at once: every k below 18. A word every ~19: 18, 37, 75, 150.
 *
 * WHAT IT DOES. hold8's trial (CPU-fed padded command, control bit 29, ~8,000 cycles, the CPU reads k words, bit 27 polled; rel from
 * the k-1'th read): 8 bpp n4 (48 out) k = 17, 18, 20, 24 (1, 2, 4, 8 words wanted); 4 bpp n8 (40 out) k = 9, 10, 12, 16.
 * "H depth k: rel" four trials. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold10 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

#define MDEC_STAT 0x1F801824
#define MDEC_DATA 0x1F801820
#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)

static void resetMdec() { mdec_ctrl(1u << 31); VR32(MDEC_STAT); VR32(MDEC_STAT); VR32(MDEC_STAT); }
static void feed(uint32_t v) { uint32_t g = 0; while ((VR32(MDEC_STAT) & (1u << 30)) && ++g < 20000) { } write32(MDEC_DATA, v); }
static void waitc(uint32_t c) { uint32_t acc = 0; uint16_t lt = T2; while (acc < c) { const uint16_t t = T2; acc += (uint16_t)(t - lt); lt = t; } }

static uint32_t __attribute__((noinline)) trial(int depth, int n, uint32_t q, uint32_t p, int k) {
    resetMdec();
    mdec_ctrl(1u << 29);
    write32(MDEC_DATA, (1u << 29) | ((uint32_t)depth << 27) | 32u);
    for (int i = 0; i < 32; i++) feed(i < n ? ((0xFE00u << 16) | (1u << 10) | ((uint32_t)(i * 37 + 11) & 0xFF)) : 0xFE00FE00u);
    waitc(8000 + q);
    uint16_t tk = 0;
    for (int i = 0; i < k; i++) {
        if (p) waitc(p);
        if (i == k - 2) tk = T2;
        VR32(MDEC_DATA);
    }
    uint32_t rel = 0; uint16_t lt = tk;
    for (;;) {
        const uint16_t t = T2; rel += (uint16_t)(t - lt); lt = t;
        if (VR32(MDEC_STAT) & (1u << 27)) break;
        if (rel > 60000) { rel = 60000; break; }
    }
    { uint32_t g = 0; while (++g < 4000) { if (!(VR32(MDEC_STAT) & 0x80000000u)) VR32(MDEC_DATA); } }
    resetMdec();
    return rel;
}
static void row(int depth, int n, uint32_t q, uint32_t p, int k) {
    printf("H %dbpp k%d:", depth ? 8 : 4, k);
    for (int r = 0; r < 4; r++) printf(" %u", (unsigned)trial(depth, n, q, p, k));
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold10\n");
    printf("A released mono block: at once or a word at a time? bit 27 after k reads. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    { static const int k8[] = { 17, 18, 20, 24 }, k4[] = { 9, 10, 12, 16 };
      for (int i = 0; i < 4; i++) row(1, 4, 0, 0, k8[i]);
      for (int i = 0; i < 4; i++) row(0, 8, 0, 0, k4[i]); }
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold10: Done.\n");
    for (;;) VSync(0);
}
