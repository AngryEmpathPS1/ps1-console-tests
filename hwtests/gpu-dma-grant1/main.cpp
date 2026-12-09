/*
 * gpu/gpu-dma-grant1 - HOW MANY CYCLES AFTER CHCR2'S STORE DOES A GPU DMA BLOCK START TO HOLD A READ? (the GPU session, 2026-12-09)
 *
 * WHY. On the SCPH-7001 a Timer 2 read 1-4 cycles after CHCR2's store is not held by a 16-word block (io-cold-dmard1 c1e6bba5b warm 12 / 12 /
 * 14 / 15 at 0-3 nops; gpu-dma-size1 393171150), where gpu-dma-knee / -knee2 (a15dc6b70) hold one ~8 cycles in (their sled's own cycles) to
 * the block's end. A GPUSTAT read waits from 1 nop after the store (dmard1 37), not right after it (16). This core holds them all (36-37).
 * The grant cycle is DMA2's start against the CPU: this sweep reads it a nop at a time.
 *
 * WHAT IT DOES. WARM (each function run once against a RAM buffer first): lw Timer 2; GP1(04h) = 2; MADR2 (a triangle list in RAM); BCR2 = one
 * block of 16; CHCR2 = 01000201h; Q nops (0..15); [S1: a GPUSTAT read]; lw Timer 2. One asm function per (Q, S), each aligned to a 16-byte
 * line. The GPU reset and idle, the channel idle, before each. 4 reps.
 *
 * READ IT LIKE THIS. Not held, a row is its instructions' cycles (a cycle a nop); held, it jumps to the block's end and stays flat until Q
 * carries the read past it. The first held Q is the grant. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-dma-grant1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t pk[16] __attribute__((aligned(16))) = { 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004, 0x20206040, 0x40004, 0x4003c, 0x280004 };
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ0S0\ngrQ0S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ0S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ1S0\ngrQ1S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ1S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ2S0\ngrQ2S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ2S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ3S0\ngrQ3S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ3S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ4S0\ngrQ4S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ4S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ5S0\ngrQ5S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ5S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ6S0\ngrQ6S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ6S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ7S0\ngrQ7S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ7S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ8S0\ngrQ8S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ8S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ9S0\ngrQ9S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ9S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ10S0\ngrQ10S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ10S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ11S0\ngrQ11S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ11S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ12S0\ngrQ12S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ12S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ13S0\ngrQ13S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ13S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ14S0\ngrQ14S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ14S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ15S0\ngrQ15S0:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ15S0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ0S1\ngrQ0S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ0S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ1S1\ngrQ1S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ1S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ2S1\ngrQ2S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ2S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ3S1\ngrQ3S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ3S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ4S1\ngrQ4S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ4S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ5S1\ngrQ5S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ5S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ6S1\ngrQ6S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ6S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ7S1\ngrQ7S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ7S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ8S1\ngrQ8S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ8S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ9S1\ngrQ9S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ9S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ10S1\ngrQ10S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ10S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ11S1\ngrQ11S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ11S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ12S1\ngrQ12S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ12S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ13S1\ngrQ13S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ13S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ14S1\ngrQ14S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ14S1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.text\n.align 4\n.global grQ15S1\ngrQ15S1:\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0400\n  ori $at, $at, 0x0002\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0x0A0($a0)\n"
    "  sw $a2, 0x0A4($a0)\n"
    "  lui $at, 0x0100\n  ori $at, $at, 0x0201\n  sw $at, 0x0A8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x814($a0)\n"
    "  lw $t1, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t1, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".set pop\n");
extern "C" uint32_t grQ15S1(uint32_t b, uint32_t madr, uint32_t bcr);

static uint32_t (*const F[32])(uint32_t, uint32_t, uint32_t) = { grQ0S0, grQ1S0, grQ2S0, grQ3S0, grQ4S0, grQ5S0, grQ6S0, grQ7S0, grQ8S0, grQ9S0, grQ10S0, grQ11S0, grQ12S0, grQ13S0, grQ14S0, grQ15S0, grQ0S1, grQ1S1, grQ2S1, grQ3S1, grQ4S1, grQ5S1, grQ6S1, grQ7S1, grQ8S1, grQ9S1, grQ10S1, grQ11S1, grQ12S1, grQ13S1, grQ14S1, grQ15S1 };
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
    waitT2(2000);
}
static uint16_t w[32][4];

int main() {
    printf("\ngpu/gpu-dma-grant1\n");
    printf("WARM: a 16-word GPU DMA2 block, Q nops after CHCR2's store, [a GPUSTAT read], a Timer 2 read: cycles by Q. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    write32(0x1F8010F0u, read32(0x1F8010F0u) | 0x00000800u);   // DPCR: DMA2 enabled
    const uint32_t ra = (uint32_t)&pk[0];
    for (int r = 0; r < 4; r++) for (int f = 0; f < 32; f++) {
        prep(); F[f]((uint32_t)&dummy[0], (uint32_t)&dummy[0x100], 0x00010010u); w[f][r] = (uint16_t)F[f](0x1F801000u, ra, 0x00010010u);
    }
    gpuIdle(); dmaIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf(" Q   TIMER              +GPUSTAT\n");
    for (int q = 0; q < 16; q++) {
        printf("%2d ", q);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[q][r]);
        printf("   ");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[16 + q][r]);
        printf("\n");
    }
    printf("\ngpu/gpu-dma-grant1: Done.\n");
    for (;;) VSync(0);
}
