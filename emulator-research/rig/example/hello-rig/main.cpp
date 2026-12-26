/*
 * hello-rig - the smallest useful test: how long do 100 and 200 "do nothing" instructions take?
 *
 * WHAT IT DOES. Timer 2 counts CPU cycles. It is read, a row of nops runs, it is read again. Each row is timed 5 times with interrupts off. The first time the code comes
 * from RAM (slow), afterwards from the instruction cache (fast).
 *
 * HOW TO READ IT. One line a row: the five times, in CPU cycles. In the later ones the row of 200 should take 100 more than the row of 100.
 * What both have in common is the cost of reading the timer.
 *
 * THREE RULES every test here keeps: say on the first lines what it is; measure first and print afterwards (printing takes thousands of cycles); end with a line that has "Done." in it, which tells the
 * runner that the test is over.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u

#define TIMED(name, n) \
    static uint32_t __attribute__((noinline)) name() { \
        const uint32_t a = read16(T2_COUNT); \
        __asm__ volatile(".rept " #n "\n nop\n .endr\n"); \
        return (read16(T2_COUNT) - a) & 0xFFFF; }
TIMED(nops100, 100)
TIMED(nops200, 200)

int main() {
    printf("\nexample/hello-rig\nCPU cycles for a row of nops, five times each.\n\n");
    uint32_t a[5], b[5];
    EnterCriticalSection();                                  /* interrupts off */
    write16(T2_MODE, 0);                                     /* Timer 2: count CPU cycles, run free */
    for (int i = 0; i < 5; i++) a[i] = nops100();
    for (int i = 0; i < 5; i++) b[i] = nops200();
    ExitCriticalSection();
    printf("100 nops: %d %d %d %d %d\n", (int)a[0], (int)a[1], (int)a[2], (int)a[3], (int)a[4]);
    printf("200 nops: %d %d %d %d %d\n", (int)b[0], (int)b[1], (int)b[2], (int)b[3], (int)b[4]);
    printf("\nexample/hello-rig: Done.\n");
    for (;;) {}
    return 0;
}
