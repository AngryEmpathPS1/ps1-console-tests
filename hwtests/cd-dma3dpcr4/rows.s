# hwtests/cd-dma3dpcr4 rows (the CD session, 2026-12-08): r3's frozen cases rebuilt word for word, one piece changed a row.
# Every row: uint32_t fn(a0 = DMA3 MADR, a1 = DPCR with channel 3 off, a2 = DMA6 OTC MADR, a3 = DMA6 OTC words); returns Timer 2.
# The entry sets t9 = 1F801000h and jumps to the body, which starts a cache line (128-byte aligned), so word N of the body is word N of
# the r3 case: the fuzz dma3 op (dma3Idle poll, MADR / BCR / CHCR stores, 18 words) and the dpcr op (3 words) at their r3 positions.
.set push
.set noreorder
.set noat
.section .text

# the fuzz dma3 op, 18 words (tools/fuzzall.js opDma, as 900011-300 op 2 / 900013-309 op 18): its CHCR store is its last word
.macro DMA3OP
 addiu $t5, $zero, 0x190
1: lw $at, 0xB8($t9)
 addiu $t5, $t5, -1
 srl $at, $at, 24
 andi $at, $at, 1
 beqz $at, 2f
 nop
 bnez $t5, 1b
 nop
 beqz $zero, 3f
 nop
2: addiu $at, $a0, 0
 sw $at, 0xB0($t9)
 lui $at, 0
 ori $at, $at, 32
 sw $at, 0xB4($t9)
 lui $at, 0x1100
 sw $at, 0xB8($t9)
3:
.endm

# the fuzz dpcr op, 3 words (lui / ori / sw DPCR); dp 0: three nops in its place
.macro DPCROP dp
 .if \dp
 or $at, $a1, $zero
 nop
 sw $at, 0xF0($t9)
 .else
 nop
 nop
 nop
 .endif
.endm

# what follows the dpcr op, 35 words (900013-309 op 20's length): f 0 nops; 1 lw CD_DELAY only; 2 lw, the same value stored at word 5 and again
# at word 34 (op 20's CD_DELAY load / change / restore, the SPU / BIOS / EXP1 reads left out: r3 round 2 'cdd'); 3 the same on COM_DELAY (20h);
# 4 on SPU_DELAY (14h); 5 the store at word 5 only (no restore); 6 the value loaded before the dma3 op (t8), no load here, stores at 5 and 34
.macro FOLLOW f
 .if \f == 0
 .rept 35
 nop
 .endr
 .else
 .if \f == 6
 nop
 .else
 .if \f == 3
 lw $t0, 0x20($t9)
 .elseif \f == 4
 lw $t0, 0x14($t9)
 .else
 lw $t0, 0x18($t9)
 .endif
 .endif
 nop
 nop
 nop
 nop
 .if \f == 1
 nop
 .elseif \f == 3
 sw $t0, 0x20($t9)
 .elseif \f == 4
 sw $t0, 0x14($t9)
 .elseif \f == 6
 sw $t8, 0x18($t9)
 .else
 sw $t0, 0x18($t9)
 .endif
 .rept 28
 nop
 .endr
 .if \f == 2
 sw $t0, 0x18($t9)
 .elseif \f == 3
 sw $t0, 0x20($t9)
 .elseif \f == 4
 sw $t0, 0x14($t9)
 .elseif \f == 6
 sw $t8, 0x18($t9)
 .else
 nop
 .endif
 .endif
.endm

# D rows: pad nops, the dma3 op (CHCR store at word P = (pad + 17) & 3), the dpcr op, FOLLOW f, then Timer 2.
.macro DROW name, pad, dp, f
.global \name
\name:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 lw $t8, 0x18($t9)
 j 9f
 nop
.balign 128
9:
 .rept \pad
 nop
 .endr
 DMA3OP
 DPCROP \dp
 FOLLOW \f
 lhu $v0, 0x120($t9)
 jr $ra
 nop
.balign 128
.endm

# O rows: 900011-300 ops 0-3 - a DMA6 OTC start (7 words; st 0: MADR / BCR stored, CHCR not), one ALU word, the dma3 op (CHCR store word 25:
# P1), the dpcr op - then op 4-9's 29 words as nops (r3 round 2 'after') and Timer 2.
.macro OROW name, st
.global \name
\name:
 lui $t9, 0x1F80
 ori $t9, $t9, 0x1000
 j 9f
 nop
.balign 128
9:
 addiu $at, $a2, 0
 sw $at, 0xE0($t9)
 addiu $at, $a3, 0
 sw $at, 0xE4($t9)
 lui $at, 0x1100
 ori $at, $at, 2
 .if \st
 sw $at, 0xE8($t9)
 .else
 nop
 .endif
 sltiu $t4, $a2, 0xC   # 900011-300 op 1 (an ALU word; t4, not its s4: this is C-called)
 DMA3OP
 DPCROP 1
 .rept 29
 nop
 .endr
 lhu $v0, 0x120($t9)
 jr $ra
 nop
.balign 128
.endm

.balign 4096
 OROW ro_start, 1
 OROW ro_nostart, 0
 # P3 (900013-309: pad 2), P0 (pad 3), P1 (pad 0)
 DROW d3f0, 2, 1, 0
 DROW d3f1, 2, 1, 1
 DROW d3f2, 2, 1, 2
 DROW d3f3, 2, 1, 3
 DROW d3f4, 2, 1, 4
 DROW d3f5, 2, 1, 5
 DROW d3f6, 2, 1, 6
 DROW d3n0, 2, 0, 0
 DROW d3n2, 2, 0, 2
 DROW d0f0, 3, 1, 0
 DROW d0f1, 3, 1, 1
 DROW d0f2, 3, 1, 2
 DROW d0f3, 3, 1, 3
 DROW d0f4, 3, 1, 4
 DROW d0f5, 3, 1, 5
 DROW d0f6, 3, 1, 6
 DROW d0n0, 3, 0, 0
 DROW d0n2, 3, 0, 2
 DROW d1f0, 0, 1, 0
 DROW d1f1, 0, 1, 1
 DROW d1f2, 0, 1, 2
 DROW d1f3, 0, 1, 3
 DROW d1f4, 0, 1, 4
 DROW d1f5, 0, 1, 5
 DROW d1f6, 0, 1, 6
 DROW d1n0, 0, 0, 0
 DROW d1n2, 0, 0, 2
.set pop
