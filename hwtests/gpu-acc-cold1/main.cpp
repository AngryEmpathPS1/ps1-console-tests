/*
 * gpu/gpu-acc-cold1 - A CPU-FED PRIMITIVE'S WORD STORES, TIMED END TO END, COLD AND WARM: to GP0 and - the same instructions - to
 * Timer 1's target register, with and without one GPUSTAT read after (the GPU session, 2026-12-08; the fuzzer's r3 GPU cold bias).
 *
 * WHY. The 7001 scoreboard's GPU cases run early COLD (r3: -35.6 cycles a case cold, -3.0 warm; no other fuzz mode does), and the
 * shrunk walks (c6236e59f) grow the cold-only error at CPU-fed polygons and GPU register reads. gpu-acc-busy1 (3d64f725a) showed a
 * GPU register access is not held while the GPU draws (warm). Left: the cold store sequences themselves. Stored to GP0 and to an
 * I/O register that is not the GPU's, the same code, cold: if GP0's costs the console more and this core not, it is the GPU's.
 *
 * WHAT IT DOES. Each of 16 sequences (the primitive's words as the fuzz host stores them: lui / ori / sw through a base register;
 * then optionally lw GPUSTAT) between two Timer 2 reads (system clock). The GPU reset and idle first (a0-lose2's prep).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * 4 reps each, every rep printed. Timer 1's target is restored after.
 *
 * READ IT LIKE THIS. A line: the sequence, then WARM's and COLD's cycles. COLD - WARM is what the cold fetches add; compare GP0's
 * with T1's for each primitive. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-acc-cold1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x220] __attribute__((aligned(16)));
__asm__(".set push\n.set noreorder\n.global ac_flush\nac_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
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

static uint32_t f_TRI_GP0(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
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
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRI_GP0_S(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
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
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRI_T1(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x2020\n"
        "ori $at, $at, 0x6040\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x118(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRI_T1_S(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x2020\n"
        "ori $at, $at, 0x6040\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x118(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TTRI_GP0(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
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
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TTRI_GP0_S(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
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
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TTRI_T1(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x2480\n"
        "ori $at, $at, 0x8080\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x38\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x2400\n"
        "sw $at, 0x118(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TTRI_T1_S(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x2480\n"
        "ori $at, $at, 0x8080\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x4\n"
        "ori $at, $at, 0x3c\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x38\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x28\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x0\n"
        "ori $at, $at, 0x2400\n"
        "sw $at, 0x118(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_PLINE_GP0(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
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
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_PLINE_GP0_S(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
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
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_PLINE_T1(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x48ff\n"
        "ori $at, $at, 0x8040\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x2\n"
        "ori $at, $at, 0x2\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x1e\n"
        "ori $at, $at, 0x64\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x3c\n"
        "ori $at, $at, 0xa\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x5555\n"
        "ori $at, $at, 0x5555\n"
        "sw $at, 0x118(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_PLINE_T1_S(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x48ff\n"
        "ori $at, $at, 0x8040\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x2\n"
        "ori $at, $at, 0x2\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x1e\n"
        "ori $at, $at, 0x64\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x3c\n"
        "ori $at, $at, 0xa\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x5555\n"
        "ori $at, $at, 0x5555\n"
        "sw $at, 0x118(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_FILL_GP0(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x230\n"
        "ori $at, $at, 0x3030\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x10\n"
        "ori $at, $at, 0x40\n"
        "sw $at, 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_FILL_GP0_S(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x230\n"
        "ori $at, $at, 0x3030\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x810(%[b])\n"
        "lui $at, 0x10\n"
        "ori $at, $at, 0x40\n"
        "sw $at, 0x810(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_FILL_T1(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x230\n"
        "ori $at, $at, 0x3030\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x10\n"
        "ori $at, $at, 0x40\n"
        "sw $at, 0x118(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_FILL_T1_S(uint32_t b) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x230\n"
        "ori $at, $at, 0x3030\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x0\n"
        "sw $at, 0x118(%[b])\n"
        "lui $at, 0x10\n"
        "ori $at, $at, 0x40\n"
        "sw $at, 0x118(%[b])\n"
        "lw %[v], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}

static uint32_t (*const F[16])(uint32_t) = { f_TRI_GP0, f_TRI_GP0_S, f_TRI_T1, f_TRI_T1_S, f_TTRI_GP0, f_TTRI_GP0_S, f_TTRI_T1, f_TTRI_T1_S, f_PLINE_GP0, f_PLINE_GP0_S, f_PLINE_T1, f_PLINE_T1_S, f_FILL_GP0, f_FILL_GP0_S, f_FILL_T1, f_FILL_T1_S };
static const char* const NM[16] = { "TRI GP0", "TRI GP0+STAT", "TRI T1", "TRI T1+STAT", "TTRI GP0", "TTRI GP0+STAT", "TTRI T1", "TTRI T1+STAT", "PLINE GP0", "PLINE GP0+STAT", "PLINE T1", "PLINE T1+STAT", "FILL GP0", "FILL GP0+STAT", "FILL T1", "FILL T1+STAT" };
static uint16_t w[16][4], c[16][4];

int main() {
    printf("\ngpu/gpu-acc-cold1\n");
    printf("a primitive's word stores (lui/ori/sw) between two Timer 2 reads, WARM and COLD (FlushCache), to GP0 or Timer 1's target. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), t1t = read16(0x1F801118u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    for (int r = 0; r < 4; r++) for (int i = 0; i < 16; i++) {
        prep(); F[i]((uint32_t)&dummy[0]); w[i][r] = (uint16_t)F[i](0x1F801000u);
        prep(); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u);
    }
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(0x1F801118u, t1t);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < 16; i++) {
        printf("%-14s WARM", NM[i]);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)c[i][r]);
        printf("\n");
    }
    printf("\ngpu/gpu-acc-cold1: Done.\n");
    for (;;) VSync(0);
}
