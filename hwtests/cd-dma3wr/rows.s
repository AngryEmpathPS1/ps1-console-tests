# hwtests/cd-dma3wr rows (the CD session, 2026-12-09): io<W|H|B> store MADR / BCR (64 words) / CHCR, then make EIGHT stores of a3 to the address in
# a2 (sw / sh / sb) back to back and read Timer 2. a0 = MADR, a1 = CHCR value, a2 = the address, a3 = the value stored; returns Timer 2. Called warm.
.set push
.set noreorder
.set noat
.section .text
.balign 4096
.macro IOROW name, op
.global \name
\name:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 sw $a0, 0xB0($t9)
 ori $t0, $zero, 64
 sw $t0, 0xB4($t9)
 nop
 nop
 sw $a1, 0xB8($t9)
 .rept 8
 \op $a3, 0($a2)
 .endr
 lhu $v0, 0x120($t9)
 jr $ra
 nop
.balign 64
.endm
 IOROW ioW, sw
 IOROW ioH, sh
 IOROW ioB, sb
.set pop
