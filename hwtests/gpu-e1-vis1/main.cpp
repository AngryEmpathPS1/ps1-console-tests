/*
 * gpu/gpu-e1-vis1 - WHEN A CPU-FED GP0(E1h) REACHES GPUSTAT: the texture page bits and bits 26 / 28 read k NOPs after the store,
 * k = 0..31, warm, cold, through the KSEG1 alias and behind a small fill (the GPU session, 2026-12-08; the fuzzer's r3 GPU cold
 * cases, an outside review's hypothesis B).
 *
 * WHY. Fuzz case 900014-506 shrunk (r3-417, c6236e59f) stores E1000312h and reads GPUSTAT on the next instruction from cold code: the
 * SCPH-7001 reads 00800012h - the OLD page, bits 26 and 28 clear - and this core 14800312h, the new page and both ready. Warm, both
 * read bits 26 / 28 clear (the page was already 312h there). This core holds 26 / 28 clear GPU_DECODE_FIRST (5) cycles after a CPU's
 * GP0 word (gpu-a0-ready) but applies the command when it is fed: the page shows at once. The console's cold read says the page waits
 * for the word to leave the FIFO, or the word waits longer cold - one read cannot say which, nor whether the store sat in the CPU's
 * write queue (then the GPU would read idle: it read busy).
 *
 * WHAT IT DOES. The page set to 012h (E1000012h) and the GPU idle; then in one stretch of assembly E1000312h stored, k NOPs, GPUSTAT:
 *   WARM  the store to 1F801810h, the probe run three times and the last kept (a warm instruction cache: a NOP a cycle);
 *   COLD  the same, BIOS A(44h) FlushCache before each of three runs, the last kept (the probe's code fetched from RAM);
 *   KS1   warm, the store through BF801810h (KSEG1) - the GPUSTAT read through 1F801814h as in the others;
 *   FIL   warm, a 16 x 2 fill (GP0(02h) at (512,400)) stored just before the E1 word: the word behind a drawing command.
 *
 * READ IT LIKE THIS. Per k, the page bits (GPUSTAT & 7FFh: 012 old, 312 new) and bits 26/27/28. The first k at which each turns says
 * when the page is published and when the ready bits return; if the page turns with the bits, the command applies as its word leaves
 * the FIFO. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-e1-vis1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

static volatile uint32_t *const GPU0 = (volatile uint32_t *)0x1F801810;
static volatile uint32_t *const GPU1 = (volatile uint32_t *)0x1F801814;
__asm__(".set push\n.set noreorder\n.global e1_flush\ne1_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache
extern "C" void e1_flush();

static uint32_t nrm0(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks10(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil0(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm1(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks11(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil1(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm2(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks12(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil2(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm3(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks13(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil3(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm4(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks14(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil4(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm5(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks15(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil5(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm6(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks16(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil6(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm7(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks17(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil7(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm8(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks18(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil8(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm9(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks19(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil9(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm10(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks110(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil10(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm11(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks111(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil11(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm12(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks112(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil12(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm13(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks113(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil13(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm14(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks114(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil14(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm15(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks115(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil15(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm16(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks116(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil16(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm17(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks117(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil17(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm18(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks118(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil18(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm19(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks119(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil19(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm20(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks120(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil20(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm21(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks121(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil21(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm22(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks122(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil22(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm23(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks123(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil23(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm24(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks124(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil24(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm25(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks125(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil25(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm26(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks126(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil26(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm27(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks127(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil27(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm28(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks128(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil28(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm29(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks129(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil29(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm30(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks130(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil30(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}
static uint32_t nrm31(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "memory");
    return st;
}
static uint32_t ks131(uint32_t e1) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lui $t1, 0xbf80\n"
        "sw %1, 0x1810($t1)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1) : "t0", "t1", "memory");
    return st;
}
static uint32_t fil31(uint32_t e1, uint32_t c, uint32_t xy, uint32_t wh) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "sw %2, 0x1810($t0)\n"
        "sw %3, 0x1810($t0)\n"
        "sw %4, 0x1810($t0)\n"
        "sw %1, 0x1810($t0)\n"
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
        "lw %0, 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : "=r"(st) : "r"(e1), "r"(c), "r"(xy), "r"(wh) : "t0", "memory");
    return st;
}

static uint32_t (*const NRM[32])(uint32_t) = { nrm0, nrm1, nrm2, nrm3, nrm4, nrm5, nrm6, nrm7, nrm8, nrm9, nrm10, nrm11, nrm12, nrm13, nrm14, nrm15, nrm16, nrm17, nrm18, nrm19, nrm20, nrm21, nrm22, nrm23, nrm24, nrm25, nrm26, nrm27, nrm28, nrm29, nrm30, nrm31 };
static uint32_t (*const KS1[32])(uint32_t) = { ks10, ks11, ks12, ks13, ks14, ks15, ks16, ks17, ks18, ks19, ks110, ks111, ks112, ks113, ks114, ks115, ks116, ks117, ks118, ks119, ks120, ks121, ks122, ks123, ks124, ks125, ks126, ks127, ks128, ks129, ks130, ks131 };
static uint32_t (*const FIL[32])(uint32_t, uint32_t, uint32_t, uint32_t) = { fil0, fil1, fil2, fil3, fil4, fil5, fil6, fil7, fil8, fil9, fil10, fil11, fil12, fil13, fil14, fil15, fil16, fil17, fil18, fil19, fil20, fil21, fil22, fil23, fil24, fil25, fil26, fil27, fil28, fil29, fil30, fil31 };

static void idle() { for (int i = 0; i < 100000 && (*GPU1 & 0x14000000) != 0x14000000; i++) { } }
static void oldPage() { idle(); *GPU0 = 0xE1000012u; idle(); for (volatile int i = 0; i < 200; i++) { } }
static int firstNew(const uint32_t* v) { for (int k = 0; k < 32; k++) if ((v[k] & 0x7FF) == 0x312) return k; return -1; }
static int firstSet(const uint32_t* v, int bit) { for (int k = 0; k < 32; k++) if ((v[k] >> bit) & 1) return k; return -1; }

int main() {
    initVideo(320, 240);
    printf("\ngpu/gpu-e1-vis1\n");
    printf("GP0(E1h) 012h -> 312h, k NOPs, GPUSTAT: page bits and 26/27/28. No assertions.\n\n");
    EnterCriticalSection();
    *GPU1 = 0x04000000;                         /* DMA off: the CPU feeds the words */
    static uint32_t w[32], c[32], s[32], f[32];
    for (int k = 0; k < 32; k++)
        for (int rep = 0; rep < 3; rep++) {
            oldPage(); w[k] = NRM[k](0xE1000312u);
            oldPage(); e1_flush(); c[k] = NRM[k](0xE1000312u);
            oldPage(); s[k] = KS1[k](0xE1000312u);
            oldPage(); f[k] = FIL[k](0xE1000312u, 0x02000000u, (400u << 16) | 512u, (2u << 16) | 16u);
        }
    oldPage();
    ExitCriticalSection();
    static const char* NAMES[4] = { "WARM", "COLD", "KS1", "FIL" };
    const uint32_t* SETS[4] = { w, c, s, f };
    for (int t = 0; t < 4; t++) {
        printf("%s:\n", NAMES[t]);
        for (int k = 0; k < 32; k++) {
            const uint32_t v = SETS[t][k];
            printf("  %s k=%2d  GPUSTAT %08x  page %03x  26/27/28 %d%d%d\n", NAMES[t], k, (int)v, (int)(v & 0x7FF), (int)((v >> 26) & 1), (int)((v >> 27) & 1), (int)((v >> 28) & 1));
        }
        printf("  %s page new at k=%d, bit 28 at k=%d, bit 26 at k=%d\n", NAMES[t], firstNew(SETS[t]), firstSet(SETS[t], 28), firstSet(SETS[t], 26));
    }
    printf("gpu/gpu-e1-vis1: Done.\n");
    for (;;) { }
}
