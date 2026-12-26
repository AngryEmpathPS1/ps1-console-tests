# timers/tmr-irq - code: one MODE read at the end of a slide of nops, and a loop that counts how often MODE bit 10 reads 0. 2026-12-25, Claude (AI) for AngryEmpathPS1.
        .set noreorder
        .set noat
        .text
        .balign 256

# rd_mode(a0 = sled end - 4 d, a1 = MODE value, a2 = the timer's address): v0 = MODE, v1 = the count right behind it
        .globl rd_mode
rd_mode:
        sh      $a1, 4($a2)
        lhu     $t1, 0($a2)
        nop
        jr      $a0
        nop
        .rept 64
        nop
        .endr
        .globl rd_mode_end
rd_mode_end:
        lhu     $v0, 4($a2)
        lhu     $v1, 0($a2)
        nop
        jr      $ra
        nop

# zeros(a0 = reads, a1 = MODE value, a2 = the timer's address): v0 = reads of MODE with bit 10 = 0, v1 = the count behind the last. MODE is written first, then nothing but the loop runs
        .balign 32
        .globl zeros
zeros:
        sh      $a1, 4($a2)
        move    $v0, $zero
zeros_l:
        lhu     $t1, 4($a2)
        addiu   $a0, $a0, -1
        srl     $t1, $t1, 10
        andi    $t1, $t1, 1
        xori    $t1, $t1, 1
        bnez    $a0, zeros_l
        addu    $v0, $v0, $t1
        lhu     $v1, 0($a2)
        nop
        jr      $ra
        nop

# fire(f, at, mode, base, warm): a warm run (the whole slide, the timer without an interrupt) when warm != 0, then the timed one
        .balign 16
        .globl fire
fire:
        addiu   $sp, $sp, -32
        sw      $ra, 28($sp)
        sw      $s0, 24($sp)
        sw      $s1, 20($sp)
        sw      $s2, 16($sp)
        lw      $t0, 48($sp)
        move    $s0, $a1
        move    $s1, $a2
        beqz    $t0, fire_go
        move    $s2, $a3
        move    $a0, $a1
        jal     rd_mode
        lui     $a1, 0
        lui     $a0, %hi(rd_mode_end)
        addiu   $a0, $a0, %lo(rd_mode_end)
        addiu   $a0, $a0, -256
        lui     $a1, 0
        jal     rd_mode
        move    $a2, $s2
fire_go:
        lhu     $zero, 4($s2)              # clears bits 11 and 12 of what ran before
        move    $a0, $s0
        move    $a1, $s1
        jal     rd_mode
        move    $a2, $s2
        lw      $ra, 28($sp)
        lw      $s0, 24($sp)
        lw      $s1, 20($sp)
        lw      $s2, 16($sp)
        jr      $ra
        addiu   $sp, $sp, 32

        .globl bios_flush                 # A(44h) FlushCache
bios_flush:
        addiu   $t2, $zero, 0xa0
        jr      $t2
        addiu   $t1, $zero, 0x44
