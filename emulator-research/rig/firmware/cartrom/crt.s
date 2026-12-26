# cartrom/crt.s - our cart boot ROM: the expansion-ROM header, the two ways in, and the probes that cannot be C
# (v1 2026-11-16, v2 2026-11-17).
#
# THE HEADER (psx-spx "EXP1 Expansion ROM Header"): the BIOS calls the Pre-Boot entry at 80h when the ID at 84h reads
# "Licensed by Sony Computer Entertainment Inc.", almost at once after reset (on this core's run of the SCPH-1001 BIOS:
# frame 1, cycle 464,167, every memory-control register already the kernel's, sp 801FFED0h).
# The Post-Boot ID at 04h is left blank on purpose: the BIOS calls Post-Boot only when it boots a disc (no call in 900 frames
# without one, the same probe), and the shell-entry break below covers both. So the words at 00h-03h are free (v2): they hold
# a jump to brk_entry, and the debug-vector stub can be three words (lui k0, BF00h; jr k0; nop), which leaves RAM 4Ch - in the
# 16 bytes the BIOS's RAM clear leaves alone - for the power-on / RESET marker (rom.c power_marker).
#
# THE SHELL-ENTRY BREAK (GameShark 2.2's own way, traced on an emulator):
# at Pre-Boot the stub goes to the debug vector 80000040h and COP0 breaks on execution at the shell's entry 80030000h
# (BPC 80030000h, BPCM FFFFFFFFh, DCIC E1800000h). The BIOS's RAM clear leaves 40h-4Fh alone (the stub was still there at
# frame 129, when the break came, with the kernel up and no disc), so brk_entry runs with Sony's kernel initialised.
#
# Everything runs from KSEG1 (BF000000h, uncached): nothing here depends on the instruction cache's state at power-on, and
# reading the I-cache (icache_rd) never disturbs it.

        .set    noreorder
        .set    noat

# ---- the header: 256 bytes at the ROM's start ----
        .section .header, "a"
        j       brk_entry                           # 00h: the debug-vector stub's landing (lui k0, BF00h; jr k0): see above
        nop                                         # 04h: the Post-Boot ID's first word, blank (0): Post-Boot is never called
        .space  0x78                                # 08h-7Fh: no Post-Boot ID, no TTY message
        .word   pre_entry                           # 80h Pre-Boot entry
        .ascii  "Licensed by Sony Computer Entertainment Inc."   # 84h, 2Ch bytes
        .space  0x100 - 0xB0                        # B0h-FFh: zero (psx-spx: "should be zero")

# ---- Pre-Boot: called by the BIOS with ra = its return address and a usable stack ----
# THE EARLY READS come first, into registers, before this code reads RAM at all (busvalue's cart idea 1, 2026-11-17): the open
# bus latch is the last word read from RAM (our emulator "WHAT AN OPEN READ RETURNS", six consoles), and an empty MDEC data read
# returns it (the same, 140/140 on the second SCPH-5501). So L0 is the latch as the BIOS left it, then one read each of EXP1 (this
# cart), the BIOS ROM and RAM, each followed by the latch again: does an EXP1 / BIOS load move it (bv2 said a BIOS-ROM load does not,
# from RAM-run code)? Every fetch here is an EXP1 read too. Then the timers, GPUSTAT, the CD status, k0 / k1: the state at Pre-Boot's
# first instruction, the same instant of every boot on this core (cycle 464,167) - on a console, is it?
        .section .text.entry, "ax"
        .globl  pre_entry
pre_entry:
        lui     $t0, 0x1F80
        lw      $t1, 0x1820($t0)                    # [0] L0: the latch, cold (MDEC data port, its FIFO empty)
        lw      $t2, 0x1074($t0)                    # [1] I_MASK as a word: its upper half is the latch too
        lui     $t9, 0xBF00
        lw      $t3, 0x84($t9)                      # [2] an EXP1 load: "Lice" of this cart's ID
        lw      $t4, 0x1820($t0)                    # [3] the latch after it
        lui     $t8, 0xBFC0
        lw      $t5, 0x100($t8)                     # [4] a BIOS-ROM load (its date word)
        lw      $t6, 0x1820($t0)                    # [5] the latch after it
        lui     $t7, 0xA000
        lw      $v0, 0x80($t7)                      # [6] a RAM load (the exception vector's first word)
        lw      $v1, 0x1820($t0)                    # [7] the latch after it
        lhu     $a0, 0x1100($t0)                    # [8] T0 count
        lhu     $a1, 0x1110($t0)                    # [9] T1 count
        lhu     $a2, 0x1120($t0)                    # [10] T2 count
        lw      $a3, 0x1814($t0)                    # [11] GPUSTAT
        lbu     $t7, 0x1800($t0)                    # [12] the CD's index / status
        addiu   $sp, $sp, -96                       # nothing stored before this: a store's word sits on the bus for two
        sw      $t1, 32($sp)                        # cycles (measured), and none of it may reach the reads above
        sw      $t2, 36($sp)
        sw      $t3, 40($sp)
        sw      $t4, 44($sp)
        sw      $t5, 48($sp)
        sw      $t6, 52($sp)
        sw      $v0, 56($sp)
        sw      $v1, 60($sp)
        sw      $a0, 64($sp)
        sw      $a1, 68($sp)
        sw      $a2, 72($sp)
        sw      $a3, 76($sp)
        sw      $t7, 80($sp)
        sw      $k0, 84($sp)                        # [13] k0: the last exception's EPC, a kernel leftover (memory "NULL jump")
        sw      $k1, 88($sp)                        # [14] k1
        lhu     $t1, 0x1120($t0)                    # [15] T2 again: [10] to here is 13 stores and 16 fetches from the cart
        sw      $ra, 28($sp)
        sw      $t1, 92($sp)
        move    $a0, $ra                            # pre_main(bios_ra, bios_sp, early[16])
        addiu   $a1, $sp, 96
        jal     pre_main                            # cartrom/rom.c: the snapshot, the cold block, then the break armed
        addiu   $a2, $sp, 32
        lw      $ra, 28($sp)
        nop
        jr      $ra
        addiu   $sp, $sp, 96

# ---- the break at the shell's entry: from the 80000040h stub via BF000000h, EPC = 80030000h ----
        .globl  brk_entry
brk_entry:
        mtc0    $zero, $7                           # DCIC off first (GameShark 2.2's handler does the same)
        nop
        addiu   $sp, $sp, -128                      # the interrupted code's registers, all of them (the normal boot needs them)
        sw      $1, 0($sp)
        sw      $2, 4($sp)
        sw      $3, 8($sp)
        sw      $4, 12($sp)
        sw      $5, 16($sp)
        sw      $6, 20($sp)
        sw      $7, 24($sp)
        sw      $8, 28($sp)
        sw      $9, 32($sp)
        sw      $10, 36($sp)
        sw      $11, 40($sp)
        sw      $12, 44($sp)
        sw      $13, 48($sp)
        sw      $14, 52($sp)
        sw      $15, 56($sp)
        sw      $16, 60($sp)
        sw      $17, 64($sp)
        sw      $18, 68($sp)
        sw      $19, 72($sp)
        sw      $20, 76($sp)
        sw      $21, 80($sp)
        sw      $22, 84($sp)
        sw      $23, 88($sp)
        sw      $24, 92($sp)
        sw      $25, 96($sp)
        sw      $28, 100($sp)
        sw      $30, 104($sp)
        sw      $31, 108($sp)
        mfhi    $8
        mflo    $9
        sw      $8, 112($sp)
        sw      $9, 116($sp)
        sw      $27, 120($sp)                       # k1 (k0 is the stub's: BF000000h)
        addiu   $9, $sp, 128
        sw      $9, 124($sp)                        # the shell's sp
        addiu   $sp, $sp, -32                       # brk_main(out, regs): out[0] entry, out[1] sp, out[2] gp, at sp+16
        addiu   $a1, $sp, 32
        jal     brk_main                            # cartrom/rom.c: 0 = boot on as normal, 1 = start the runner
        addiu   $a0, $sp, 16
        bnez    $v0, start_runner
        nop
        addiu   $sp, $sp, 32
        # the normal boot: every register back, then return from the exception to the shell's entry
        lw      $8, 112($sp)
        lw      $9, 116($sp)
        mthi    $8
        mtlo    $9
        lw      $1, 0($sp)
        lw      $2, 4($sp)
        lw      $3, 8($sp)
        lw      $4, 12($sp)
        lw      $5, 16($sp)
        lw      $6, 20($sp)
        lw      $7, 24($sp)
        lw      $8, 28($sp)
        lw      $9, 32($sp)
        lw      $10, 36($sp)
        lw      $11, 40($sp)
        lw      $12, 44($sp)
        lw      $13, 48($sp)
        lw      $14, 52($sp)
        lw      $15, 56($sp)
        lw      $16, 60($sp)
        lw      $17, 64($sp)
        lw      $18, 68($sp)
        lw      $19, 72($sp)
        lw      $20, 76($sp)
        lw      $21, 80($sp)
        lw      $22, 84($sp)
        lw      $23, 88($sp)
        lw      $24, 92($sp)
        lw      $25, 96($sp)
        lw      $28, 100($sp)
        lw      $30, 104($sp)
        lw      $31, 108($sp)
        addiu   $sp, $sp, 128
        mfc0    $k0, $14                            # EPC: 80030000h
        nop
        jr      $k0
        rfe

# the kernel's FlushCache, A(44h): a tail call, so it returns straight to flush_icache's caller (kernel up: shell-entry break only)
        .globl  flush_icache
flush_icache:
        li      $t1, 0x44
        li      $t0, 0xA0
        jr      $t0
        nop

start_runner:                                       # the runner copied in place: return from the exception INTO it
        lw      $8, 16($sp)                         # out[0] entry
        lw      $9, 20($sp)                         # out[1] sp
        lw      $10, 24($sp)                        # out[2] gp
        move    $sp, $9
        move    $gp, $10
        move    $a0, $zero
        move    $a1, $zero
        jr      $8                                  # NOT through EPC: cop0r14 is read-only (psx-spx "EPC ... (R)"; the first
        rfe                                         # build wrote it, the write was dropped, and the return went to the shell)
                                                    # rfe: SR's interrupt stack popped, as at the shell's entry (SR 0)

# ---- uint32_t icache_rd(uint32_t addr, uint32_t cachectl): one word of the instruction cache, read isolated ----
# psx-spx "Cache Control" / SR bit 16: with SR.IsC every load goes to the cache, never memory - so no other load or store may
# come between the two SR writes (this code is fetched from KSEG1, which never touches the cache). cachectl 804h (IS1 + TAG) reads
# a line's valid bits [3:0], its tag compare against addr [4] and leaked code bits [31:5]; 800h (IS1) reads the word itself,
# 0 where its valid bit is clear (our emulator icacheIsolatedRead: on simias's icache test on psx-spx live 934ccc1).
# The BIOS's cache control is put back before returning.
        .globl  icache_rd
icache_rd:
        lui     $t0, 0xFFFE
        lw      $t1, 0x130($t0)
        mfc0    $t2, $12
        sw      $a1, 0x130($t0)
        lui     $t3, 0x0001
        or      $t3, $t2, $t3
        mtc0    $t3, $12
        nop
        nop
        lw      $v0, 0($a0)
        nop
        mtc0    $t2, $12
        nop
        nop
        sw      $t1, 0x130($t0)
        jr      $ra
        nop

# ---- void gte_read(uint32_t out[64]): the GTE's 32 data and 32 control registers, nothing written to them ----
# COP2 is enabled (SR bit 30) only around the reads. mfc2 / cfc2 have a load delay: a nop after each.
        .globl  gte_read
gte_read:
        mfc0    $t0, $12
        lui     $t1, 0x4000
        or      $t1, $t0, $t1
        mtc0    $t1, $12
        nop
        nop
        .irp    r, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        mfc2    $t2, $\r
        nop
        sw      $t2, (\r*4)($a0)
        .endr
        .irp    r, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        cfc2    $t2, $\r
        nop
        sw      $t2, (128+\r*4)($a0)
        .endr
        mtc0    $t0, $12
        nop
        jr      $ra
        nop

# ---- uint32_t t2_bracket(uint32_t kind): Timer 2's count across one short body, run from the cart (busvalue's cart idea 3) ----
# kind 0 nothing, 1 sixteen nops (sixteen EXP1 fetches), 2 an EXP1 load, 3 a BIOS-ROM load, 4 a RAM load, 5 a scratchpad load,
# 6 an I/O load (I_MASK). The body minus kind 0 is what it costs from code that lives in the chip: does a fetch pay a load's wait?
        .globl  t2_bracket
t2_bracket:
        lui     $t0, 0x1F80
        lui     $t9, 0xBF00
        lui     $t8, 0xBFC0
        lui     $t7, 0xA000
        lui     $t6, 0x1F80
        beqz    $a0, 10f
        addiu   $a0, $a0, -1
        beqz    $a0, 11f
        addiu   $a0, $a0, -1
        beqz    $a0, 12f
        addiu   $a0, $a0, -1
        beqz    $a0, 13f
        addiu   $a0, $a0, -1
        beqz    $a0, 14f
        addiu   $a0, $a0, -1
        beqz    $a0, 15f
        nop
        b       16f
        nop
10:     lhu     $t4, 0x1120($t0)
        lhu     $t5, 0x1120($t0)
        b       19f
        nop
11:     lhu     $t4, 0x1120($t0)
        .rept   16
        nop
        .endr
        lhu     $t5, 0x1120($t0)
        b       19f
        nop
12:     lhu     $t4, 0x1120($t0)
        lw      $t1, 0x84($t9)
        lhu     $t5, 0x1120($t0)
        b       19f
        nop
13:     lhu     $t4, 0x1120($t0)
        lw      $t1, 0x100($t8)
        lhu     $t5, 0x1120($t0)
        b       19f
        nop
14:     lhu     $t4, 0x1120($t0)
        lw      $t1, 0x80($t7)
        lhu     $t5, 0x1120($t0)
        b       19f
        nop
15:     lhu     $t4, 0x1120($t0)
        lw      $t1, 0($t6)
        lhu     $t5, 0x1120($t0)
        b       19f
        nop
16:     lhu     $t4, 0x1120($t0)
        lw      $t1, 0x1074($t0)
        lhu     $t5, 0x1120($t0)
        nop                                         # lhu's load delay (the other bodies have their b's slot)
19:     subu    $v0, $t5, $t4
        jr      $ra
        andi    $v0, $v0, 0xFFFF

# ---- void refresh_probe(uint16_t sum[256], uint8_t cnt[256], uint32_t n, volatile uint32_t *ramword) ----
# The DRAM refresh against Timer 2 from cart-run code (the runner's runner_probe needs cached code and a nop-a-cycle slide; this
# cannot do that from an 8-bit bus). One uncached RAM load between two Timer 2 reads, n times; each pass's time kept per Timer 2
# phase (low byte): their sum in sum[] and how often each phase came in cnt[] - a mean per phase (the coverage too: a phase never
# met says so). Where the refresh is on the bus the load waits up to five cycles more (runner's "THE DRAM REFRESH, FOUND",
# TUTO3.PAD: every 256 cycles, free-running since power-on). The wait after each pass (0-13 more) walks the phase.
# ON THIS CORE IT DOES NOT SHOW THE REFRESH (2026-11-17, scph1001): a pass is 58 or 64 counts, and which one follows the loop's
# layout, not the phase - three layouts gave 64 at 248 of 251 phases met (each phase's largest), 156 of 161, 216 of 220 (means),
# scattered, never a window. Kept as raw data beside the console's: if a console's means show a window here, this core's
# EXP1-fetch / refresh overlap is what differs. The runner's 'F' (cached code) stays the refresh's instrument.
        .globl  refresh_probe
refresh_probe:
        lui     $t0, 0x1F80
1:      lhu     $t4, 0x1120($t0)
        lw      $t5, 0($a3)
        lhu     $t6, 0x1120($t0)
        nop
        subu    $t6, $t6, $t4
        andi    $t6, $t6, 0xFFFF
        andi    $t4, $t4, 0xFF
        sll     $t7, $t4, 1
        addu    $t7, $a0, $t7
        lhu     $t8, 0($t7)
        nop
        addu    $t8, $t8, $t6
        sh      $t8, 0($t7)
        addu    $t7, $a1, $t4
        lbu     $t8, 0($t7)
        nop
        sltiu   $t9, $t8, 255
        addu    $t8, $t8, $t9
        sb      $t8, 0($t7)
        andi    $t9, $a2, 13                        # 0-13 more passes of a two-instruction wait: the phase's walk gets
4:      bnez    $t9, 4b                             # eight different steps (with one step it came back to the same
        addiu   $t9, $t9, -1                        # phases: 231 of 256 met in 4,096 passes, most once)
        addiu   $a2, $a2, -1
        bnez    $a2, 1b
        nop
        jr      $ra
        nop

# ---- void words_hash(const volatile uint32_t *src, uint32_t words, uint32_t out[2]): a Fletcher-style pair over a region ----
# a += w; b += a, eight words a pass (the BIOS ROM's 512 KB in ~0.4 s from the cart). tools/cartsnap.js computes the same over a
# BIOS file to name it. src is read in place (words a multiple of 8).
        .globl  words_hash
words_hash:
        move    $t0, $zero
        move    $t1, $zero
1:      .rept   8
        lw      $t2, 0($a0)
        addiu   $a0, $a0, 4
        addu    $t0, $t0, $t2
        addu    $t1, $t1, $t0
        .endr
        addiu   $a1, $a1, -8
        bgtz    $a1, 1b
        nop
        sw      $t0, 0($a2)
        jr      $ra
        sw      $t1, 4($a2)

# ---- void gpuread_hash(uint32_t words, uint32_t out[2]): the same pair over `words` reads of GPUREAD (a VRAM row's halfwords) ----
        .globl  gpuread_hash
gpuread_hash:
        lui     $t3, 0x1F80
        move    $t0, $zero
        move    $t1, $zero
1:      .rept   8
        lw      $t2, 0x1810($t3)
        nop
        addu    $t0, $t0, $t2
        addu    $t1, $t1, $t0
        .endr
        addiu   $a0, $a0, -8
        bgtz    $a0, 1b
        nop
        sw      $t0, 0($a1)
        jr      $ra
        sw      $t1, 4($a1)

# ==== v4 (2026-11-17): the payload harness's helpers (rom.c pl_run): a PS-X EXE from the cart run in RAM under hooks ====
# setjmp / longjmp / call: the runner's own (hwtests/runner/main.cpp), kept by name. The state block is at A017F000h (PLS), so
# pl_call can find its jump buffer again after the program returns with nothing but the address in a register.
        .globl  pl_setjmp
pl_setjmp:
        sw      $s0, 0($a0)
        sw      $s1, 4($a0)
        sw      $s2, 8($a0)
        sw      $s3, 12($a0)
        sw      $s4, 16($a0)
        sw      $s5, 20($a0)
        sw      $s6, 24($a0)
        sw      $s7, 28($a0)
        sw      $fp, 32($a0)
        sw      $sp, 36($a0)
        sw      $gp, 40($a0)
        sw      $ra, 44($a0)
        jr      $ra
        move    $v0, $zero
        .globl  pl_longjmp
pl_longjmp:
        lw      $ra, 44($a0)                        # ra first: a load's register is not there for the very next opcode
        lw      $s0, 0($a0)
        lw      $s1, 4($a0)
        lw      $s2, 8($a0)
        lw      $s3, 12($a0)
        lw      $s4, 16($a0)
        lw      $s5, 20($a0)
        lw      $s6, 24($a0)
        lw      $s7, 28($a0)
        lw      $fp, 32($a0)
        lw      $sp, 36($a0)
        lw      $gp, 40($a0)
        jr      $ra
        move    $v0, $a1
        .globl  pl_call
pl_call:                                            # pl_call(pc, sp, gp): the program, on its own stack; main returning = end 2
        move    $sp, $a1
        move    $gp, $a2
        jalr    $a0
        nop
        lui     $a0, 0xA017
        ori     $a0, $a0, 0xF000
        j       pl_longjmp
        li      $a1, 2

# kernel B(57h) GetB0Table: the table's address in v0 (kernel up only)
        .globl  pl_b0table
pl_b0table:
        li      $t1, 0x57
        li      $t0, 0xB0
        jr      $t0
        nop

# ---- void pl_flush(void): the I-cache invalidated without the kernel (the pre-kernel harness has no A(44h)) ----
# The kernel's own way (psx-spx "Cache Control"): isolate the cache, TAG test mode (cache control 804h), write zero to word 0 of
# each of the 256 lines - tag and valid bits cleared - then the cache control and SR as they were. Run from KSEG1 like icache_rd.
        .globl  pl_flush
pl_flush:
        lui     $t0, 0xFFFE
        lw      $t1, 0x130($t0)
        mfc0    $t2, $12
        li      $t3, 0x804
        sw      $t3, 0x130($t0)
        lui     $t4, 0x0001
        or      $t4, $t2, $t4
        mtc0    $t4, $12
        nop
        nop
        lui     $t5, 0x8000
        li      $t6, 256
1:      sw      $zero, 0($t5)
        addiu   $t6, $t6, -1
        bnez    $t6, 1b
        addiu   $t5, $t5, 16
        mtc0    $t2, $12
        nop
        nop
        sw      $t1, 0x130($t0)
        jr      $ra
        nop

# ---- void gte_write(const uint32_t v[64]): the warm-reset test's patterns into some of the GTE's registers (v[r] data r, v[32 + r] control r) ----
# VXY0..VZ2 (0-5), IR0-IR3 (8-11); TRX..TRZ (5-7), RBK..BBK (13-15), RFC..BFC (21-23), OFX, OFY (24, 25), H (26), DQA, DQB (27, 28),
# ZSF3, ZSF4 (29, 30). cartrom/rom.c warm_plant; gte_read reads them back.
        .globl  gte_write
gte_write:
        mfc0    $t0, $12
        lui     $t1, 0x4000
        or      $t1, $t0, $t1
        mtc0    $t1, $12
        nop
        nop
        .irp    r, 0,1,2,3,4,5,8,9,10,11
        lw      $t2, (\r*4)($a0)
        nop
        mtc2    $t2, $\r
        .endr
        .irp    r, 5,6,7,13,14,15,21,22,23,24,25,26,27,28,29,30
        lw      $t2, (128+\r*4)($a0)
        nop
        ctc2    $t2, $\r
        .endr
        mtc0    $t0, $12
        nop
        jr      $ra
        nop

# ---- k902_a0: the pre-kernel A(xxh) handler for the fuzzer's batch 902 (cart ROM v4 PRE-KERNEL mode; rom.c / modes2.inc k902_*) ----
# The exe (a batch of random tests, not in this package) calls the kernel as `j A0h` / `jr t2` with t1 = the function and ra the caller's
# return; there is no kernel yet, so RAM A0h holds a stub that jumps here. It uses two calls (its own
# spec): A(44h) FlushCache - our own isolate-and-clear, returning at once through ra - and A(3Fh) printf, which
# k902_printf catches (the result lines, and "Done." which ends the run). Anything else returns doing nothing.
        .globl  k902_a0
k902_a0:
        li      $t2, 0x44
        beq     $t1, $t2, 1f
        nop
        li      $t2, 0x3F
        beq     $t1, $t2, 2f
        nop
        jr      $ra
        nop
1:      j       pl_flush                            # a tail call: pl_flush returns through ra
        nop
2:      move    $t3, $sp                            # printf(fmt, a1, a2, a3), the caller's sp for the arguments past the fourth
        addiu   $sp, $sp, -32
        sw      $ra, 28($sp)
        sw      $t3, 16($sp)
        jal     k902_printf
        nop
        lw      $ra, 28($sp)
        nop
        addiu   $sp, $sp, 32
        jr      $ra
        move    $v0, $zero
