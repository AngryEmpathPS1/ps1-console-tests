# hwtests/cd-dma3dpcr3 rows: the fuzz dma3 op's CHCR store at word P (dpP) of its line, then (or; nop; sw DPCR) - the DPCR words on the next line
# for P 1-3; evP is a stub at dpP's next line + 4096, the same I-cache index, so calling it evicts that one line. (the CD session, 2026-12-07)
.set push
.set noreorder
.set noat
.section .text
.balign 4096
.global dp_base
dp_base:
.balign 128
.global dp0
dp0:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 nop
 sw $a0, 0xB0($t9)
 lui $t0, 0
 ori $t0, $t0, 32
 sw $t0, 0xB4($t9)
 lui $t0, 0x1100
 sw $t0, 0xB8($t9)
 or $t1, $a1, $zero
 nop
 sw $t1, 0xF0($t9)
 lhu $v0, 0x120($t9)
 nop
 jr $ra
 nop
.balign 128
.global dp1
dp1:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 nop
 nop
 sw $a0, 0xB0($t9)
 lui $t0, 0
 ori $t0, $t0, 32
 sw $t0, 0xB4($t9)
 lui $t0, 0x1100
 sw $t0, 0xB8($t9)
 or $t1, $a1, $zero
 nop
 sw $t1, 0xF0($t9)
 lhu $v0, 0x120($t9)
 nop
 jr $ra
 nop
.balign 128
.global dp2
dp2:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 nop
 nop
 nop
 sw $a0, 0xB0($t9)
 lui $t0, 0
 ori $t0, $t0, 32
 sw $t0, 0xB4($t9)
 lui $t0, 0x1100
 sw $t0, 0xB8($t9)
 or $t1, $a1, $zero
 nop
 sw $t1, 0xF0($t9)
 lhu $v0, 0x120($t9)
 nop
 jr $ra
 nop
.balign 128
.global dp3
dp3:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 nop
 nop
 nop
 nop
 sw $a0, 0xB0($t9)
 lui $t0, 0
 ori $t0, $t0, 32
 sw $t0, 0xB4($t9)
 lui $t0, 0x1100
 sw $t0, 0xB8($t9)
 or $t1, $a1, $zero
 nop
 sw $t1, 0xF0($t9)
 lhu $v0, 0x120($t9)
 nop
 jr $ra
 nop
.balign 4096
.balign 128
.space 48
.global ev0
ev0:
 jr $ra
 nop
.balign 128
.space 48
.global ev1
ev1:
 jr $ra
 nop
.balign 128
.space 48
.global ev2
ev2:
 jr $ra
 nop
.balign 128
.space 48
.global ev3
ev3:
 jr $ra
 nop
.set pop
