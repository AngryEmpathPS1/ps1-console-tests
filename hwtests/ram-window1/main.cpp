/*
 * cpu/ram-window1 - WHAT EACH RAM_SIZE WINDOW (1F801060h bits 9-11) MAPS IN THE FIRST 9 MB (queue session, 2026-12-22; mutation batch 6's survivor mem-ramsize-window-2mb: a
 * core that takes window 6 for the 2 MB one passes every gate). psx-spx "RAM_SIZE": 0 = 1 MB + 7 locked, 1 = 4 + 4 locked, 2 = 1 + 1 HighZ + 6 locked, 3 = 4 + 4 HighZ,
 * 4 = 2 + 6 locked, 5 = 8 MB (the BIOS's), 6 = 2 + 2 HighZ + 4 locked, 7 = 8 MB; HighZ reads FFh, locked is an exception; past 8 MB always locked. The core knows window 4 and
 * takes every other as 8 MB.
 * WHAT IT DOES. Interrupts off. A word A5000000h in a buffer below 1 MB and A5000001h 1 MB above it; for each window w and each MB k = 0 .. 8: RAM_SIZE = the found value with bits
 * 9-11 = w, one uncounted read back, one LW from 80000000h + k MB + the buffer's offset, RAM_SIZE back. Registers only while the window is changed (the stack is in the second MB);
 * the exception vector at 80000080h jumps to a handler in the first MB that notes CAUSE and goes on after the LW. Vector, both words and RAM_SIZE are put back.
 *   RW w=<w> mb=<k> exc=<-- or CAUSE bits 2-6> v=<the word; -------- after an exception>
 * No assertions. THE RULE: `node tools/hwrunner.js ram-window1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define RS 0xBF801060u
extern "C" void rwHandler();
__asm__(".set push\n.set noreorder\n.set noat\n.globl rwHandler\nrwHandler:\n  mfc0 $t8, $13\n  mfc0 $k0, $14\n  nop\n  ori $t8, $t8, 1\n  addiu $k0, $k0, 4\n  jr $k0\n  rfe\n.set pop\n");

static uint32_t word_[4] __attribute__((aligned(16)));
static uint32_t probe(uint32_t addr, uint32_t sz, uint32_t old, uint32_t *cause) {
    uint32_t v, c;
    __asm__ volatile(".set push\n.set noreorder\n  move $t8, $zero\n  li %0, 0\n  sw %3, 0(%5)\n  lw $t9, 0(%5)\n  nop\n  nop\n  nop\n  nop\n  lw %0, 0(%2)\n  nop\n  nop\n  nop\n"
                     "  sw %4, 0(%5)\n  lw $t9, 0(%5)\n  nop\n  nop\n  move %1, $t8\n.set pop\n"
                     : "=&r"(v), "=&r"(c) : "r"(addr), "r"(sz), "r"(old), "r"(RS) : "t8", "t9", "memory");
    *cause = c; return v;
}

/* The kernel's FlushCache, A0h function 44h (exp-window's). It may come back with interrupts on: off again. */
static void flushCache() {
    __asm__ volatile("li $t2, 0xA0\n\tli $t1, 0x44\n\tjalr $t2\n\tnop\n\t"
                     :::"t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9",
                         "v0", "v1", "a0", "a1", "a2", "a3", "ra", "memory");
}
static void irqOff() { __asm__ volatile(".set push\n.set noreorder\n  mfc0 $t8, $12\n  nop\n  srl $t8, $t8, 1\n  sll $t8, $t8, 1\n  mtc0 $t8, $12\n  nop\n  nop\n.set pop\n" ::: "t8"); }

int main() {
    printf("\ncpu/ram-window1\n");
    printf("RAM_SIZE windows 0-7: one word read from each of the first nine megabytes\n\n");
    static uint32_t ex[72], va[72];
    EnterCriticalSection();
    volatile uint32_t *w0 = (volatile uint32_t *)(((uint32_t)word_ & 0x1FFFFFFFu) | 0xA0000000u), *w1 = w0 + 0x40000;
    volatile uint32_t *vec = (volatile uint32_t *)0xA0000080u;
    const uint32_t s0 = *w0, s1 = *w1, old = read32(RS) & 0xFFFFu, h = (uint32_t)&rwHandler;
    uint32_t sv[4]; for (int i = 0; i < 4; i++) sv[i] = vec[i];
    *w0 = 0xA5000000u; *w1 = 0xA5000001u;
    vec[0] = 0x3C1A0000u | (h >> 16); vec[1] = 0x375A0000u | (h & 0xFFFFu); vec[2] = 0x03400008u; vec[3] = 0;   /* lui k0 / ori k0 / jr k0 / nop */
    flushCache(); irqOff();
    for (int w = 0; w < 8; w++) for (int k = 0; k < 9; k++)
        va[w * 9 + k] = probe((uint32_t)w0 + ((uint32_t)k << 20), (old & ~0xE00u) | ((uint32_t)w << 9), old, &ex[w * 9 + k]);
    for (int i = 0; i < 4; i++) vec[i] = sv[i];
    *w0 = s0; *w1 = s1;
    flushCache(); irqOff();
    ExitCriticalSection();
    printf("RAM_SIZE as found %04x\n", (unsigned)old);
    for (int i = 0; i < 72; i++) {
        if (ex[i]) printf("RW w=%d mb=%d exc=%02x v=--------\n", i / 9, i % 9, (unsigned)((ex[i] >> 2) & 31));
        else printf("RW w=%d mb=%d exc=-- v=%08x\n", i / 9, i % 9, (unsigned)va[i]);
    }
    printf("\ncpu/ram-window1: Done.\n");
    for (;;) VSync(0);
    return 0;
}
