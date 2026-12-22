/*
 * cpu/ram-window2 - THE RAM_SIZE WINDOWS' EDGES, EVERY 256 KB TO 16 MB, READ UPWARDS AND DOWNWARDS (queue session, 2026-12-22; the follow-up to hwtests/ram-window1, whose 72 rows are
 * the same on seven consoles and agree with neither this core nor psx-spx: window 2 repeats 1 MB + 1 MB HighZ and still answers at MB 4, window 6 repeats 2 MB + 2 MB HighZ through 8 MB
 * and answers at MB 8, window 7 reads FFFFFFFFh at MB 8). A read past an edge that answers could be the edge being elsewhere or the read before it: so every 256 KB, in both orders.
 *   W2 w=<w> <up|dn> <64 characters, 0-15.75 MB, 16 a group>   0-7 = that 256 KB block of the 2 MB (its own marker), Z = FFFFFFFFh, L = an exception (bus error), ? = any other word
 *   W2OTHER w=<w> <up|dn> i=<block> v=<word>                    the first of the ? words
 * Method, vector, and restore are ram-window1's; the eight markers' words are put back. No assertions. THE RULE: `node tools/hwrunner.js ram-window2 --emu --lock` first.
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

static char got[8][2][65]; static uint32_t oth[8][2][2];
int main() {
    printf("\ncpu/ram-window2\n");
    printf("RAM_SIZE windows 0-7: every 256 KB of the first 16 MB\n\n");
    EnterCriticalSection();
    volatile uint32_t *w0 = (volatile uint32_t *)(((uint32_t)word_ & 0x1FFFFFFFu) | 0xA0000000u);
    volatile uint32_t *vec = (volatile uint32_t *)0xA0000080u;
    const uint32_t old = read32(RS) & 0xFFFFu, h = (uint32_t)&rwHandler;
    uint32_t sv[4], s0[8]; for (int i = 0; i < 4; i++) sv[i] = vec[i];
    for (int i = 0; i < 8; i++) { s0[i] = w0[i << 16]; w0[i << 16] = 0xA5000000u + i; }
    vec[0] = 0x3C1A0000u | (h >> 16); vec[1] = 0x375A0000u | (h & 0xFFFFu); vec[2] = 0x03400008u; vec[3] = 0;
    flushCache(); irqOff();
    for (int w = 0; w < 8; w++) for (int d = 0; d < 2; d++) {
        oth[w][d][0] = 99;
        for (int j = 0; j < 64; j++) {
            const int i = d ? 63 - j : j; uint32_t c;
            const uint32_t v = probe((uint32_t)w0 + ((uint32_t)i << 18), (old & ~0xE00u) | ((uint32_t)w << 9), old, &c);
            got[w][d][i] = c ? 'L' : v == 0xFFFFFFFFu ? 'Z' : (v & 0xFFFFFFF8u) == 0xA5000000u ? (char)('0' + (v & 7)) : '?';
            if (got[w][d][i] == '?' && oth[w][d][0] == 99) { oth[w][d][0] = i; oth[w][d][1] = v; }
        }
    }
    for (int i = 0; i < 4; i++) vec[i] = sv[i];
    for (int i = 0; i < 8; i++) w0[i << 16] = s0[i];
    flushCache(); irqOff();
    ExitCriticalSection();
    for (int w = 0; w < 8; w++) for (int d = 0; d < 2; d++) {
        printf("W2 w=%d %s %.16s %.16s %.16s %.16s\n", w, d ? "dn" : "up", got[w][d], got[w][d] + 16, got[w][d] + 32, got[w][d] + 48);
        if (oth[w][d][0] != 99) printf("W2OTHER w=%d %s i=%u v=%08x\n", w, d ? "dn" : "up", (unsigned)oth[w][d][0], (unsigned)oth[w][d][1]);
    }
    printf("\ncpu/ram-window2: Done.\n");
    for (;;) VSync(0);
    return 0;
}
