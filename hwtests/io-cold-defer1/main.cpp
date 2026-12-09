/*
 * io/io-cold-defer1 - IS A COLD STORE'S COST DEFERRED TO THE SAME DEVICE'S NEXT READ ON EVERY DEVICE, OR ON THE GPU ALONE? (cold-io, 2026-12-08)
 *
 * WHY. gpu-acc-cold1 / -cold2 (SCPH-7001 x6, c1dc12942 / e20c31d4b): from cold code a primitive's GP0 stores cost the console 10-13 cycles
 * LESS than this core charges, and the next GPUSTAT / GPUREAD read pays them back; no other follower pays (the paired knob PSX_GPS / PSX_GPR,
 * experiments/coldio/gp0post). On the 7001 scoreboard's r3, cold error is 9,501 against 3,810 warm, and after the GPU (2,063) the biggest cold
 * modes are MDEC (1,646), DMA (1,635) and SPU (1,047). If every device's cold stores are deferred to its next read, it is one bus mechanism.
 *
 * WHAT IT DOES. 15 sequences, each starting on a cache line: lw Timer 2; four stores to ONE device (lui / ori / sw or sh, as the fuzz host
 * stores them) - GP0 (a triangle), MDEC0 (a quant table's first words, the MDEC reset first), SPU voice 23's registers (halfwords, voice off),
 * DMA2's MADR / BCR (not started), Timer 1's target (on-die, the control); then NONE, SAME (the device's own status: GPUSTAT, MDEC1, SPUSTAT,
 * CHCR2, T1's counter) or OTHER (Timer 1's counter; for T1, DPCR); lw Timer 2 (system clock). The GPU reset and idle first (gpu-acc-cold1).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * 4 reps each, every rep printed. Every register written is restored after.
 *
 * READ IT LIKE THIS. Per device, COLD SAME - COLD NONE against T1's: a device whose stores are deferred reads NONE low and SAME high (GP0's
 * shape: 29 / 39 where T1 reads 35-43 / 37); one whose stores are paid at the store reads like T1. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/io-cold-defer1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define MDEC1 0x1F801824u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
__asm__(".set push\n.set noreorder\n.global ac_flush\nac_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_NONE\nf_GP0_NONE:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_SAME\nf_GP0_SAME:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t1, 0x814($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_OTHER\nf_GP0_OTHER:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_OTHER(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_NONE\nf_MDEC_NONE:\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_SAME\nf_MDEC_SAME:\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t1, 0x824($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_OTHER\nf_MDEC_OTHER:\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_OTHER(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_SPU_NONE\nf_SPU_NONE:\n  lw $t0, 0x120($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x0\n  sh $at, 0xd70($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x0\n  sh $at, 0xd72($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x1000\n  sh $at, 0xd74($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x200\n  sh $at, 0xd76($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_SPU_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_SPU_SAME\nf_SPU_SAME:\n  lw $t0, 0x120($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x0\n  sh $at, 0xd70($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x0\n  sh $at, 0xd72($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x1000\n  sh $at, 0xd74($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x200\n  sh $at, 0xd76($a0)\n  lhu $t1, 0xDAE($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_SPU_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_SPU_OTHER\nf_SPU_OTHER:\n  lw $t0, 0x120($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x0\n  sh $at, 0xd70($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x0\n  sh $at, 0xd72($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x1000\n  sh $at, 0xd74($a0)\n  lui $at, 0x0\n  ori $at, $at, 0x200\n  sh $at, 0xd76($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_SPU_OTHER(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_DMA_NONE\nf_DMA_NONE:\n  lw $t0, 0x120($a0)\n  lui $at, 0x10\n  ori $at, $at, 0x0\n  sw $at, 0xa0($a0)\n  lui $at, 0x1\n  ori $at, $at, 0x10\n  sw $at, 0xa4($a0)\n  lui $at, 0x10\n  ori $at, $at, 0x0\n  sw $at, 0xa0($a0)\n  lui $at, 0x1\n  ori $at, $at, 0x10\n  sw $at, 0xa4($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_DMA_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_DMA_SAME\nf_DMA_SAME:\n  lw $t0, 0x120($a0)\n  lui $at, 0x10\n  ori $at, $at, 0x0\n  sw $at, 0xa0($a0)\n  lui $at, 0x1\n  ori $at, $at, 0x10\n  sw $at, 0xa4($a0)\n  lui $at, 0x10\n  ori $at, $at, 0x0\n  sw $at, 0xa0($a0)\n  lui $at, 0x1\n  ori $at, $at, 0x10\n  sw $at, 0xa4($a0)\n  lw $t1, 0x0A8($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_DMA_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_DMA_OTHER\nf_DMA_OTHER:\n  lw $t0, 0x120($a0)\n  lui $at, 0x10\n  ori $at, $at, 0x0\n  sw $at, 0xa0($a0)\n  lui $at, 0x1\n  ori $at, $at, 0x10\n  sw $at, 0xa4($a0)\n  lui $at, 0x10\n  ori $at, $at, 0x0\n  sw $at, 0xa0($a0)\n  lui $at, 0x1\n  ori $at, $at, 0x10\n  sw $at, 0xa4($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_DMA_OTHER(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_NONE\nf_T1_NONE:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_SAME\nf_T1_SAME:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_OTHER\nf_T1_OTHER:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t1, 0x0F0($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_OTHER(uint32_t);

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
    write32(MDEC1, 0x80000000u);
    waitT2(2000);
}

static uint32_t (*const F[15])(uint32_t) = { f_GP0_NONE, f_GP0_SAME, f_GP0_OTHER, f_MDEC_NONE, f_MDEC_SAME, f_MDEC_OTHER, f_SPU_NONE, f_SPU_SAME, f_SPU_OTHER, f_DMA_NONE, f_DMA_SAME, f_DMA_OTHER, f_T1_NONE, f_T1_SAME, f_T1_OTHER };
static const char* const NM[15] = { "GP0 NONE", "GP0 SAME", "GP0 OTHER", "MDEC NONE", "MDEC SAME", "MDEC OTHER", "SPU NONE", "SPU SAME", "SPU OTHER", "DMA NONE", "DMA SAME", "DMA OTHER", "T1 NONE", "T1 SAME", "T1 OTHER" };
static uint16_t w[15][4], c[15][4];

int main() {
    printf("\nio/io-cold-defer1\n");
    printf("four stores to one device (GP0, MDEC0, SPU voice 23, DMA2 MADR/BCR, T1 target), then none / its own read / another, between two Timer 2 reads, WARM and COLD. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), t1t = read16(0x1F801118u);
    uint16_t v23[4]; for (int i = 0; i < 4; i++) v23[i] = read16(0x1F801D70u + 2 * i);
    const uint32_t ma2 = read32(0x1F8010A0u), bc2 = read32(0x1F8010A4u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    for (int r = 0; r < 4; r++) for (int i = 0; i < 15; i++) {
        prep(); F[i]((uint32_t)&dummy[0]); w[i][r] = (uint16_t)F[i](0x1F801000u);
        prep(); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u);
    }
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write32(MDEC1, 0x80000000u);
    for (int i = 0; i < 4; i++) write16(0x1F801D70u + 2 * i, v23[i]);
    write32(0x1F8010A0u, ma2); write32(0x1F8010A4u, bc2);
    write16(0x1F801118u, t1t);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < 15; i++) {
        printf("%-12s WARM", NM[i]);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)c[i][r]);
        printf("\n");
    }
    printf("\nio/io-cold-defer1: Done.\n");
    for (;;) VSync(0);
}
