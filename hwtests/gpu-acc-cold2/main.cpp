/*
 * gpu/gpu-acc-cold2 - WHICH ACCESS PAYS A COLD GP0 STORE'S DEFERRED COST? A CPU-fed triangle's four word stores, cold and warm, to GP0
 * or (the same code) to Timer 1's target, then ONE follower access, between two Timer 2 reads (the GPU session, 2026-12-08).
 *
 * WHY. gpu-acc-cold1 (c1dc12942, SCPH-7001 x6): cold, a primitive's GP0 stores alone read 10-13 cycles UNDER this core, and with a
 * GPUSTAT read after they read the same as it - the stores' cost is paid by the GPUSTAT read, not by the stores (a posted store; the
 * cold-io / GPU paired knob PSX_GPS + PSX_GPR fits that, sum 76 -> 21). But the 7001 scoreboard's r3 GPU cases refute posting every cold
 * GP0 store: cases that are only GP0 stores and other ops (900011-0, -18) are exact on the core and go 22-30 early with it. So some
 * access the fuzz cases have and gpu-acc-cold1 had not also pays: more cold code (line refills), a RAM load, a GP1 / GP0 store, GPUREAD,
 * another device's register? Each row puts one of them after the stores.
 *
 * WHAT IT DOES. 22 sequences: lw Timer 2; the triangle's 4 words (lui / ori / sw, as the fuzz host stores them) to GP0 or Timer 1's
 * target; one follower: NONE, 8 or 16 nops, a RAM load, Timer 1's counter, DMA2's CHCR, SPUCNT (lhu), GP1(02h) (acknowledge the GPU's IRQ),
 * a GP0 nop store, GPUREAD, GPUSTAT; lw Timer 2 (system clock). The GPU reset and idle first (gpu-acc-cold1's prep).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * 4 reps each, every rep printed. Timer 1's target is restored after.
 *
 * READ IT LIKE THIS. A line: target and follower, then WARM's and COLD's cycles. For each follower, GP0 COLD minus T1 COLD against NONE's:
 * a follower that pays the deferred cost reads GP0 above T1 by the 10-13 that NONE lacks. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-acc-cold2.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t ramw[4] __attribute__((aligned(16)));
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

static uint32_t f_GP0_NONE(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_NONE(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_NOP8(uint32_t b, uint32_t r) {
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_NOP8(uint32_t b, uint32_t r) {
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_NOP16(uint32_t b, uint32_t r) {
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_NOP16(uint32_t b, uint32_t r) {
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_RAM(uint32_t b, uint32_t r) {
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
        "lw %[v], 0(%[r])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_RAM(uint32_t b, uint32_t r) {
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
        "lw %[v], 0(%[r])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_T1CNT(uint32_t b, uint32_t r) {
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
        "lw %[v], 0x110(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_T1CNT(uint32_t b, uint32_t r) {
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
        "lw %[v], 0x110(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_CHCR2(uint32_t b, uint32_t r) {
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
        "lw %[v], 0x0A8(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_CHCR2(uint32_t b, uint32_t r) {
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
        "lw %[v], 0x0A8(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_SPU(uint32_t b, uint32_t r) {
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
        "lhu %[v], 0xDAA(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_SPU(uint32_t b, uint32_t r) {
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
        "lhu %[v], 0xDAA(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_GP1ACK(uint32_t b, uint32_t r) {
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
        "sw %[g1], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_GP1ACK(uint32_t b, uint32_t r) {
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
        "sw %[g1], 0x814(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_GP0NOP(uint32_t b, uint32_t r) {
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
        "sw $zero, 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_GP0NOP(uint32_t b, uint32_t r) {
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
        "sw $zero, 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_READ(uint32_t b, uint32_t r) {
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
        "lw %[v], 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_READ(uint32_t b, uint32_t r) {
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
        "lw %[v], 0x810(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_GP0_STAT(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_T1_STAT(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r), [g1] "r"(0x02000000u) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}

static uint32_t (*const F[22])(uint32_t, uint32_t) = { f_GP0_NONE, f_T1_NONE, f_GP0_NOP8, f_T1_NOP8, f_GP0_NOP16, f_T1_NOP16, f_GP0_RAM, f_T1_RAM, f_GP0_T1CNT, f_T1_T1CNT, f_GP0_CHCR2, f_T1_CHCR2, f_GP0_SPU, f_T1_SPU, f_GP0_GP1ACK, f_T1_GP1ACK, f_GP0_GP0NOP, f_T1_GP0NOP, f_GP0_READ, f_T1_READ, f_GP0_STAT, f_T1_STAT };
static const char* const NM[22] = { "GP0 NONE", "T1 NONE", "GP0 NOP8", "T1 NOP8", "GP0 NOP16", "T1 NOP16", "GP0 RAM", "T1 RAM", "GP0 T1CNT", "T1 T1CNT", "GP0 CHCR2", "T1 CHCR2", "GP0 SPU", "T1 SPU", "GP0 GP1ACK", "T1 GP1ACK", "GP0 GP0NOP", "T1 GP0NOP", "GP0 READ", "T1 READ", "GP0 STAT", "T1 STAT" };
static uint16_t w[22][4], c[22][4];

int main() {
    printf("\ngpu/gpu-acc-cold2\n");
    printf("a triangle's 4 word stores to GP0 or Timer 1's target, then one follower, between two Timer 2 reads, WARM and COLD (FlushCache). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), t1t = read16(0x1F801118u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    const uint32_t ra = (uint32_t)&ramw[0];
    for (int r = 0; r < 4; r++) for (int i = 0; i < 22; i++) {
        prep(); F[i]((uint32_t)&dummy[0], ra); w[i][r] = (uint16_t)F[i](0x1F801000u, ra);
        prep(); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u, ra);
    }
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(0x1F801118u, t1t);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < 22; i++) {
        printf("%-14s WARM", NM[i]);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)c[i][r]);
        printf("\n");
    }
    printf("\ngpu/gpu-acc-cold2: Done.\n");
    for (;;) VSync(0);
}
