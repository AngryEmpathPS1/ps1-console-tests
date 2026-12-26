/*
 * gpu/gpu-nop60 - nugget's gpu-nop, its last FIFO row: 64 words of GP0(60h) behind a 512x256 copy, then "is the GPU ready?" - with a
 * time limit (2026-12-26, GPU timing 2)
 *
 * WHY. gpu-copy-take2's S rows say on four consoles that 64 words of 60h behind a copy leave the GPU waiting for a word (GPUSTAT bit 26
 * clear), so gpu-nop, which waits for that bit without a limit, must hang there. Its author reported that it ran on, on an SCPH-5501 and an
 * SCPH-1000. My rows stored slower than its loop does and with GP1(04h) = 0. This is its own sequence: GP1(00h) and the drawing state,
 * GP1(04h) = 1, the wait, the copy, Timer 2 set up (sysclk / 8), then the store loop, compiled from the same C.
 *
 * WHAT IT DOES. Per row: op, whether the copy goes first (busy 1) or not (0), the words M; then the count the loop took (Timer 2, /8) and
 * after 500,000 cycles GPUSTAT bits 26 and 28 and how many GP0(00h) words it takes until bit 26 sets (0 if it was; 99 if 40 do not).
 *
 * READ IT LIKE THIS. O op busy M ticks b26 b28 words, 4 tries each. b26 0 is a GPU waiting for the rest of a command: gpu-nop would hang.
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-nop60 --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GPU_DATA   (*(volatile uint32_t *)0xBF801810u)
#define GPU_STATUS (*(volatile uint32_t *)0xBF801814u)
#define T2V (*(volatile uint16_t *)0xBF801120u)
#define T2M (*(volatile uint16_t *)0xBF801124u)
#define T2T (*(volatile uint16_t *)0xBF801128u)

static bool ready(uint32_t n) { while (n--) if (GPU_STATUS & 0x04000000u) return true; return false; }
static void spin(uint32_t n) { for (volatile uint32_t i = 0; i < n; i++) {} }
static void reset() {
    GPU_STATUS = 0x00000000u; GPU_STATUS = 0x03000001u;
    GPU_DATA = 0xE1000000u | 0x0605u; GPU_DATA = 0xE2000000u; GPU_DATA = 0xE3000000u; GPU_DATA = 0xE4000000u | (511u << 10) | 1023u; GPU_DATA = 0xE5000000u; GPU_DATA = 0xE6000000u;
}
/* gpu-nop's burstTicks, word for word but for the wait's limit and the count */
static uint32_t __attribute__((noinline)) burst(uint32_t op, int busy, uint32_t m) {
    reset();
    GPU_STATUS = 0x04000001u;
    if (busy) {
        ready(400000);
        GPU_DATA = 0x80000000u;
        GPU_DATA = (0 << 16) | 0;
        GPU_DATA = (256u << 16) | 0;
        GPU_DATA = (256u << 16) | 512u;
    }
    T2T = 0xffff; T2M = 0x0200; T2V = 0;
    for (uint32_t i = 0; i < m; i++) GPU_DATA = op << 24;
    return T2V;
}

int main() {
    printf("\ngpu/gpu-nop60\n");
    printf("O op busy M ticks b26 b28 words: nugget gpu-nop's burst (M words of op alone, behind a 512x256 copy or not), then GPUSTAT 26 and 28 and\n");
    printf("the GP0(00h) words until 26 sets. b26 0: gpu-nop would wait for ever. No assertions.\n\n");
    static const uint8_t OPS[4] = { 0x60, 0x68, 0x03, 0x00 };
    static const uint8_t MS[4] = { 63, 64, 65, 66 };
    EnterCriticalSection();
    for (int o = 0; o < 4; o++) for (int b = 0; b < 2; b++) for (int m = 0; m < 4; m++) for (int k = 0; k < 4; k++) {
        const uint32_t t = burst(OPS[o], b, MS[m]);
        spin(60000);
        const uint32_t s = GPU_STATUS; int w = 0;
        if (!(s & 0x04000000u)) for (w = 1; w <= 40; w++) { GPU_DATA = 0; spin(200); if (GPU_STATUS & 0x04000000u) break; }
        printf("O %02x %d %d %u %d %d %d\n", OPS[o], b, MS[m], (unsigned)t, (int)((s >> 26) & 1), (int)((s >> 28) & 1), w > 40 ? 99 : w);
    }
    reset();
    ExitCriticalSection();
    printf("\ngpu/gpu-nop60: Done.\n");
    for (;;) VSync(0);
}
