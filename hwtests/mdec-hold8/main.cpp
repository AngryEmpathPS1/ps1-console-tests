/*
 * mdec/mdec-hold8 - WHEN A HELD MONO BLOCK COMES OUT ONCE THE CPU OPENS ROOM: a fixed wait, a clock's next edge, or room for the
 * whole block? (2026-12-20, the zero-reach session; the owner is AngryEmpath; KNOWN-OPEN 38254bd9.)
 *
 * WHY. land_monohold (v0.377.520): a mono decode's next block comes out while no more than 32 words are out, and at 8 bpp a held
 * block comes MDEC_MONO_RELEASE8 = 185 cycles after the room opens (fitted to hwtests/mdec-dma1late2's DMA1 rows; the 7502's best
 * 170), at 4 bpp at once. Why is not known. Three shapes: A a fixed restart cost (the same wait whatever the pace or the phase);
 * B the next edge of a 256-cycle half-block clock (the wait swings 0 .. 255 with the phase of the read that opens room); C the block
 * waits for room for all its 16 words (31 left is not room: it never comes while they stay).
 *
 * WHAT IT DOES. Tables loaded. Each trial: a CPU-fed padded 32-word mono command of n DC-only blocks (8 bpp n4: 64 words, of which
 * 48 come out and the last block waits; 4 bpp n8: 64 words, 40 out), the MDEC's data-out request enabled (control bit 29, DMA1
 * not started), ~8,000 cycles for the decoder to stop; then q cycles more, then the CPU reads the data port k times with p cycles
 * between reads (k = 17 at 8 bpp: 31 left; 9 at 4 bpp: 31 left), and polls status bit 27 (data-out request: 32 words out) until it
 * sets: "H depth q p: rel" = the cycles from the k-1'th read (the one that left 32) to the poll that saw the bit, four trials each.
 * Rows: 8 bpp q = 0, 32 .. 224 (p 0); 8 bpp p = 40, 120 (q 0); 4 bpp q 0, 64, 128 (p 0). A poll turn is ~12 cycles. 60,000 = never.
 *
 * READ IT LIKE THIS. A: rel the same in every 8 bpp row (~185 less the 17th read). B: rel moving with q, by up to 256, in a sawtooth.
 * C: 60000 (never) at 8 bpp. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-hold8 --raw`.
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
    printf("H %dbpp q%u p%u:", depth ? 8 : 4, (unsigned)q, (unsigned)p);
    for (int r = 0; r < 4; r++) printf(" %u", (unsigned)trial(depth, n, q, p, k));
    printf("\n");
}

int main() {
    printf("\nmdec/mdec-hold8\n");
    printf("A held mono block's release after the CPU opens room: bit 27 polled after k reads. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    for (uint32_t q = 0; q < 256; q += 32) row(1, 4, q, 0, 17);
    row(1, 4, 0, 40, 17);
    row(1, 4, 0, 120, 17);
    row(0, 8, 0, 0, 9);
    row(0, 8, 64, 0, 9);
    row(0, 8, 128, 0, 9);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    mdec_reset();
    printf("\nmdec/mdec-hold8: Done.\n");
    for (;;) VSync(0);
}
