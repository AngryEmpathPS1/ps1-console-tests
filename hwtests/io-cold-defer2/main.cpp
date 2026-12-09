/*
 * io/io-cold-defer2 - A COLD STORE TRAIN'S COST BY THE CODE'S PLACE IN THE CACHE LINE (cold-io, 2026-12-08)
 *
 * WHY. io-cold-defer1 (SCPH-7001 x6, 199f4bceb): four cold stores starting at a line's word 0 read 29-31 on EVERY device (GP0, MDEC0, SPU,
 * DMA2, Timer 1's target) where this core reads 37-39, and any I/O read after them pays it back. gpu-acc-cold1's TRI to Timer 1, the same four
 * stores one word later in the line, reads 38-42 on the console, as the core does; gpu-acc-cold2's Timer 1 cases (three words later) 35 against
 * 43. So the shape is the line position's, not the device's: which accesses the line stream puts behind the next line's fill.
 *
 * WHAT IT DOES. 24 sequences, each starting on a cache line, then P = 0-3 nops (the first Timer 2 read at word P): lw Timer 2; four stores
 * (lui / ori / sw, as the fuzz host stores them) to GP0 (a triangle), MDEC0 (a quant table's first words, the MDEC reset first) or Timer 1's
 * target (on-die); then NONE or SAME (GPUSTAT, MDEC1, T1's counter); lw Timer 2 (system clock). The GPU reset and idle first (gpu-acc-cold1).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * 4 reps each, every rep printed. Every register written is restored after.
 *
 * READ IT LIKE THIS. A line: device, W<P> (+SAME), then WARM's and COLD's cycles. Down a device's four W rows: where the train is cheap;
 * across the devices at one W: whether the device matters at all. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/io-cold-defer2.exe --emu`.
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
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_W0_NONE\nf_GP0_W0_NONE:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_W0_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_W0_SAME\nf_GP0_W0_SAME:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t1, 0x814($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_W0_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_W1_NONE\nf_GP0_W1_NONE:\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_W1_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_W1_SAME\nf_GP0_W1_SAME:\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t1, 0x814($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_W1_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_W2_NONE\nf_GP0_W2_NONE:\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_W2_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_W2_SAME\nf_GP0_W2_SAME:\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t1, 0x814($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_W2_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_W3_NONE\nf_GP0_W3_NONE:\n  nop\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_W3_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GP0_W3_SAME\nf_GP0_W3_SAME:\n  nop\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x810($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x810($a0)\n  lw $t1, 0x814($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_GP0_W3_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_W0_NONE\nf_MDEC_W0_NONE:\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_W0_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_W0_SAME\nf_MDEC_W0_SAME:\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t1, 0x824($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_W0_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_W1_NONE\nf_MDEC_W1_NONE:\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_W1_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_W1_SAME\nf_MDEC_W1_SAME:\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t1, 0x824($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_W1_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_W2_NONE\nf_MDEC_W2_NONE:\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_W2_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_W2_SAME\nf_MDEC_W2_SAME:\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t1, 0x824($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_W2_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_W3_NONE\nf_MDEC_W3_NONE:\n  nop\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_W3_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MDEC_W3_SAME\nf_MDEC_W3_SAME:\n  nop\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x4000\n  ori $at, $at, 0x1\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lui $at, 0x101\n  ori $at, $at, 0x101\n  sw $at, 0x820($a0)\n  lw $t1, 0x824($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_MDEC_W3_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_W0_NONE\nf_T1_W0_NONE:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_W0_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_W0_SAME\nf_T1_W0_SAME:\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_W0_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_W1_NONE\nf_T1_W1_NONE:\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_W1_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_W1_SAME\nf_T1_W1_SAME:\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_W1_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_W2_NONE\nf_T1_W2_NONE:\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_W2_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_W2_SAME\nf_T1_W2_SAME:\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_W2_SAME(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_W3_NONE\nf_T1_W3_NONE:\n  nop\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_W3_NONE(uint32_t);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_T1_W3_SAME\nf_T1_W3_SAME:\n  nop\n  nop\n  nop\n  lw $t0, 0x120($a0)\n  lui $at, 0x2020\n  ori $at, $at, 0x6040\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lui $at, 0x4\n  ori $at, $at, 0x3c\n  sw $at, 0x118($a0)\n  lui $at, 0x28\n  ori $at, $at, 0x4\n  sw $at, 0x118($a0)\n  lw $t1, 0x110($a0)\n  lw $t2, 0x120($a0)\n  nop\n  subu $v0, $t2, $t0\n  jr $ra\n  andi $v0, $v0, 0xFFFF\n.popsection\n.set pop\n");
extern "C" uint32_t f_T1_W3_SAME(uint32_t);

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

static uint32_t (*const F[24])(uint32_t) = { f_GP0_W0_NONE, f_GP0_W0_SAME, f_GP0_W1_NONE, f_GP0_W1_SAME, f_GP0_W2_NONE, f_GP0_W2_SAME, f_GP0_W3_NONE, f_GP0_W3_SAME, f_MDEC_W0_NONE, f_MDEC_W0_SAME, f_MDEC_W1_NONE, f_MDEC_W1_SAME, f_MDEC_W2_NONE, f_MDEC_W2_SAME, f_MDEC_W3_NONE, f_MDEC_W3_SAME, f_T1_W0_NONE, f_T1_W0_SAME, f_T1_W1_NONE, f_T1_W1_SAME, f_T1_W2_NONE, f_T1_W2_SAME, f_T1_W3_NONE, f_T1_W3_SAME };
static const char* const NM[24] = { "GP0 W0", "GP0 W0+SAME", "GP0 W1", "GP0 W1+SAME", "GP0 W2", "GP0 W2+SAME", "GP0 W3", "GP0 W3+SAME", "MDEC W0", "MDEC W0+SAME", "MDEC W1", "MDEC W1+SAME", "MDEC W2", "MDEC W2+SAME", "MDEC W3", "MDEC W3+SAME", "T1 W0", "T1 W0+SAME", "T1 W1", "T1 W1+SAME", "T1 W2", "T1 W2+SAME", "T1 W3", "T1 W3+SAME" };
static uint16_t w[24][4], c[24][4];

int main() {
    printf("\nio/io-cold-defer2\n");
    printf("four stores to GP0, MDEC0 or the T1 target, then none or its own read, the first Timer 2 read at word 0-3 of a line, WARM and COLD. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), t1t = read16(0x1F801118u);
    uint16_t v23[4]; for (int i = 0; i < 4; i++) v23[i] = read16(0x1F801D70u + 2 * i);
    const uint32_t ma2 = read32(0x1F8010A0u), bc2 = read32(0x1F8010A4u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    for (int r = 0; r < 4; r++) for (int i = 0; i < 24; i++) {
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
    for (int i = 0; i < 24; i++) {
        printf("%-14s WARM", NM[i]);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)c[i][r]);
        printf("\n");
    }
    printf("\nio/io-cold-defer2: Done.\n");
    for (;;) VSync(0);
}
