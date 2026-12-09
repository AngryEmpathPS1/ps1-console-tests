/*
 * cpu/cpu-rfr-fill - where the DRAM refresh meets a cold line fill, against where it meets a RAM data load, in one Timer 2
 * frame (the clock-map session, 2026-12-09).
 *
 * WHY. hwtests/cpu-brr-runner's refresh bump sits at p 0-80 on the core and p 16/32-112 on the SCPH-7001 (both locked at
 * refresh phase 0). Moving the core's refresh grid 24-32 cycles later at that test's Timer 2 reset puts most rows on the
 * console's (S 1 |error| 98 -> 34). Two explanations read alike there:
 *   (a) start drift: the core reaches the test's Timer 2 reset that much off (the runner's lock fixes the refresh as ONE RAM
 *       data load sees it, then a printf and a syscall run before the reset);
 *   (b) the core places the refresh against a cold line fill differently than against a data load - which would reach every
 *       cold fill of every pinned fuzz case (GPU's r3 near-misses grow with line-fill count).
 * This test reads both in the same Timer 2 frame: (a) moves all three tables together, (b) moves the FILL tables against LOAD.
 *
 * WHAT IT DOES. Timer 2 counts the system clock with a period of 49,152 = 192 x 256, so a refresh phase holds against the
 * count. Per phase p (0-255) and per probe, the probe's code is run once (warm), the cold lines are pushed out of the
 * I-cache (a block aliasing them), Timer 2 is aligned to p (the fuzz host's spin and slide), then timed:
 *   LOAD:  lhu T2 / lw RAM / lhu T2                       (the runner's refresh probe; cached code)
 *   FILL0: lhu T2 / j C0 / nop | C0: nop nop j R / nop | R: lhu T2   (one cold line fetched whole, from word 0)
 *   FILL2: lhu T2 / j C2 / nop | C2 (word 2): j R / nop | R: lhu T2  (a cold fetch of words 2-3)
 * Two passes.
 *
 * READ IT LIKE THIS. F probe pass p0: 16 Timer 2 differences, phases p0 .. p0+15. Where a probe meets the refresh it reads up
 * to ~5 longer. The first slow phase of each table, and the gaps between the tables' windows, are the measurement; the
 * absolute p of a window is the start's (it moves with the build). No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/cpu-rfr-fill.exe --emu --lock`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define T2_TGT   0x1F801128u
#define NPROBE 3

extern "C" {
uint32_t rf_trial(volatile uint16_t *t2, uint32_t target, uint32_t go, uint32_t *data);
extern char rf_P[], rf_A[], rf_Aend[], rf_load[], rf_fill0[], rf_fill2[];
uint32_t rfData[4] __attribute__((aligned(16)));
}

__asm__(
    ".set push\n.set noreorder\n.set noat\n"
    /* P: the cold lines (cache lines 0-1 of a 4 KB block). C0 at word 0 of line 0, C2 at word 2 of line 1 */
    ".text\n.balign 4096\n.global rf_P\nrf_P:\n"
    "rf_C0:\n  nop\n  nop\n  j rf_R\n  nop\n"
    "  nop\n  nop\n"
    "rf_C2:\n  j rf_R\n  nop\n"
    /* T: 4 KB on, the same cache lines: run straight through, every line of P is out */
    ".balign 4096\n.global rf_T\nrf_T:\n"
    "  .rept 512\n  nop\n  .endr\n  jr $ra\n  nop\n"
    /* A: the timing code, from 900h in its 4 KB (cache lines 144 on, clear of P and T). rf_align: hwtests/cpu-brr-runner's */
    ".balign 4096\n.skip 0x900\n.global rf_A\nrf_A:\n"
    "rf_align:\n"
    "  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n"
    "  bltz $t1, 3f\n  nop\n"
    "  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "rf_slide:\n  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    /* the probes: entered with t8 = T2, a3 = data; return through t9 */
    ".global rf_load\nrf_load:\n"
    "  lhu $t4, 0($t8)\n  lw $t0, 0($a3)\n  lhu $t6, 0($t8)\n  nop\n"
    "  subu $v0, $t6, $t4\n  jr $t9\n  andi $v0, $v0, 0xFFFF\n"
    ".global rf_fill0\nrf_fill0:\n"
    "  lhu $t4, 0($t8)\n  j rf_C0\n  nop\n"
    ".global rf_fill2\nrf_fill2:\n"
    "  lhu $t4, 0($t8)\n  j rf_C2\n  nop\n"
    "rf_R:\n  lhu $t6, 0($t8)\n  nop\n"
    "  subu $v0, $t6, $t4\n  jr $t9\n  andi $v0, $v0, 0xFFFF\n"
    /* rf_trial(T2, target, go, data): align to data[3] and run the probe once (its code and the cold line in); P out (T);
     * the slide whole; align to data[3] again, then to target; the probe */
    ".global rf_trial\nrf_trial:\n"
    "  addiu $sp, $sp, -8\n  sw $ra, 0($sp)\n  sw $s0, 4($sp)\n"
    "  move $t8, $a0\n  move $v1, $a2\n  move $s0, $a1\n"
    "  lw $a1, 12($a3)\n  jal rf_align\n  nop\n"
    "  la $t9, 4f\n  jr $v1\n  nop\n"
    "4:\n  jal rf_T\n  nop\n"
    "  jal rf_slide\n  nop\n"
    "  lw $a1, 12($a3)\n  jal rf_align\n  nop\n"
    "  move $a1, $s0\n  jal rf_align\n  nop\n"
    "  la $t9, 5f\n  jr $v1\n  nop\n"
    "5:\n  lw $s0, 4($sp)\n  lw $ra, 0($sp)\n  nop\n  jr $ra\n  addiu $sp, $sp, 8\n"   /* the nop: jr must not sit in ra's load delay */
    ".global rf_Aend\nrf_Aend:\n"
    ".set pop\n");

static uint16_t res[2][NPROBE][256];

int main() {
    printf("\ncpu/cpu-rfr-fill\n");
    printf("F probe pass p0: Timer 2 counts of one probe at refresh-grid phases p0..p0+15 (LOAD = a RAM data load, the runner's probe;\n");
    printf("FILL0 = a cold line fetched from word 0, FILL2 = from word 2). Where it meets the refresh it reads longer. No assertions.\n\n");
    const char *nm[NPROBE] = { "LOAD", "FILL0", "FILL2" };
    const uint32_t go[NPROBE] = { (uint32_t)rf_load, (uint32_t)rf_fill0, (uint32_t)rf_fill2 };
    /* the layout this test rests on: P's lines out of A's */
    const uint32_t pI = ((uint32_t)rf_P >> 4) & 0xFF, aI = ((uint32_t)rf_A >> 4) & 0xFF, aE = (((uint32_t)rf_Aend + 15) >> 4) & 0xFF;
    const bool ok = aI >= pI + 129 && aE > aI && (((uint32_t)rf_P) & 0xFFF) == 0;
    printf("LAYOUT P %x A %x-%x %s\n", (uint32_t)rf_P, (uint32_t)rf_A, (uint32_t)rf_Aend, ok ? "OK" : "BAD");
    rfData[0] = 0;
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), g2 = read16(T2_TGT);
    write16(T2_TGT, 49150);                    /* as cpu-brr-runner: a period of 49,152 = 192 x 256, the refresh phase holds against the count */
    write16(T2_MODE, 0x0008);
    volatile uint16_t *t2 = (volatile uint16_t *)T2_COUNT;
    for (int pass = 0; pass < 2; pass++)
        for (int v = 0; v < NPROBE; v++)
            for (int p = 0; p < 256; p++) {
                uint32_t base = (((uint32_t)*t2 + 8000u) % 49152u) & ~0xFFu; if (base >= 49152u - 4096u) base = 256;
                const uint32_t tg = base | (uint32_t)p;
                rfData[3] = (tg + 49152u - 1024u) % 49152u;
                res[pass][v][p] = (uint16_t)rf_trial(t2, tg, go[v], rfData);
            }
    write16(T2_TGT, g2);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int pass = 0; pass < 2; pass++)
        for (int v = 0; v < NPROBE; v++)
            for (int p0 = 0; p0 < 256; p0 += 16) {
                printf("F %s %d %3d:", nm[v], pass, p0);
                for (int i = 0; i < 16; i++) printf(" %u", res[pass][v][p0 + i]);
                printf("\n");
            }
    printf("\ncpu/cpu-rfr-fill: Done.\n");
    for (;;) VSync(0);
}
