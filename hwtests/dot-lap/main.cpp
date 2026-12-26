/*
 * timers/dot-lap - how many dots is a lap of Timer 0 on the dot clock with reset at target? (2026-12-26, zero-reach; behind irq-race3)
 *
 * WHY. irq-race3's LEAD rows: behind the reset the count read a dot lower than without it on the SCPH-9001, whose display stood at 512 dots, and not on the 1001, 5501 and 7001, at 256. On the system clock a
 * lap is T + 2 counts (the reset takes two), on /8 and on HBlanks T. So a reset takes the ticks of the first few cycles, and a fast dot clock loses one: at which widths?
 *
 * WHAT IT DOES. Interrupts off. For each width (256, 320, 368, 512, 640 dots) and target (20, 50): Timer 0 on the dot clock, reset and interrupt at the target, repeat; I_STAT polled and acknowledged for 300
 * lines counted on Timer 1: the interrupts. Then the free count over the same lines: dots a line. dots / interrupts = the lap (to about 0.1%). No assertions. THE RULE (hwtests/README.md): run here first.
 */
#include <common.h>
#include <psxapi.h>
#include <gpu.h>
#include <io.h>
#define I_STAT 0x1F801070u
#define I_MASK 0x1F801074u
#define T0(r) (0x1F801100u + (r))
#define T1(r) (0x1F801110u + (r))
static uint16_t line() { return read16(T1(0)); }
int main() {
    printf("\ntimers/dot-lap\n");
    printf("a lap of Timer 0 on the dot clock, reset at target, in dots. No assertions.\n");
    initVideo(320, 240);
    EnterCriticalSection();
    const uint32_t pal = (read32(0x1F801814u) >> 20) & 1, mask = read32(I_MASK); const uint16_t m0 = read16(T0(4)), m1 = read16(T1(4));
    write32(I_MASK, 0); write16(T1(4), 0x0100);
    static const struct { int w; uint32_t mode; } W[] = { { 256, 0 }, { 320, 1 }, { 368, 0x40 }, { 512, 2 }, { 640, 3 } };
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 5; i++) {
        writeGP1(8, W[i].mode | (pal << 3));
        uint16_t t = line(); while ((uint16_t)(line() - t) < 3) {}
        /* dots a line: the count over 60 lines, from a line's tick to a line's tick */
        write16(T0(4), 0x0100); t = line(); while (line() == t) {} const uint16_t a = read16(T0(0)); t = line(); while ((uint16_t)(line() - t) < 60) {} const uint16_t b = read16(T0(0));
        const uint32_t dots60 = (uint16_t)(b - a);
        for (uint32_t T = 20; T <= 50; T += 30) {
            write16(T0(8), T); write16(T0(4), 0x0158); write32(I_STAT, ~0x10u);
            uint32_t n = 0; t = line(); while (line() == t) {} t = line(); write32(I_STAT, ~0x10u);
            while ((uint16_t)(line() - t) < 300) if (read32(I_STAT) & 0x10) { write32(I_STAT, ~0x10u); n++; }
            const uint32_t lap100 = n ? dots60 * 500 / n : 0;
            printf("=> LAP  %d dots wide, target %u: %u interrupts in 300 lines, a lap of %u.%02u dots (%u dots in 60 lines)\n", W[i].w, (unsigned)T, (unsigned)n, (unsigned)(lap100 / 100), (unsigned)(lap100 % 100), (unsigned)dots60);
        }
    }
    writeGP1(8, 1 | (pal << 3)); write16(T0(4), m0); write16(T1(4), m1); write32(I_STAT, ~0x31u); write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ntimers/dot-lap: Done.\n");
    for (;;) VSync(0);
}
