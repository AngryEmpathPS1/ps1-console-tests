# gpu/vbl-irq-edge - code: one loop, watch(), that reads a register and Timer 0 behind it until the register's masked bits change. 2026-12-25, Claude (AI) for AngryEmpathPS1.
        .set noreorder
        .set noat
        .text
        .balign 64
# watch(a0 = address, a1 = mask, a2 = turns): v0 = Timer 0 behind the last read that was as at the start, v1 = behind the first that was not (FFFFh: it never changed)
        .globl watch
watch:
        lui     $t0, 0x1f80
        lw      $t2, 0($a0)
        lhu     $v1, 0x1100($t0)
        and     $t2, $t2, $a1
watch_l:
        move    $v0, $v1
        lw      $t1, 0($a0)
        lhu     $v1, 0x1100($t0)
        and     $t1, $t1, $a1
        bne     $t1, $t2, watch_x
        addiu   $a2, $a2, -1
        bgtz    $a2, watch_l
        nop
        ori     $v1, $zero, 0xffff
watch_x:
        jr      $ra
        nop
