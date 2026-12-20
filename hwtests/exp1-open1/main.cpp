/*
 * mem/exp1-open1 - WHAT AN EXPANSION 1 READ GIVES WHEN NOTHING DRIVES THE BUS (2026-12-20, the tooling session; main's ask after mutation
 * batch 4: the mutant mem-exp1-openbus - an empty EXP1 word read returning 0 and not FFFFFFFFh, src/psx.js "no cart -> open bus, reads FF" -
 * was killed by the `state` gate alone, since no gate prints an empty EXP1 word).
 *
 * WHAT IT DOES. Reads KSEG1 1F000000h + off with lw, lhu, lbu (and the three odd-byte lbu of the first word) at off = 0, 4, 20h, 84h (the pre-boot
 * ID's place, "works ONLY if present"), 1000h, 7FFFCh (the last word of the 512 KB window the BIOS sets: a read past it is a BUS ERROR, which hung this program' first draft at 7FFFFCh on the core: one read each, nothing beyond). Nothing is written. Every read is bracketed
 * by nothing: the values only. Also prints EXP1 base / delay registers (1F801000h / 1F801008h), which the BIOS sets.
 *   "EXP1 REG base=<v> delay=<v>"
 *   "EXP1 W <off> <word>"  "EXP1 H <off> <half>" "EXP1 B <off> <b0> <b1> <b2> <b3>"   (each B row: lbu at off, +1, +2, +3)
 * A console with a CARTRIDGE in the parallel port (a GameShark, the Pico cart) answers from it: its rows are not the empty bus. The consoles
 * without one are SCPH-7502, 9001, 101 and the like; THE RULE: `node tools/hwrunner.js exp1-open1 --emu --lock` first. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

int main() {
    printf("\nmem/exp1-open1\n");
    printf("Expansion 1 reads at 1F000000h + off with nothing (or something) on the bus: lw, lhu, lbu. Nothing is written.\n\n");
    EnterCriticalSection();
    printf("EXP1 REG base=%08X delay=%08X\n", (unsigned)(*(volatile uint32_t*)0xBF801000u), (unsigned)(*(volatile uint32_t*)0xBF801008u));
    static const uint32_t offs[6] = { 0x0, 0x4, 0x20, 0x84, 0x1000, 0x7FFFC };
    for (int i = 0; i < 6; i++) {
        const uint32_t a = 0xBF000000u + offs[i];
        const uint32_t w = *(volatile uint32_t*)a;
        const uint32_t h0 = *(volatile uint16_t*)a, h2 = *(volatile uint16_t*)(a + 2);
        const uint32_t b0 = *(volatile uint8_t*)a, b1 = *(volatile uint8_t*)(a + 1), b2 = *(volatile uint8_t*)(a + 2), b3 = *(volatile uint8_t*)(a + 3);
        printf("EXP1 W %06X %08X\n", (unsigned)offs[i], (unsigned)w);
        printf("EXP1 H %06X %04X %04X\n", (unsigned)offs[i], (unsigned)h0, (unsigned)h2);
        printf("EXP1 B %06X %02X %02X %02X %02X\n", (unsigned)offs[i], (unsigned)b0, (unsigned)b1, (unsigned)b2, (unsigned)b3);
    }
    ExitCriticalSection();
    printf("mem/exp1-open1: Done.\n");
    for (;;) VSync(0);
}
