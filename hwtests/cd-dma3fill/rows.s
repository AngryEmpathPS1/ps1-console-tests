# hwtests/cd-dma3fill rows (the CD session, 2026-12-08): flP stores MADR / BCR / CHCR in the fuzz dma3 op's spacing with the CHCR store at word P
# of its line (line 2 of the slot), then 3-P nops, then line 3 holds a register loop of 150 turns and a Timer 2 read - so the CPU runs INTO the
# next line right behind the store. flJ: the CHCR store at word 1, then a jump to a line of its own (slot 5) holding the same loop - the same
# distance, reached by a jump. a0 = MADR, a1 = CHCR value; returns Timer 2. evN: a stub 4,096 bytes on from the loop's line (same I-cache index),
# so calling it evicts only that line.
.set push
.set noreorder
.set noat
.section .text
.balign 4096
.global fl_base
fl_base:
.macro FLROW name, pad
.global \name
\name:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 .rept \pad
 nop
 .endr
 sw $a0, 0xB0($t9)
 lui $t0, 0
 ori $t0, $t0, 32
 sw $t0, 0xB4($t9)
 nop
 nop
 sw $a1, 0xB8($t9)
 .rept 3-\pad
 nop
 .endr
 addiu $t1, $zero, 150
1: bnez $t1, 1b
 addiu $t1, $t1, -1
 lhu $v0, 0x120($t9)
 jr $ra
 nop
.balign 128
.endm
 FLROW fl0, 0
 FLROW fl1, 1
 FLROW fl2, 2
 FLROW fl3, 3
.global flJ
flJ:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 nop
 sw $a0, 0xB0($t9)
 lui $t0, 0
 ori $t0, $t0, 32
 sw $t0, 0xB4($t9)
 nop
 nop
 sw $a1, 0xB8($t9)
 j fl_jt
 nop
.balign 128
fl_jt:
 addiu $t1, $zero, 150
2: bnez $t1, 2b
 addiu $t1, $t1, -1
 lhu $v0, 0x120($t9)
 jr $ra
 nop
.balign 4096
fl_ev:
.macro EVROW name
 .space 48
.global \name
\name:
 jr $ra
 nop
.balign 128
.endm
 EVROW fe0
 EVROW fe1
 EVROW fe2
 EVROW fe3
 .space 128
.global feJ
feJ:
 jr $ra
 nop
.set pop
