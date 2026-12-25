/*
 * gpu/gpu-a0ff9p - FF9'S MOVIE COLUMN UPLOAD ALONE UNDER SEVEN POLL LOOPS: is the 18% the replay read beside the MDEC the
 * replay's own I/O reads? (2026-11-15, the GPU session.)
 *
 * WHY. hwtests/mdec-replay (six consoles): each 168 x 16-word DMA2 upload takes 5,745-5,844 cycles, v0.377.355 4,674-4,796.
 * hwtests/gpu-a0ff9, the same upload with no MDEC: 4,768-4,861 on the consoles and 4,753-4,862 here, in the blanking and in
 * the picture - so not the intake. The two differ in DMA0 running beside it AND in the loop that waits: gpu-a0ff9 reads
 * CHCR2 and Timer 2 a turn; the replay reads Timer 2, CHCR0 and CHCR2 a turn (three I/O reads back to back). The consoles hold
 * a block behind adjacent I/O reads where this core does not (hwtests/dma-arb's IOR rows, gpu-a0poll, gpu-dma-pair).
 *
 * WHAT IT DOES. gpu-a0ff9's upload (GP0(A0h) 24 x 224, DMA2 SyncMode 1, 168 blocks of 16 words, FF9's display, in the vertical
 * blanking), no MDEC, DMA0 idle, timed from the CHCR store to bit 24 clear by Timer 2, under each loop:
 *   P0  CHCR2, T2                 (gpu-a0ff9's)
 *   P1  T2, CHCR0, CHCR2          (the replay's)
 *   P2  T2, CHCR1, CHCR2
 *   P3  T2, CHCR0, CHCR1, CHCR2   (four)
 *   P4  T2, DPCR, CHCR2
 *   P5  CHCR2 alone               (the time from one T2 read before and one after)
 *   P6  T2, 8 nops, CHCR0, CHCR2  (the replay's three with the first apart)
 * Eight start points each (271 cycles apart), min..max, and the turns the loop made at the last.
 *   P <n> len <min>..<max> turns <n>
 * No assertions.
 *
 * READ IT. If P1 reads ~5,800 on the consoles the replay's 18% is its own polls (and the model owed is the I/O read beside
 * a block, not DMA0 against DMA2); if every loop reads ~4,800 it is DMA0.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-a0ff9p --emu --lock=0 --raw`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <stdio.h>

#define R32(a) (*(volatile uint32_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define T2 R16(0x1F801120u)
#define I_STAT R32(0x1F801070u)
#define GP0 R32(0x1F801810u)
#define GP1 R32(0x1F801814u)

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { const uint16_t t = T2; clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() { const uint32_t t0 = now(); while ((GP1 & 0x14000000u) != 0x14000000u && now() - t0 < 4000000u) {} }
static uint32_t* const BUF = (uint32_t*)0x80040000u;
static uint32_t g_turns;

static uint32_t __attribute__((noinline)) upload(uint32_t wait, int p) {
    waitReady();
    I_STAT = ~1u;
    { const uint32_t t0 = now(); while (!(I_STAT & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < wait) {} }
    GP1 = 0x04000000u; GP0 = 0x01000000u;
    GP0 = 0xA0000000u; GP0 = 24u; GP0 = (224u << 16) | 24u;
    GP1 = 0x04000002u;
    R32(0x1F8010A0u) = (uint32_t)BUF & 0xFFFFFFu;
    R32(0x1F8010A4u) = 0x00A80010u;
    volatile uint32_t* const c0 = (volatile uint32_t*)0x1F801088u;
    volatile uint32_t* const c1 = (volatile uint32_t*)0x1F801098u;
    volatile uint32_t* const ch = (volatile uint32_t*)0x1F8010A8u;
    volatile uint32_t* const dp = (volatile uint32_t*)0x1F8010F0u;
    volatile uint16_t* const t2 = (volatile uint16_t*)0x1F801120u;
    uint32_t c = 0, g = 0, sink = 0;
    uint16_t l = *t2;
    *ch = 0x01000201u;
    switch (p) {
        case 0: for (; g < 2000000u && (*ch & 0x01000000u); g++) { const uint16_t x = *t2; c += (uint16_t)(x - l); l = x; } break;
        case 1: for (; g < 2000000u; g++) { const uint16_t x = *t2; c += (uint16_t)(x - l); l = x; sink |= *c0; if (!(*ch & 0x01000000u)) break; } break;
        case 2: for (; g < 2000000u; g++) { const uint16_t x = *t2; c += (uint16_t)(x - l); l = x; sink |= *c1; if (!(*ch & 0x01000000u)) break; } break;
        case 3: for (; g < 2000000u; g++) { const uint16_t x = *t2; c += (uint16_t)(x - l); l = x; sink |= *c0; sink |= *c1; if (!(*ch & 0x01000000u)) break; } break;
        case 4: for (; g < 2000000u; g++) { const uint16_t x = *t2; c += (uint16_t)(x - l); l = x; sink |= *dp; if (!(*ch & 0x01000000u)) break; } break;
        case 5: for (; g < 2000000u && (*ch & 0x01000000u); g++) {} break;
        default: for (; g < 2000000u; g++) { const uint16_t x = *t2; c += (uint16_t)(x - l); l = x;
                     __asm__ volatile("nop; nop; nop; nop; nop; nop; nop; nop");
                     sink |= *c0; if (!(*ch & 0x01000000u)) break; } break;
    }
    { const uint16_t x = *t2; c += (uint16_t)(x - l); }
    GP1 = 0x04000000u;
    g_turns = g + (sink & 0u);
    return c;
}

int main() {
    printf("\ngpu/gpu-a0ff9p\nFF9's column upload alone (A0h 24 x 224 by DMA2, 168 blocks of 16) under seven poll loops: CHCR store to bit 24 clear.\n\n");
    for (uint32_t i = 0; i < 2688; i++) BUF[i] = (i * 0x00010001u) ^ 0x7C1F03E0u;
    EnterCriticalSection();
    const uint16_t m2 = R16(0x1F801124u);
    const uint32_t dpcr0 = R32(0x1F8010F0u);
    R16(0x1F801124u) = 0;
    lastT = T2; clk = 0;
    R32(0x1F8010F0u) = dpcr0 | 0x00000800u;
    GP1 = 0x05000000u; GP1 = 0x06C58258u; GP1 = 0x0703E018u; GP1 = 0x08000011u; GP1 = 0x03000000u;
    GP0 = 0xE6000000u;
    for (int p = 0; p < 7; p++) upload(2000, p);   /* the code warm */
    for (int p = 0; p < 7; p++) {
        uint32_t lo = 0xFFFFFFFFu, hi = 0;
        for (uint32_t j = 0; j < 8; j++) { const uint32_t t = upload(2000u + 271u * j, p); lo = t < lo ? t : lo; hi = t > hi ? t : hi; }
        const uint32_t turns = g_turns;
        ExitCriticalSection();
        printf("P %d len %u..%u turns %u\n", p, (unsigned)lo, (unsigned)hi, (unsigned)turns);
        EnterCriticalSection();
    }
    R32(0x1F8010F0u) = dpcr0;
    R16(0x1F801124u) = m2;
    ExitCriticalSection();
    printf("\ngpu/gpu-a0ff9p: Done.\n");
    for (;;) VSync(0);
}
