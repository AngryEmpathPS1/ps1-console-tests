# cpu/irq-race3 - code (irq-race's, with a wait in fire(), a look right behind the store, and more entries kept). Every timed piece is hand-written, one event a call: Timer 2 is started by its MODE store, a slide of 0..64 nops follows, then ONE store or read, and I_STAT is read long after.
# 2026-12-25, Claude (AI) for AngryEmpathPS1.
        .set noreorder
        .set noat
        .text
        .balign 256
        .globl asm_begin
asm_begin:

        .macro  SLED name
\name\()_sled:
        .rept 64
        nop
        .endr
        .globl \name\()_end
\name\()_end:
        .endm
        .macro  LATER                      # ~150 cycles: the event is over whatever d was
        addiu   $t2, $zero, 72
9:      bnez    $t2, 9b
        addiu   $t2, $t2, -1
        .endm

# race_st(a0 = sled end - 4 d, a1 = value, a2 = Timer 2 MODE, a3 = address): v0 = Timer 2 right behind the store, v1 = I_STAT later
        .balign 256
        .globl race_st
race_st:
        lui     $t0, 0x1f80
        sh      $a2, 0x1124($t0)
        lhu     $t1, 0x1120($t0)
        nop
        jr      $a0
        nop
        SLED    race_st
        sw      $a1, 0($a3)
        lhu     $v0, 0x1120($t0)
        LATER
        lw      $v1, 0x1070($t0)
        jr      $ra
        nop

# race_rg(a0 = sled end - 4 d, a1 = COUNT, a2 = Timer 2 MODE, a3 = address): v1 = that register at the end of the slide, v0 = Timer 2 behind it
        .balign 256
        .globl race_rg
race_rg:
        lui     $t0, 0x1f80
        sh      $a2, 0x1124($t0)
        sh      $a1, 0x1120($t0)
        lhu     $t1, 0x1120($t0)
        nop
        jr      $a0
        nop
        SLED    race_rg
        lhu     $v1, 0($a3)
        lhu     $v0, 0x1120($t0)
        LATER
        jr      $ra
        nop

# poll(a0 = the timer's address, a1 = I_STAT bit, a2 = MODE bits, a3 = turns): until either shows. v0 = I_STAT's bit | MODE << 16 as first seen, v1 = the count behind them
        .balign 32
        .globl poll
poll:
        lui     $t0, 0x1f80
poll_l:
        lw      $t1, 0x1070($t0)
        lhu     $t2, 4($a0)
        lhu     $v1, 0($a0)
        and     $t1, $t1, $a1
        and     $t2, $t2, $a2
        or      $t3, $t1, $t2
        bnez    $t3, poll_x
        addiu   $a3, $a3, -1
        bnez    $a3, poll_l
        nop
poll_x:
        sll     $t2, $t2, 16
        jr      $ra
        or      $v0, $t1, $t2

# storm_int(a0 = value, a1 = turns): interrupts on, nothing but stores of a0 to I_STAT, 8 no-ops apart, until the handler has run once
        .balign 32
        .globl storm_int
storm_int:
        mfc0    $t3, $12
        lui     $t0, 0x1f80
        lui     $t5, %hi(irq_rec)
        ori     $t4, $t3, 0x401
        mtc0    $t4, $12
        nop
        nop
storm_l:
        sw      $a0, 0x1070($t0)
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        addiu   $a1, $a1, -1
        lw      $t4, %lo(irq_rec)($t5)
        beqz    $a1, storm_x
        nop
        beqz    $t4, storm_l
        nop
storm_x:
        mtc0    $t3, $12
        nop
        nop
        jr      $ra
        nop

# race_int: race_st with the CPU's interrupts on from before the MODE store to the end
        .balign 256
        .globl race_int
race_int:
        mfc0    $t3, $12
        lui     $t0, 0x1f80
        ori     $t4, $t3, 0x401
        mtc0    $t4, $12
        nop
        nop
        sh      $a2, 0x1124($t0)
        lhu     $t1, 0x1120($t0)
        nop
        jr      $a0
        nop
        SLED    race_int
        sw      $a1, 0($a3)
        lhu     $v0, 0x1120($t0)
        LATER
        lw      $v1, 0x1070($t0)
        mtc0    $t3, $12
        nop
        nop
        jr      $ra
        nop

# same_int(a0 = Timer 0 MODE, -, a2 = Timer 2 MODE): both started back to back, interrupts on, then ~300 cycles of nops
        .balign 256
        .globl same_int
same_int:
        mfc0    $t3, $12
        lui     $t0, 0x1f80
        ori     $t4, $t3, 0x401
        mtc0    $t4, $12
        nop
        nop
        sh      $a0, 0x1104($t0)
        sh      $a2, 0x1124($t0)
        lhu     $t1, 0x1120($t0)
        .globl same_int_run
same_int_run:
        .rept 160
        nop
        .endr
        LATER
        lw      $v1, 0x1070($t0)
        mtc0    $t3, $12
        nop
        nop
        jr      $ra
        move    $v0, $t1

# race_st2: race_st, but I_STAT is read a few cycles behind the store: did the store itself raise it?
        .balign 256
        .globl race_st2
race_st2:
        lui     $t0, 0x1f80
        sh      $a2, 0x1124($t0)
        lhu     $t1, 0x1120($t0)
        nop
        jr      $a0
        nop
        SLED    race_st2
        sw      $a1, 0($a3)
        lhu     $v0, 0x1120($t0)
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        lw      $v1, 0x1070($t0)
        nop
        jr      $ra
        nop

# The handler: irq_rec[0] = entries, then for each {I_STAT at entry, Timer 2 behind it, Cause, EPC}. It acknowledges the LOWEST bit that is set and unmasked, alone. Uses t6-t9.
        .balign 64
        .globl irq_handler
irq_handler:
        lui     $k1, 0x1f80
        lw      $t6, 0x1070($k1)
        lhu     $t7, 0x1120($k1)
        lui     $t8, %hi(irq_rec)
        addiu   $t8, $t8, %lo(irq_rec)
        lw      $t9, 0($t8)
        nop
        addiu   $k0, $t9, 1
        sw      $k0, 0($t8)
        slti    $k0, $t9, 30
        beqz    $k0, irq_stop
        sll     $t9, $t9, 4
        addu    $t8, $t8, $t9
        sw      $t6, 16($t8)
        sw      $t7, 20($t8)
        mfc0    $k0, $13
        nop
        sw      $k0, 24($t8)
        mfc0    $k0, $14
        nop
        sw      $k0, 28($t8)
        lw      $t9, 0x1074($k1)
        nop
        and     $t6, $t6, $t9
        subu    $t9, $zero, $t6
        and     $t6, $t6, $t9
        nor     $t6, $t6, $zero
        sw      $t6, 0x1070($k1)
        b       irq_ret
        lw      $zero, 0x1074($k1)        # waits the store out before RFE turns interrupts back on
irq_stop:
        sw      $zero, 0x1074($k1)        # too many: mask everything
        lw      $zero, 0x1074($k1)
irq_ret:
        mfc0    $k0, $14
        nop
        jr      $k0
        rfe

# fire(a0 -> {f, at, v, mode, addr, target, warm at, warm mode, warm times}): the warm runs and the timed one with nothing between them but this code. All of this file is under 4 KB and in one
# piece, so no two parts of it share a cache line and the C code runs only before: what was warmed is still there. Returns what f does.
        .balign 16
        .globl fire
fire:
        addiu   $sp, $sp, -40
        sw      $ra, 36($sp)
        sw      $s0, 32($sp)
        sw      $s1, 28($sp)
        move    $s0, $a0
        lw      $s1, 32($s0)
        nop
        beqz    $s1, fire_go
        nop
fire_warm:
        lw      $t0, 0($s0)
        lw      $a0, 24($s0)
        addiu   $a1, $zero, -1
        lw      $a2, 28($s0)
        lui     $a3, 0x1f80
        jalr    $t0
        ori     $a3, $a3, 0x1070
        addiu   $s1, $s1, -1
        bnez    $s1, fire_warm
        nop
fire_go:
        lui     $t0, 0x1f80
        sh      $zero, 0x1104($t0)
        sh      $zero, 0x1124($t0)
        lw      $t1, 20($s0)
        lui     $t2, %hi(irq_rec)
        sh      $t1, 0x1128($t0)
        lw      $t4, 36($s0)               # keep the entries of the warm runs?
        nop
        bnez    $t4, 7f
        nop
        sw      $zero, %lo(irq_rec)($t2)
7:
        lw      $t3, 0($s0)
        lw      $a0, 4($s0)
        lw      $a1, 8($s0)
        lw      $a2, 12($s0)
        lw      $a3, 16($s0)
        lhu     $zero, 0x1128($t0)
        addiu   $t2, $zero, 200            # the count is far past any target before the timed run writes MODE: an interrupt enabled while the count IS the target comes at once
8:      bnez    $t2, 8b
        addiu   $t2, $t2, -1
        lui     $t0, 0x1f80
        lhu     $zero, 0x1124($t0)         # clears bits 11 and 12 of what ran before
        jalr    $t3
        nop
        lw      $ra, 36($sp)
        lw      $s0, 32($sp)
        lw      $s1, 28($sp)
        jr      $ra
        addiu   $sp, $sp, 40

        .globl bios_flush                 # A(44h) FlushCache
bios_flush:
        addiu   $t2, $zero, 0xa0
        jr      $t2
        addiu   $t1, $zero, 0x44

        .globl asm_end
asm_end:

        .bss
        .balign 16
        .globl irq_rec
irq_rec: .space 512
