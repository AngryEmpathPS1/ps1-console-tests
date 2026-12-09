/*
 * gpu/gpu-acc-cold3 - GP0 TRAFFIC INTO AN IDLE GPU AGAINST ONE STILL DRAWING, WARM AND COLD (the GPU session, 2026-12-09).
 *
 * WHY. The 7001 scoreboard's r3 GPU cases run early COLD on this core (-1911 over 69 cases, warm -174): a least-squares fit over their ops puts
 * it on GPU DMAs (-5.2 an op) and CPU-fed polygons (-9..-13), and the traced steps (fuzz 900011-18, the 900010-519 walk) are where stores or
 * blocks meet a GPU still drawing (STATUS "Where the r3 GPU cold bias lives", 166842fcb). gpu-acc-cold1 / -cold2 met an idle GPU only. No CPU
 * cold-stream knob reaches the walks. Here the same code runs against three GPU states; cold-io's io-cold-defer1 showed a GP0-vs-T1 comparison
 * mixes in the line offset, so this test compares a function with ITSELF - one function a sequence, the GPU's state the only difference.
 *
 * WHAT IT DOES. 11 sequences between two Timer 2 reads (system clock): a triangle's 4 words (lui / ori / sw), a textured triangle's 7, the
 * triangle then a GPUSTAT read, the triangle by DMA2 (GP1(04h) = 2, MADR, BCR one block of 4, CHCR 01000201h; the fuzz host's way), and -
 * main's lead: r3's early cases are CHAINS into a drawing GPU - 2 to 6 triangles back to back (8-24 words, past the 16-word FIFO) and
 * DMA2 blocks of 16 and 2 x 16 words: where the first store or block stalls, and the next ones. Each
 * against the GPU: IDLE (reset, waited idle); DRAW (a gouraud quad over the whole 128 x 64 drawing area, stored just before: drawing, its FIFO
 * empty); DRAWQ (the same, and a 4-word triangle stored behind it, waiting in the FIFO).
 *   WARM: the sequence once at a RAM buffer (the I-cache warmed), then the state, then at 1F801000h;  COLD: BIOS A(44h) FlushCache, the state,
 *   then at 1F801000h. 4 reps each, every rep printed.
 *
 * READ IT LIKE THIS. A line: the sequence and the state, then WARM's and COLD's cycles. Each sequence against its own IDLE line: what a drawing
 * GPU (and a queued word behind it) adds, warm and cold. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-acc-cold3.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t pk[32] __attribute__((aligned(16))) = { 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004 };
__asm__(".set push\n.set noreorder\n.global ac_flush\nac_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void dmaIdle() { for (int i = 0; i < 400000 && (read32(0x1F8010A8u) & 0x01000000u); i++) {} }
static void prep() {
    gpuIdle(); dmaIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(GP0, 0x02404040u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    gpuIdle();
    waitT2(2000);
}
static void state(int s) {   // 0 IDLE; 1 DRAW: a gouraud quad over the drawing area; 2 DRAWQ: and a triangle queued behind it
    if (s == 0) return;
    write32(GP0, 0x38102030u); write32(GP0, 0u); write32(GP0, 0x00302010u); write32(GP0, 127u);
    write32(GP0, 0x00203010u); write32(GP0, (63u << 16)); write32(GP0, 0x00102030u); write32(GP0, (63u << 16) | 127u);
    if (s == 2) { write32(GP0, 0x20304050u); write32(GP0, (8u << 16) | 8u); write32(GP0, (8u << 16) | 40u); write32(GP0, (30u << 16) | 8u); }
    waitT2(16);
}

static uint32_t f_TRI(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TTRI(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRI_STAT(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_DMA(uint32_t b, uint32_t r) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x400\n"
        "ori $at, $at, 0x2\n"
        "sw $at, 0x814(%[b])\n"
        "sw %[r], 0x0A0(%[b])\n"
        "lui $at, 0x1\n"
        "ori $at, $at, 0x4\n"
        "sw $at, 0x0A4(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x201\n"
        "sw $at, 0x0A8(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRIX2(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRIX3(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRIX4(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRIX5(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_TRIX6(uint32_t b, uint32_t r) {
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
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_DMA16(uint32_t b, uint32_t r) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x400\n"
        "ori $at, $at, 0x2\n"
        "sw $at, 0x814(%[b])\n"
        "sw %[r], 0x0A0(%[b])\n"
        "lui $at, 0x1\n"
        "ori $at, $at, 0x10\n"
        "sw $at, 0x0A4(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x201\n"
        "sw $at, 0x0A8(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}
static uint32_t f_DMA2X16(uint32_t b, uint32_t r) {
    uint32_t ta, tb, v;
    __asm__ volatile(
        ".set push\n.set noreorder\n.set noat\n"
        "lw %[ta], 0x120(%[b])\n"
        "lui $at, 0x400\n"
        "ori $at, $at, 0x2\n"
        "sw $at, 0x814(%[b])\n"
        "sw %[r], 0x0A0(%[b])\n"
        "lui $at, 0x2\n"
        "ori $at, $at, 0x10\n"
        "sw $at, 0x0A4(%[b])\n"
        "lui $at, 0x100\n"
        "ori $at, $at, 0x201\n"
        "sw $at, 0x0A8(%[b])\n"
        "lw %[tb], 0x120(%[b])\n"
        "nop\n"
        ".set pop\n"
        : [ta] "=&r"(ta), [tb] "=&r"(tb), [v] "=&r"(v) : [b] "r"(b), [r] "r"(r) : "memory");
    (void)v;
    return (tb - ta) & 0xFFFF;
}

static uint32_t (*const F[11])(uint32_t, uint32_t) = { f_TRI, f_TTRI, f_TRI_STAT, f_DMA, f_TRIX2, f_TRIX3, f_TRIX4, f_TRIX5, f_TRIX6, f_DMA16, f_DMA2X16 };
static const char* const NM[11] = { "TRI", "TTRI", "TRI+STAT", "DMA", "TRIx2", "TRIx3", "TRIx4", "TRIx5", "TRIx6", "DMA16", "DMA2x16" };
static const char* const SN[3] = { "IDLE", "DRAW", "DRAWQ" };
static uint16_t w[11][3][4], c[11][3][4];

int main() {
    printf("\ngpu/gpu-acc-cold3\n");
    printf("GP0 traffic between two Timer 2 reads into an IDLE GPU, one DRAWing, one DRAWing with a triangle queued, WARM and COLD (FlushCache). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    write32(0x1F8010F0u, read32(0x1F8010F0u) | 0x00000800u);   // DPCR: DMA2 enabled
    const uint32_t ra = (uint32_t)&pk[0];
    for (int r = 0; r < 4; r++) for (int i = 0; i < 11; i++) for (int s = 0; s < 3; s++) {
        prep(); F[i]((uint32_t)&dummy[0], (uint32_t)&dummy[0x100]); state(s); w[i][s][r] = (uint16_t)F[i](0x1F801000u, ra);
        prep(); ac_flush(); state(s); c[i][s][r] = (uint16_t)F[i](0x1F801000u, ra);
    }
    gpuIdle(); dmaIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < 11; i++) for (int s = 0; s < 3; s++) {
        printf("%-9s %-6s WARM", NM[i], SN[s]);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[i][s][r]);
        printf("  COLD");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)c[i][s][r]);
        printf("\n");
    }
    printf("\ngpu/gpu-acc-cold3: Done.\n");
    for (;;) VSync(0);
}
