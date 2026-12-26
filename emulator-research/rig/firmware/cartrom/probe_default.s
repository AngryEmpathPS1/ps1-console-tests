# cartrom/probe_default.s - the PROBE SLOT's default probe: an "AEPROBE1" image the cart carries as
# payload PROB and runs at Pre-Boot in mode CIRCLE (cartrom/modes2.inc probe_run). It reads what the BIOS has not yet had a chance to
# change - the three timers, COP0 PRID, the open-bus latch, GPUSTAT - and a second Timer 2 read, as words in its output area.
# Your own: tools/cartbuild.js --probe=<file> (a raw image in this format) replaces it. a0 = the output area, a1 = its size.
        .set    noreorder
        .set    noat
        .section .text, "ax"
probe_hdr:
        .ascii  "AEPROBE1"
        .word   probe_end - probe_hdr               # the image's length
        .word   64                                  # its output area's size
probe_start:                                        # +16: A0100010h
        lui     $t0, 0x1F80
        lhu     $t1, 0x1100($t0)                    # T0
        lhu     $t2, 0x1110($t0)                    # T1
        lhu     $t3, 0x1120($t0)                    # T2
        mfc0    $t4, $15                            # PRID
        lw      $t5, 0x1820($t0)                    # the latch (the MDEC data port, empty)
        lw      $t6, 0x1814($t0)                    # GPUSTAT
        lhu     $t7, 0x1120($t0)                    # T2 again
        nop
        sw      $t1, 0($a0)
        sw      $t2, 4($a0)
        sw      $t3, 8($a0)
        sw      $t4, 12($a0)
        sw      $t5, 16($a0)
        sw      $t6, 20($a0)
        sw      $t7, 24($a0)
        jr      $ra
        li      $v0, 7
probe_end:
