/*
 * obs-putc - WHAT THE RUNNER'S OWN PRINTOUT COSTS, per character, timed on the console itself (the observer session, 2026-12-10;
 * an AI's Experiment A step 3, "calibrate Timer2 and the marker path separately").
 *
 * WHY. experiments/observer's obs-rfr-pre (its header, ~250 characters, printed before the Timer 2 reset) puts the refresh window 91
 * cycles (mod 256) after obs-rfr-clean's on the SCPH-7001, and 41 on the core (next b4c979f43f): the core times the runner's putchar
 * path wrong, and every test that prints before or between its measurements inherits it (runner/main.cpp's KNOWN-OPEN measured the
 * gaps between characters on the console, 851 753 707 707 ..., but never set them against the core).
 *
 * WHAT IT DOES. Timer 2 free on the system clock (mode 0). Between two reads of it: nothing; n calls of BIOS A(3Ch) putchar
 * (the runner's) with 'a', n = 1 2 4 8 16 32; one '\n' (the runner's line-end check); one A(3Fh) printf of a 16-character
 * string. Each 8 times in a row, the first after a FlushCache (cold), the rest warm. Interrupts off. Results printed after.
 *
 * READ IT LIKE THIS. "C what r0 .. r7": cycles (Timer 2 counts, 16-bit). The slope over n is the per-character cost; r0 against
 * r1..r7 is the cold fetch of the runner's putchar. No assertions. Run it here first: node tools/hwrunner.js hwtests/build/obs-putc.exe --emu
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u

extern "C" void pc_putc(int c);
extern "C" void pc_flush(void);
__asm__(".set push\n.set noreorder\n"
        ".global pc_putc\npc_putc:\n  li $t1, 0x3C\n  j 0xA0\n  nop\n"
        ".global pc_flush\npc_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
        ".set pop\n");

static uint16_t res[9][8];
static const char *const nm[9] = { "empty", "putc1", "putc2", "putc4", "putc8", "putc16", "putc32", "newline", "printf16" };
static inline uint16_t t2() { return *(volatile uint16_t *)T2_COUNT; }

int main() {
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (int k = 0; k < 9; k++) {
        for (int r = 0; r < 8; r++) {
            if (r == 0) pc_flush();
            const int n = k == 0 ? 0 : k <= 6 ? (1 << (k - 1)) : 0;
            uint16_t a, b;
            if (k <= 6) { a = t2(); for (int i = 0; i < n; i++) pc_putc('a'); b = t2(); }
            else if (k == 7) { a = t2(); pc_putc('\n'); b = t2(); }
            else { a = t2(); printf("%s", "0123456789abcdef"); b = t2(); }
            res[k][r] = (uint16_t)(b - a);
            if (k >= 1 && k <= 6) pc_putc('\n');   /* the run of a's ends its line, untimed */
            if (k == 8) pc_putc('\n');
        }
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nobs-putc\nC what r0 .. r7: Timer 2 counts around the runner's putchar (A(3Ch)) n times, a newline, a 16-character printf. r0 cold.\n");
    for (int k = 0; k < 9; k++) {
        printf("C %-8s", nm[k]);
        for (int r = 0; r < 8; r++) printf(" %u", res[k][r]);
        printf("\n");
    }
    printf("\nobs-putc: Done.\n");
    for (;;) VSync(0);
}
