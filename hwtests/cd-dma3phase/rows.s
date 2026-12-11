# hwtests/cd-dma3phase rows (the CD session, 2026-12-11): ph16 runs one sector's 16 DMA3 rows back to back. Each row: MADR / BCR (32
# words), a spacer of exactly k cycles (a jalr into a 32-nop slide, k from the table), a Timer 2 read (s), the CHCR store, then five
# Timer 2 reads in a row - each takes the next CPU window between pieces, or the transfer's end - stored to the scratchpad (no bus).
# The first gets in before the DMA takes the bus; the last always waits for the end (32 words: 1, 2 or 4 pieces), so the next row
# starts a fixed time + k after this row's end.
# a0 = MADR, a1 = CHCR value, a2 = 16-byte table of k (0-32), a3 = out (scratchpad, 16 x 6 halfwords).
.set push
.set noreorder
.set noat
.section .text
.balign 4096
.global ph16
ph16:
 addiu $sp, $sp, -8
 sw $ra, 0($sp)
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 lui $t8, %hi(phslide)
 addiu $t8, $t8, %lo(phslide)
 jalr $t8
 nop
 ori $t7, $zero, 16
2:
 sw $a0, 0xB0($t9)
 ori $t0, $zero, 32
 sw $t0, 0xB4($t9)
 lbu $t1, 0($a2)
 addiu $a2, $a2, 1
 sll $t1, $t1, 2
 addiu $t2, $t8, 128
 subu $t2, $t2, $t1
 jalr $t2
 nop
 lhu $v0, 0x120($t9)
 sw $a1, 0xB8($t9)
 lhu $v1, 0x120($t9)
 lhu $t3, 0x120($t9)
 lhu $t4, 0x120($t9)
 lhu $t5, 0x120($t9)
 lhu $t6, 0x120($t9)
 sh $v0, 0($a3)
 sh $v1, 2($a3)
 sh $t3, 4($a3)
 sh $t4, 6($a3)
 sh $t5, 8($a3)
 sh $t6, 10($a3)
 addiu $t7, $t7, -1
 bnez $t7, 2b
 addiu $a3, $a3, 12
 lw $ra, 0($sp)
 addiu $sp, $sp, 8
 jr $ra
 nop
.balign 16
phslide:
 .rept 32
 nop
 .endr
 jr $ra
 nop
.set pop
