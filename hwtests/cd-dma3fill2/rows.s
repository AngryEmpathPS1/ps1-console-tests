# hwtests/cd-dma3fill2 rows (the CD session, 2026-12-09): fs stores MADR / BCR (64 words) / CHCR with the CHCR store at the last word of its
# line, then runs SIX lines of straight nops (the first is the line land_fillfirst lets go first; the other five are fetched while the transfer
# runs, cold in the C rows) and reads Timer 2. a0 = MADR, a1 = CHCR value; returns Timer 2.
.set push
.set noreorder
.set noat
.section .text
.balign 4096
.global fs_base
fs_base:
 nop
 nop
 nop
 nop
.global fs
fs:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 sw $a0, 0xB0($t9)
 ori $t0, $zero, 64
 sw $t0, 0xB4($t9)
 nop
 nop
 sw $a1, 0xB8($t9)
 .rept 24
 nop
 .endr
 lhu $v0, 0x120($t9)
 jr $ra
 nop
.set pop
