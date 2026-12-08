/*
 * gpu/gpu-acc-busy1 - THE CPU'S COST OF ONE GPU REGISTER ACCESS k CYCLES AFTER A CPU-FED PRIMITIVE: a GPUSTAT read, a GP0 NOP store
 * and a GPUREAD read, k = 0..381 in steps of 3, behind nothing, a flat triangle, a textured triangle, a mono
 * poly-line and a 64 x 16 fill (the GPU session, 2026-12-08; the fuzzer's r3 GPU cold bias).
 *
 * WHY. The 7001 scoreboard's GPU cases run early COLD (r3, 52 cases: -35.6 cycles a case cold, -3.0 warm; no other mode does), and
 * the two shrunk walks (c6236e59f) grow their cold-only error in steps of 2-29 cycles at GPU register accesses after GPU work - a
 * GPUSTAT read after a CPU-fed poly-line, CPU-fed triangles, a fill - while their warm runs stay exact. This core charges a GPU
 * register access as any I/O access, whatever the GPU is doing. Cold code reaches each access later than warm code does; if the
 * console's access waits at some points of the GPU's work, cold and warm meet it at different k. This measures the curve.
 *
 * WHAT IT DOES. Per primitive and access: the GPU reset and idle (a0-lose2's prep), then one stretch of assembly - the primitive's
 * words stored to GP0 as the fuzz host stores them (lui / ori / sw through a base register), a jump into a NOP sled for k NOPs, a
 * Timer 2 read (system clock), the access, a Timer 2 read. It runs first with the base at a RAM buffer (the I-cache warmed, the
 * GPU untouched), then at once with the base at 1F801000h. The row's number is the two timer reads' difference: the access and
 * one timer read. NONE is the baseline.
 *
 * READ IT LIKE THIS. Each line: the primitive, the access, then runs "k0-k1:c" of equal cost c. A cost above NONE's at some k
 * is the console holding the access there. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-acc-busy1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x220] __attribute__((aligned(16)));
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void prep() {
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(GP0, 0x02404040u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    gpuIdle();
    waitT2(2000);
}

static uint32_t pr_0_0(uint32_t b, uint32_t koff) {   // NONE, then STAT
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_0_1(uint32_t b, uint32_t koff) {   // NONE, then GP0
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "sw $zero, 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_0_2(uint32_t b, uint32_t koff) {   // NONE, then READ
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_1_0(uint32_t b, uint32_t koff) {   // TRI, then STAT
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x2020\n"
        "ori $at, $at, 0x6040\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_1_1(uint32_t b, uint32_t koff) {   // TRI, then GP0
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x2020\n"
        "ori $at, $at, 0x6040\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "sw $zero, 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_1_2(uint32_t b, uint32_t koff) {   // TRI, then READ
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x2020\n"
        "ori $at, $at, 0x6040\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_2_0(uint32_t b, uint32_t koff) {   // TTRI, then STAT
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x2480\n"
        "ori $at, $at, 0x8080\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x38\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x2400\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_2_1(uint32_t b, uint32_t koff) {   // TTRI, then GP0
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x2480\n"
        "ori $at, $at, 0x8080\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x38\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x2400\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "sw $zero, 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_2_2(uint32_t b, uint32_t koff) {   // TTRI, then READ
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x2480\n"
        "ori $at, $at, 0x8080\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x38\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x2400\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_3_0(uint32_t b, uint32_t koff) {   // PLINE, then STAT
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x48ff\n"
        "ori $at, $at, 0x8040\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x2\n"
        "ori $at, $at, 0x2\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x1e\n"
        "ori $at, $at, 0x64\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x3c\n"
        "ori $at, $at, 0xa\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x5555\n"
        "ori $at, $at, 0x5555\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_3_1(uint32_t b, uint32_t koff) {   // PLINE, then GP0
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x48ff\n"
        "ori $at, $at, 0x8040\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x2\n"
        "ori $at, $at, 0x2\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x1e\n"
        "ori $at, $at, 0x64\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x3c\n"
        "ori $at, $at, 0xa\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x5555\n"
        "ori $at, $at, 0x5555\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "sw $zero, 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_3_2(uint32_t b, uint32_t koff) {   // PLINE, then READ
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x48ff\n"
        "ori $at, $at, 0x8040\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x2\n"
        "ori $at, $at, 0x2\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x1e\n"
        "ori $at, $at, 0x64\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x3c\n"
        "ori $at, $at, 0xa\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x5555\n"
        "ori $at, $at, 0x5555\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_4_0(uint32_t b, uint32_t koff) {   // FILL, then STAT
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x230\n"
        "ori $at, $at, 0x3030\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x10\n"
        "ori $at, $at, 0x40\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_4_1(uint32_t b, uint32_t koff) {   // FILL, then GP0
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x230\n"
        "ori $at, $at, 0x3030\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x10\n"
        "ori $at, $at, 0x40\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "sw $zero, 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t pr_4_2(uint32_t b, uint32_t koff) {   // FILL, then READ
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "la $t1, 9f\n"
        "subu $t1, $t1, %[k]\n"
        "lui $at, 0x230\n"
        "ori $at, $at, 0x3030\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x10\n"
        "ori $at, $at, 0x40\n"
        "sw $at, 0x810(%[b])\n"
        "jr $t1\n"
        "nop\n"
        ".rept 384\n nop\n .endr\n"
        "9:\n"
        "lw %[ta], 0x120(%[b])\n"
        "lw %[v], 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [k] "r"(koff) : "t1", "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}

static uint32_t (*const PR[5][3])(uint32_t, uint32_t) = {
    { pr_0_0, pr_0_1, pr_0_2 },
    { pr_1_0, pr_1_1, pr_1_2 },
    { pr_2_0, pr_2_1, pr_2_2 },
    { pr_3_0, pr_3_1, pr_3_2 },
    { pr_4_0, pr_4_1, pr_4_2 }
};
static const char* const PN[5] = { "NONE", "TRI", "TTRI", "PLINE", "FILL" };
static const char* const AN[3] = { "STAT", "GP0", "READ" };
static uint16_t cost[5][3][128];

int main() {
    printf("\ngpu/gpu-acc-busy1\n");
    printf("one GPU register access k NOPs after a CPU-fed primitive, warm; cost = Timer 2 around it (the access and one timer read).\n");
    printf("Each line: primitive, access, runs k0-k1:cost. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    for (int p = 0; p < 5; p++) for (int a = 0; a < 3; a++) for (int i = 0; i < 128; i++) {
        const uint32_t koff = (uint32_t)(i * 3) * 4u;
        prep();
        PR[p][a]((uint32_t)&dummy[0], koff);
        cost[p][a][i] = (uint16_t)PR[p][a](0x1F801000u, koff);
    }
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int p = 0; p < 5; p++) for (int a = 0; a < 3; a++) {
        printf("%s %s:", PN[p], AN[a]);
        int s = 0;
        for (int i = 1; i <= 128; i++)
            if (i == 128 || cost[p][a][i] != cost[p][a][s]) { printf(" %d-%d:%d", s * 3, (i - 1) * 3, (int)cost[p][a][s]); s = i; }
        printf("\n");
    }
    printf("\ngpu/gpu-acc-busy1: Done.\n");
    for (;;) VSync(0);
}
