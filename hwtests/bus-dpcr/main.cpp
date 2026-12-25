/*
 * bus/bus-dpcr - what DPCR and DICR hold in the bus-blocks harness: as the runner leaves them, and as its blocks run. (2026-12-24, the clock-map session, AngryEmpath's project.)
 *
 * WHY. bus-blocks, -practice, -forms and the gap tests only set the enable bits over what they find, so the channels' priorities are the ones that were there before. This prints them.
 *
 * WHAT IT DOES. Reads DPCR (1F8010F0h) and DICR (1F8010F4h) first of all, then sets DPCR as those programs do (| 08888888h) and reads both again, puts DPCR back and reads it a last time. Then each channel's priority, bits 0 to 2 of its nibble (0 the highest), as the blocks run.
 * No assertions - compare against your emulator. THE RULE: run it here first: `node hwtests/run.js bus-dpcr`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
static uint32_t r32(uint32_t a) { return *(volatile uint32_t*)a; }
static void w32(uint32_t a, uint32_t v) { *(volatile uint32_t*)a = v; }
int main() {
    const uint32_t d0 = r32(0x1F8010F0u), i0 = r32(0x1F8010F4u);
    EnterCriticalSection();
    w32(0x1F8010F0u, d0 | 0x08888888u);
    const uint32_t d1 = r32(0x1F8010F0u), i1 = r32(0x1F8010F4u);
    w32(0x1F8010F0u, d0);
    const uint32_t d2 = r32(0x1F8010F0u);
    ExitCriticalSection();
    printf("\nbus/bus-dpcr\n");
    printf("DPCR and DICR as found, as the blocks run, DPCR put back. No assertions - compare against your emulator.\n\n");
    printf("  found   DPCR %08x DICR %08x\n", (unsigned)d0, (unsigned)i0);
    printf("  blocks  DPCR %08x DICR %08x\n", (unsigned)d1, (unsigned)i1);
    printf("  back    DPCR %08x\n", (unsigned)d2);
    printf("  priority of channel 0 1 2 3 4 5 6:"); for (int c = 0; c < 7; c++) printf(" %d", (int)((d1 >> (4 * c)) & 7)); printf("\n");
    printf("\nbus/bus-dpcr: Done.\n");
    for (;;) VSync(0);
}
