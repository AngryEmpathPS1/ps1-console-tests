/*
 * gpu/gpu-a0mdec - FF9'S MOVIE COLUMN UPLOAD BESIDE THE MDEC'S CHANNELS: what does DMA0 (and DMA1), started and waiting or
 * moving words, cost a DMA2 upload's blocks? (2026-11-15, the GPU session.)
 *
 * WHY. hwtests/mdec-replay (six consoles): each 168 x 16-word DMA2 upload of FF9's movie takes 5,745-5,844 cycles beside the
 * MDEC, v0.377.355 4,674-4,796. Alone it is ~4,800 on both (hwtests/gpu-a0ff9), under any poll loop (hwtests/gpu-a0ff9p, three
 * consoles the same bytes: two, three or four I/O reads a turn all 4,743-4,826). So the ~1,000 cycles - 6 a block - are the
 * MDEC's channels. In the replay DMA1 has ended before the upload starts, and with no reader the MDEC's output fills and DMA0
 * stops asking: for most of the upload DMA0 is STARTED AND WAITING, not moving words.
 *
 * WHAT IT DOES. gpu-a0ff9's upload (GP0(A0h) 24 x 224, DMA2 SyncMode 1, 168 blocks of 16 words, FF9's display, in the vertical
 * blanking; DPCR 3B3BBBBBh as the game), timed from the CHCR store to bit 24 clear (CHCR2 and Timer 2 read a turn), with:
 *   M0  nothing else (the base)
 *   M1  DMA0 started (SyncMode 1, 48 blocks of 32), the MDEC not asking (its DMA-in enable off)
 *   M2  DMA1 started (96 blocks of 32), the MDEC idle
 *   M3  both
 *   M4  a 16-macroblock 24-bit decode command and DMA0, no DMA1; the upload 20,000 cycles later (the MDEC stalled on its
 *       output, DMA0 waiting - the replay's state)
 *   M5  the same, the upload at once (DMA0 moving its first blocks)
 *   M6  the command with DMA0 and DMA1 both, the upload 3,000 cycles in (both moving)
 * Four start points each (271 cycles apart): min..max, and the words DMA0 and DMA1 moved during the last upload (their MADRs
 * before and after). The macroblocks: six blocks of a DC, 30 coefficients and FE00h (96 words a macroblock, no padding).
 *   M <n> len <min>..<max> d0 <words> d1 <words>
 * Every wait has a time limit; the channels are stopped and the MDEC reset after each case. No assertions.
 *
 * READ IT. M1 / M4 over M0 is what a started, waiting DMA0 costs the upload; M5 / M6 less that, by their words, what a moving
 * block costs.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-a0mdec --emu --lock=0 --raw`.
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
#define MDEC_CMD R32(0x1F801820u)
#define MDEC_CTL R32(0x1F801824u)
#define D0_MADR R32(0x1F801080u)
#define D0_BCR  R32(0x1F801084u)
#define D0_CHCR R32(0x1F801088u)
#define D1_MADR R32(0x1F801090u)
#define D1_BCR  R32(0x1F801094u)
#define D1_CHCR R32(0x1F801098u)

#define NMB 16
static uint32_t in[NMB * 96];
static uint32_t out[NMB * 192];
static uint32_t buf[2688];

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { const uint16_t t = T2; clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() { const uint32_t t0 = now(); while ((GP1 & 0x14000000u) != 0x14000000u && now() - t0 < 4000000u) {} }
static void spin(uint32_t n) { const uint32_t t0 = now(); while (now() - t0 < n) {} }
static uint32_t g_d0, g_d1;

static void mdecOff() {
    D0_CHCR = 0; D1_CHCR = 0;
    MDEC_CTL = 0x80000000u;
    spin(200);
}

static uint32_t __attribute__((noinline)) upload(uint32_t wait, int m) {
    waitReady();
    I_STAT = ~1u;
    { const uint32_t t0 = now(); while (!(I_STAT & 1u) && now() - t0 < 2000000u) {} }
    spin(wait);
    MDEC_CTL = 0x80000000u;
    D0_MADR = (uint32_t)in & 0xFFFFFFu; D0_BCR = ((NMB * 96u / 32u) << 16) | 32u;
    D1_MADR = (uint32_t)out & 0xFFFFFFu; D1_BCR = ((NMB * 192u / 32u) << 16) | 32u;
    switch (m) {
        case 1: D0_CHCR = 0x01000201u; break;
        case 2: D1_CHCR = 0x01000200u; break;
        case 3: D0_CHCR = 0x01000201u; D1_CHCR = 0x01000200u; break;
        case 4: case 5: MDEC_CTL = 0x40000000u; MDEC_CMD = 0x30000000u | (NMB * 96u); D0_CHCR = 0x01000201u; if (m == 4) spin(20000); break;
        case 6: MDEC_CTL = 0x60000000u; D1_CHCR = 0x01000200u; MDEC_CMD = 0x30000000u | (NMB * 96u); D0_CHCR = 0x01000201u; spin(3000); break;
        default: break;
    }
    GP1 = 0x04000000u; GP0 = 0x01000000u;
    GP0 = 0xA0000000u; GP0 = 24u; GP0 = (224u << 16) | 24u;
    GP1 = 0x04000002u;
    R32(0x1F8010A0u) = (uint32_t)buf & 0xFFFFFFu;
    R32(0x1F8010A4u) = 0x00A80010u;
    volatile uint32_t* const ch = (volatile uint32_t*)0x1F8010A8u;
    const uint32_t a0 = D0_MADR, a1 = D1_MADR;
    uint16_t l = T2; uint32_t c = 0;
    *ch = 0x01000201u;
    for (uint32_t g = 0; g < 2000000u && (*ch & 0x01000000u); g++) { const uint16_t x = T2; c += (uint16_t)(x - l); l = x; }
    { const uint16_t x = T2; c += (uint16_t)(x - l); }
    g_d0 = ((D0_MADR - a0) & 0xFFFFFFu) >> 2; g_d1 = ((D1_MADR - a1) & 0xFFFFFFu) >> 2;
    GP1 = 0x04000000u;
    lastT = T2;
    mdecOff();
    return c;
}

int main() {
    printf("\ngpu/gpu-a0mdec\nFF9's column upload (A0h 24 x 224 by DMA2, 168 blocks of 16) beside the MDEC's channels: CHCR store to bit 24 clear,\nand the words DMA0 and DMA1 moved during it.\n\n");
    for (uint32_t i = 0; i < 2688; i++) buf[i] = (i * 0x00010001u) ^ 0x7C1F03E0u;
    {
        uint16_t* hw = (uint16_t*)in; int n = 0;
        for (int b = 0; b < NMB * 6; b++) {
            hw[n++] = (uint16_t)((1 << 10) | ((b * 37) & 0xFF));
            for (int k = 1; k <= 30; k++) hw[n++] = (uint16_t)((((k + b) & 3) - 1) & 0x3FF);
            hw[n++] = 0xFE00;
        }
    }
    EnterCriticalSection();
    const uint16_t m2 = R16(0x1F801124u);
    const uint32_t dpcr0 = R32(0x1F8010F0u);
    R16(0x1F801124u) = 0;
    lastT = T2; clk = 0;
    R32(0x1F8010F0u) = 0x3B3BBBBBu;
    GP1 = 0x05000000u; GP1 = 0x06C58258u; GP1 = 0x0703E018u; GP1 = 0x08000011u; GP1 = 0x03000000u;
    GP0 = 0xE6000000u;
    mdecOff();
    for (int m = 0; m < 7; m++) upload(2000, m);   /* the code warm */
    for (int m = 0; m < 7; m++) {
        uint32_t lo = 0xFFFFFFFFu, hi = 0;
        for (uint32_t j = 0; j < 4; j++) { const uint32_t t = upload(2000u + 271u * j, m); lo = t < lo ? t : lo; hi = t > hi ? t : hi; }
        const uint32_t d0 = g_d0, d1 = g_d1;
        ExitCriticalSection();
        printf("M %d len %u..%u d0 %u d1 %u\n", m, (unsigned)lo, (unsigned)hi, (unsigned)d0, (unsigned)d1);
        EnterCriticalSection();
    }
    mdecOff();
    R32(0x1F8010F0u) = dpcr0;
    R16(0x1F801124u) = m2;
    ExitCriticalSection();
    printf("\ngpu/gpu-a0mdec: Done.\n");
    for (;;) VSync(0);
}
