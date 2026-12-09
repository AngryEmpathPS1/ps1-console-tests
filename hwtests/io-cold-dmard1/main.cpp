/*
 * io/io-cold-dmard1 - A COLD ON-DIE READ WHILE A DMA CHANNEL IS ACTIVE, BY ITS WORD IN THE LINE (cold-io, 2026-12-09)
 *
 * WHY. gpu-dma-size1 (the GPU session's, SCPH-7001 x6, 393171150): a DMA2 block started from cold code, the end Timer 2 read at word 1 / 2 / 3 /
 * 0 of its line, reads 20 / 27 / 24 / 22 on the console where this core reads 19 / 20 / 25 / 22. The core takes the code off the line stream
 * while ANY DMA channel is active (cbHere), so a word-2 read never gets the next-fill hold io-cold-defer2 measured (W2 33 against W0 29); and
 * keeping it in the stream overshoots words 1 and 0 by 13-15. r3 (5 seeds) has ~111 such reads per seed inside the cases' cold code (GPUREAD,
 * MDEC0 / MDEC1, GPUSTAT; experiments/coldio/gp0post/dmareach-preload.js) - so the rule reaches the fuzz scoreboard, MDEC's cold gap included.
 *
 * WHAT IT DOES. 70 sequences, each starting on a cache line: P nops; lw Timer 2; lui / ori / sw the device's control (GP1(04h) or MDEC1);
 * sw MADR; sw BCR; lui / ori / sw CHCR; Q nops; none or the device's status read (GPUSTAT / MDEC1); lw Timer 2. Five kinds:
 *   G    GPU DMA mode 2 and DMA2 started: 16 GP0 NOPs (gpu-dma-size1's body, its exact asm)
 *   GN   GPU DMA off and DMA2 started: armed, never requested, never moves a word (stopped after)
 *   GOFF CHCR2's start bit clear: the same stores, no DMA active - the stream's own rule, the control
 *   M    MDEC1 DMA0 request on, DMA0 started: a 17-word luma quant table into MDEC0 (the MDEC reset first)
 *   MN   MDEC1 requests off, DMA0 started: armed, never requested (stopped after)
 * Positions: P = 0-3 with Q = 0, then P = 0 with Q = 1-3, so the end read takes every word twice (W in the row name).
 *   WARM: run once at a RAM buffer (the I-cache warmed), then at 1F801000h;  COLD: BIOS A(44h) FlushCache, then at 1F801000h.
 * 4 reps each, every rep printed. Every register written is restored after; each run's DMA waited out (bounded) or stopped.
 *
 * READ IT LIKE THIS. Down a kind's rows: the word rule while that DMA is active. G / GN / GOFF at one W: does an active DMA change the read at
 * all, and does it matter whether it ever moves a word. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/io-cold-dmard1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define MDEC1 0x1F801824u
#define CHCR0 0x1F801088u
#define CHCR2 0x1F8010A8u
#define DPCR 0x1F8010F0u

static volatile uint32_t dummy[0x380] __attribute__((aligned(16)));
static volatile uint32_t gk[16] __attribute__((aligned(16)));   // 16 GP0 NOPs
static volatile uint32_t mq[17] __attribute__((aligned(16))) = { 0x40000000u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u, 0x01010101u };   // MDEC(2) luma table
__asm__(".set push\n.set noreorder\n.global ac_flush\nac_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache
extern "C" void ac_flush();
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P0Q0\nf_G_P0Q0:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P0Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P0Q0_S\nf_G_P0Q0_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P0Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P1Q0\nf_G_P1Q0:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P1Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P1Q0_S\nf_G_P1Q0_S:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P1Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P2Q0\nf_G_P2Q0:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P2Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P2Q0_S\nf_G_P2Q0_S:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P2Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P3Q0\nf_G_P3Q0:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P3Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P3Q0_S\nf_G_P3Q0_S:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P3Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P0Q1\nf_G_P0Q1:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P0Q1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P0Q1_S\nf_G_P0Q1_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P0Q1_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P0Q2\nf_G_P0Q2:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P0Q2(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P0Q2_S\nf_G_P0Q2_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P0Q2_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P0Q3\nf_G_P0Q3:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P0Q3(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_G_P0Q3_S\nf_G_P0Q3_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_G_P0Q3_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P0Q0\nf_GN_P0Q0:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P0Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P0Q0_S\nf_GN_P0Q0_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P0Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P1Q0\nf_GN_P1Q0:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P1Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P1Q0_S\nf_GN_P1Q0_S:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P1Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P2Q0\nf_GN_P2Q0:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P2Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P2Q0_S\nf_GN_P2Q0_S:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P2Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P3Q0\nf_GN_P3Q0:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P3Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P3Q0_S\nf_GN_P3Q0_S:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P3Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P0Q1\nf_GN_P0Q1:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P0Q1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P0Q1_S\nf_GN_P0Q1_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P0Q1_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P0Q2\nf_GN_P0Q2:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P0Q2(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P0Q2_S\nf_GN_P0Q2_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P0Q2_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P0Q3\nf_GN_P0Q3:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P0Q3(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GN_P0Q3_S\nf_GN_P0Q3_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x0\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GN_P0Q3_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P0Q0\nf_GOFF_P0Q0:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P0Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P0Q0_S\nf_GOFF_P0Q0_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P0Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P1Q0\nf_GOFF_P1Q0:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P1Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P1Q0_S\nf_GOFF_P1Q0_S:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P1Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P2Q0\nf_GOFF_P2Q0:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P2Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P2Q0_S\nf_GOFF_P2Q0_S:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P2Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P3Q0\nf_GOFF_P3Q0:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P3Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P3Q0_S\nf_GOFF_P3Q0_S:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P3Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P0Q1\nf_GOFF_P0Q1:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P0Q1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P0Q1_S\nf_GOFF_P0Q1_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P0Q1_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P0Q2\nf_GOFF_P0Q2:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P0Q2(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P0Q2_S\nf_GOFF_P0Q2_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P0Q2_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P0Q3\nf_GOFF_P0Q3:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P0Q3(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_GOFF_P0Q3_S\nf_GOFF_P0Q3_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x400\n  ori $at, $at, 0x2\n  sw $at, 0x814($a0)\n"
    "  sw $a1, 0xa0($a0)\n"
    "  sw $a2, 0xa4($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x201\n  sw $at, 0xa8($a0)\n"
    "  nop\n""  nop\n""  nop\n""  lw $t1, 0x814($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_GOFF_P0Q3_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P0Q0\nf_M_P0Q0:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P0Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P0Q0_S\nf_M_P0Q0_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P0Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P1Q0\nf_M_P1Q0:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P1Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P1Q0_S\nf_M_P1Q0_S:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P1Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P2Q0\nf_M_P2Q0:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P2Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P2Q0_S\nf_M_P2Q0_S:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P2Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P3Q0\nf_M_P3Q0:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P3Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P3Q0_S\nf_M_P3Q0_S:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P3Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P0Q1\nf_M_P0Q1:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P0Q1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P0Q1_S\nf_M_P0Q1_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P0Q1_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P0Q2\nf_M_P0Q2:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P0Q2(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P0Q2_S\nf_M_P0Q2_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  nop\n""  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P0Q2_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P0Q3\nf_M_P0Q3:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P0Q3(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_M_P0Q3_S\nf_M_P0Q3_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x4000\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  nop\n""  nop\n""  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_M_P0Q3_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P0Q0\nf_MN_P0Q0:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P0Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P0Q0_S\nf_MN_P0Q0_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P0Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P1Q0\nf_MN_P1Q0:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P1Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P1Q0_S\nf_MN_P1Q0_S:\n"
    "  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P1Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P2Q0\nf_MN_P2Q0:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P2Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P2Q0_S\nf_MN_P2Q0_S:\n"
    "  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P2Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P3Q0\nf_MN_P3Q0:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P3Q0(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P3Q0_S\nf_MN_P3Q0_S:\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P3Q0_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P0Q1\nf_MN_P0Q1:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P0Q1(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P0Q1_S\nf_MN_P0Q1_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P0Q1_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P0Q2\nf_MN_P0Q2:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P0Q2(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P0Q2_S\nf_MN_P0Q2_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  nop\n""  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P0Q2_S(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P0Q3\nf_MN_P0Q3:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  nop\n""  nop\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P0Q3(uint32_t b, uint32_t madr, uint32_t bcr);
__asm__(".set push\n.set noreorder\n.set noat\n.pushsection .text\n.align 4\n.global f_MN_P0Q3_S\nf_MN_P0Q3_S:\n"
    
    "  lw $t0, 0x120($a0)\n"
    "  lui $at, 0x0\n  ori $at, $at, 0x0\n  sw $at, 0x824($a0)\n"
    "  sw $a1, 0x80($a0)\n"
    "  sw $a2, 0x84($a0)\n"
    "  lui $at, 0x100\n  ori $at, $at, 0x201\n  sw $at, 0x88($a0)\n"
    "  nop\n""  nop\n""  nop\n""  lw $t1, 0x824($a0)\n"
    "  lw $t2, 0x120($a0)\n"
    "  nop\n"
    "  subu $v0, $t2, $t0\n"
    "  jr $ra\n"
    "  andi $v0, $v0, 0xffff\n"
    ".popsection\n.set pop\n");
extern "C" uint32_t f_MN_P0Q3_S(uint32_t b, uint32_t madr, uint32_t bcr);

static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void dmaIdle(uint32_t ch) { for (int i = 0; i < 400000 && (read32(ch) & 0x01000000u); i++) {} }
static void stopAll() {
    dmaIdle(CHCR2); dmaIdle(CHCR0);
    write32(CHCR2, 0); write32(CHCR0, 0);   // an armed-but-never-requested channel (GN / MN) is stopped here
    write32(GP1, 0x04000000u); write32(MDEC1, 0x80000000u);
}
static void prep(int m) {
    stopAll(); gpuIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(MDEC1, 0x80000000u);
    (void)m;
    waitT2(2000);
}

static uint32_t (*const F[70])(uint32_t, uint32_t, uint32_t) = { f_G_P0Q0, f_G_P0Q0_S, f_G_P1Q0, f_G_P1Q0_S, f_G_P2Q0, f_G_P2Q0_S, f_G_P3Q0, f_G_P3Q0_S, f_G_P0Q1, f_G_P0Q1_S, f_G_P0Q2, f_G_P0Q2_S, f_G_P0Q3, f_G_P0Q3_S, f_GN_P0Q0, f_GN_P0Q0_S, f_GN_P1Q0, f_GN_P1Q0_S, f_GN_P2Q0, f_GN_P2Q0_S, f_GN_P3Q0, f_GN_P3Q0_S, f_GN_P0Q1, f_GN_P0Q1_S, f_GN_P0Q2, f_GN_P0Q2_S, f_GN_P0Q3, f_GN_P0Q3_S, f_GOFF_P0Q0, f_GOFF_P0Q0_S, f_GOFF_P1Q0, f_GOFF_P1Q0_S, f_GOFF_P2Q0, f_GOFF_P2Q0_S, f_GOFF_P3Q0, f_GOFF_P3Q0_S, f_GOFF_P0Q1, f_GOFF_P0Q1_S, f_GOFF_P0Q2, f_GOFF_P0Q2_S, f_GOFF_P0Q3, f_GOFF_P0Q3_S, f_M_P0Q0, f_M_P0Q0_S, f_M_P1Q0, f_M_P1Q0_S, f_M_P2Q0, f_M_P2Q0_S, f_M_P3Q0, f_M_P3Q0_S, f_M_P0Q1, f_M_P0Q1_S, f_M_P0Q2, f_M_P0Q2_S, f_M_P0Q3, f_M_P0Q3_S, f_MN_P0Q0, f_MN_P0Q0_S, f_MN_P1Q0, f_MN_P1Q0_S, f_MN_P2Q0, f_MN_P2Q0_S, f_MN_P3Q0, f_MN_P3Q0_S, f_MN_P0Q1, f_MN_P0Q1_S, f_MN_P0Q2, f_MN_P0Q2_S, f_MN_P0Q3, f_MN_P0Q3_S };
static const char* const NM[70] = { "G P0Q0 W1", "G P0Q0 W2+STAT", "G P1Q0 W2", "G P1Q0 W3+STAT", "G P2Q0 W3", "G P2Q0 W0+STAT", "G P3Q0 W0", "G P3Q0 W1+STAT", "G P0Q1 W2", "G P0Q1 W3+STAT", "G P0Q2 W3", "G P0Q2 W0+STAT", "G P0Q3 W0", "G P0Q3 W1+STAT", "GN P0Q0 W1", "GN P0Q0 W2+STAT", "GN P1Q0 W2", "GN P1Q0 W3+STAT", "GN P2Q0 W3", "GN P2Q0 W0+STAT", "GN P3Q0 W0", "GN P3Q0 W1+STAT", "GN P0Q1 W2", "GN P0Q1 W3+STAT", "GN P0Q2 W3", "GN P0Q2 W0+STAT", "GN P0Q3 W0", "GN P0Q3 W1+STAT", "GOFF P0Q0 W1", "GOFF P0Q0 W2+STAT", "GOFF P1Q0 W2", "GOFF P1Q0 W3+STAT", "GOFF P2Q0 W3", "GOFF P2Q0 W0+STAT", "GOFF P3Q0 W0", "GOFF P3Q0 W1+STAT", "GOFF P0Q1 W2", "GOFF P0Q1 W3+STAT", "GOFF P0Q2 W3", "GOFF P0Q2 W0+STAT", "GOFF P0Q3 W0", "GOFF P0Q3 W1+STAT", "M P0Q0 W1", "M P0Q0 W2+STAT", "M P1Q0 W2", "M P1Q0 W3+STAT", "M P2Q0 W3", "M P2Q0 W0+STAT", "M P3Q0 W0", "M P3Q0 W1+STAT", "M P0Q1 W2", "M P0Q1 W3+STAT", "M P0Q2 W3", "M P0Q2 W0+STAT", "M P0Q3 W0", "M P0Q3 W1+STAT", "MN P0Q0 W1", "MN P0Q0 W2+STAT", "MN P1Q0 W2", "MN P1Q0 W3+STAT", "MN P2Q0 W3", "MN P2Q0 W0+STAT", "MN P3Q0 W0", "MN P3Q0 W1+STAT", "MN P0Q1 W2", "MN P0Q1 W3+STAT", "MN P0Q2 W3", "MN P0Q2 W0+STAT", "MN P0Q3 W0", "MN P0Q3 W1+STAT" };
static const uint8_t KI[70] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4 };
static uint16_t w[70][4], c[70][4];

int main() {
    printf("\nio/io-cold-dmard1\n");
    printf("a DMA2 / DMA0 started, armed only, or not started from cold code, then none or the device's status read, the end Timer 2 read at word 0-3, WARM and COLD. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    const uint32_t dp = read32(DPCR), ma0 = read32(0x1F801080u), bc0 = read32(0x1F801084u), ma2 = read32(0x1F8010A0u), bc2 = read32(0x1F8010A4u);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    write32(GP1, 0x03000001u); write32(GP1, 0x08000000u | (pal << 3));
    write32(DPCR, dp | 0x00000808u);   // DPCR: DMA0 and DMA2 enabled
    for (int r = 0; r < 4; r++) for (int i = 0; i < 70; i++) {
        const int m = KI[i] >= 3;
        const uint32_t ra = m ? (uint32_t)&mq[0] : (uint32_t)&gk[0], bcr = m ? 0x00010011u : 0x00010010u;
        prep(m); F[i]((uint32_t)&dummy[0], (uint32_t)&dummy[0x100], bcr); w[i][r] = (uint16_t)F[i](0x1F801000u, ra, bcr);
        prep(m); ac_flush(); c[i][r] = (uint16_t)F[i](0x1F801000u, ra, bcr);
    }
    stopAll(); gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write32(0x1F801080u, ma0); write32(0x1F801084u, bc0); write32(0x1F8010A0u, ma2); write32(0x1F8010A4u, bc2);
    write32(DPCR, dp);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < 70; i++) {
        printf("%-18s WARM", NM[i]);
        for (int r = 0; r < 4; r++) printf(" %3d", (int)w[i][r]);
        printf("  COLD");
        for (int r = 0; r < 4; r++) printf(" %3d", (int)c[i][r]);
        printf("\n");
    }
    printf("\nio/io-cold-dmard1: Done.\n");
    for (;;) VSync(0);
}
