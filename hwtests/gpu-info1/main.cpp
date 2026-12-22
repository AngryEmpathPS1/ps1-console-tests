/*
 * gpu/gpu-info1 - WHAT GPUSTAT AND GP1(10h) SAY BACK OF WHAT WAS WRITTEN (queue session, 2026-12-21; main's order after mutation batch 5: the seven
 * thin kills get a second row). Two thin kills of the GPU part: gpu-stat-depth24-bit (GPUSTAT bit 21 lands on bit 22: scanout alone saw it) and
 * gpu-texwin-offx-shift (GP0(E2h)'s X offset read from bits 9-13: gpufuzz alone) - the second also covers the other GP0(E1h..E5h) settings'
 * read-back. Nothing here draws.
 *   DM <m> stat=<GPUSTAT & 007F4000h>   GP1(08h) = m for m = 00h .. FFh: bits 14 (reverse flag) and 16..22 (hres 2, hres 1, vres, mode, depth, interlace)
 *                                       as read back (bits 13 and 31 follow the field / the beam: left out; the display is turned on first, GP1(03h) = 0)
 *   INFO E2 <w> -> <GPUREAD>   GP0(E2h | w) then GP1(10h): the texture window, 20 bits (mask X 0-4, mask Y 5-9, offset X 10-14, offset Y 15-19)
 *   INFO E3 / E4 <w> -> ...    GP0(E3h | w) / (E4h | w), GP1(11h) / GP1(12h): the draw area's corners (X 10 bits, Y 9 or 10)
 *   INFO E5 <w> -> ...         GP0(E5h | w), GP1(13h): the draw offset (X 11 bits, Y 11 bits)
 * No assertions - compare against your emulator. THE RULE: `node tools/hwrunner.js gpu-info1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define GP0R    (*(volatile uint32_t*)0x1F801810)
#define GP1R    (*(volatile uint32_t*)0x1F801814)
#define GPUSTAT (*(volatile uint32_t*)0x1F801814)

static uint32_t info(uint32_t what) { GP1R = 0x10000000u | what; return GP0R; }

int main() {
    printf("\ngpu/gpu-info1\n");
    printf("GPUSTAT's display-mode bits after GP1(08h) = 00h..FFh, and GP1(10h..13h)'s read-back of GP0(E2h..E5h)\n\n");
    EnterCriticalSection();
    GP1R = 0x03000000u;                                    /* display on */
    for (uint32_t m = 0; m < 256; m++) {
        GP1R = 0x08000000u | m;
        volatile uint32_t d = GPUSTAT; (void)d;
        const uint32_t s = GPUSTAT;
        printf("DM %02x stat=%08x\n", (unsigned)m, (unsigned)(s & 0x007F4000u));
    }
    GP1R = 0x08000001u;
    static const uint32_t win[10] = { 0x00000, 0x0001F, 0x003E0, 0x07C00, 0xF8000, 0xFFFFF, 0x12345, 0xABCDE, 0x08421, 0x35AD6 };
    for (int i = 0; i < 10; i++) { GP0R = 0xE2000000u | win[i]; printf("INFO E2 %05x -> %06x\n", (unsigned)win[i], (unsigned)(info(2) & 0xFFFFFFu)); }
    static const uint32_t area[8] = { 0x00000, 0xFFFFF, 0x55555, 0xAAAAA, 0x003FF, 0x7FC00, 0x28060, 0x0F3C7 };
    for (int i = 0; i < 8; i++) { GP0R = 0xE3000000u | area[i]; printf("INFO E3 %05x -> %06x\n", (unsigned)area[i], (unsigned)(info(3) & 0xFFFFFFu)); }
    for (int i = 0; i < 8; i++) { GP0R = 0xE4000000u | area[i]; printf("INFO E4 %05x -> %06x\n", (unsigned)area[i], (unsigned)(info(4) & 0xFFFFFFu)); }
    static const uint32_t off[8] = { 0x000000, 0x3FFFFF, 0x155555, 0x2AAAAA, 0x0007FF, 0x3FF800, 0x0140E0, 0x1ABCDE };
    for (int i = 0; i < 8; i++) { GP0R = 0xE5000000u | off[i]; printf("INFO E5 %06x -> %06x\n", (unsigned)off[i], (unsigned)(info(5) & 0xFFFFFFu)); }
    GP0R = 0xE2000000u; GP0R = 0xE3000000u; GP0R = 0xE4000000u | (319u | (239u << 10)); GP0R = 0xE5000000u;
    ExitCriticalSection();
    printf("\ngpu/gpu-info1: Done.\n");
    for (;;) VSync(0);
    return 0;
}
