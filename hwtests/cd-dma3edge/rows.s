# hwtests/cd-dma3edge rows (the CD session, 2026-12-11): edP stores MADR / BCR / CHCR in the fuzz dma3 op's spacing, then a register loop
# of a2 turns (2 cycles a turn warm), then the probe's cache line: P nops (P 0 / 1: the odd cycle, inside the same line), ONE read of
# CHCR3 (the probe) and a Timer 2 read right behind it. a0 = MADR, a1 = CHCR value, a2 = turns, a3 = out: out[0] = the probe's value,
# out[1] = Timer 2 after it. ed0 and ed1 sit 4,096 bytes apart (the same I-cache lines, so the host's code meets both alike); the probe
# line is byte 48 of each. ev0: a stub at byte 48 of a third 4 KB block - calling it evicts only that line (E rows: the probe's fetch
# fills first).
.set push
.set noreorder
.set noat
.section .text
.macro EDROW name, pad
.balign 4096
.global \name
\name:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 sw $a0, 0xB0($t9)
 lui $t0, 0
 ori $t0, $t0, 32
 sw $t0, 0xB4($t9)
 nop
 nop
 sw $a1, 0xB8($t9)
 or $t1, $a2, $zero
1: bnez $t1, 1b
 addiu $t1, $t1, -1
 .rept \pad
 nop
 .endr
 lw $v1, 0xB8($t9)
 lhu $v0, 0x120($t9)
 sw $v1, 0($a3)
 jr $ra
 sw $v0, 4($a3)
.endm
 EDROW ed0, 0
 EDROW ed1, 1
.balign 4096
 .space 48
.global ev0
ev0:
 jr $ra
 nop
.set pop
