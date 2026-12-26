# The consoles: models, start and memory control

Which PlayStation has which parts, what the registers hold when a program starts, and how the memory control registers at 1F801000h to 1F801020h behave. It also has one table of everything in all chapters that differs between consoles. Everything here was measured on real consoles with test programs.

Much that belongs to this subject stands in other chapters, and isn't repeated here:

- **How long a read from a slow region takes** by its Delay/Size register, and what the next read waits: [the CPU chapter](cpu.md), finding 59, for the CD and the SPU also 30.
- **Windows and mirrors:** the BIOS ROM's is finding 38 there, the expansion regions' 60 (with what an empty port reads), RAM's eight maps 61.
- **Bus errors:** findings 36 and 37 there. **Open bus** in the upper half of 16-bit registers: 32.
- **Two of our consoles have no picture timing in PAL mode,** the SCPH-5000 and one of two SCPH-1001: [the timing chapter](time.md), finding 7. So it doesn't go with the model.
- **What the drive's controller does** with its date and version: [the CD chapter](cd.md), finding 1.

Each finding names its tests (`hwtests/<name>`) and its logs (`consoles/<model>/<session>/<name>-...txt`). Four names are records that our rig makes around the tests, not tests: `memctrl` (the memory control registers as our runner found them when it started, finding Y3), and `fields`, `cartcap` and `frames-decoded` (what our cartridge's code read while the console started). The findings of the first page of 2026-11-19 that treated this ("Memory control, BIOS ROM and expansion regions" and "Boot state and model differences") had no numbers. A line that starts with "Corrected" says what was wrong there. A line "Left out" names public logs of the same test that a finding does not use, and why.

`system.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `node check.js system` opens the logs again and checks every number. `system/textrules.js` holds the rules of findings Y5 and Y6, programmed again from this page's sentences, to see whether they are enough.

**Who checked what.** An AI wrote this chapter from the logs and the tests' sources. Then an AI that had never seen this work read all twelve findings and the table against the logs. **It found a real fault in 9 of the 12, mostly in who had written a value: the BIOS, or our own programs.** The writer checked each point in the logs and in the source of our runner before changing the text; the findings say what changed. The same reader then read the corrected text and drew ten more rows of the table. It let nine findings stand and named small faults in Y9, Y10, Y11 and three rows of the table. **Those last changes nobody has read, and no human has read the page against the logs.** `check.js` checks every number by machine, but it can't judge a sentence.

## What an emulator should do

1. **Don't pick the parts by the model number.** Let the CPU's revision, the GPU, the sound chip and the drive be set one by one. We have two SCPH-1001 with different GPUs. (Y1, Y2)
2. **Answer the GPU's version question by the GPU chosen:** 2 on a new one, GPUREAD unchanged on an old one. (Y2)
3. **Load the BIOS's values into the memory control registers** if you start a program without the BIOS: finding Y3 lists them. RAM_SIZE is 0B80h with the first BIOS versions and 0B88h with the later ones. (Y3)
4. **Let the register keep what a program writes.** The BIOS and the loaders we used don't put CD_DELAY and COM_DELAY back when the next program starts. A program can find 00020943h and 0000132Ch there. (Y3, Y4)
5. **Hold an access to the delay registers back** as long as a read of another slow region would wait, if a slow region was read just before: until COM2 - 2 cycles after that read's end, if the region's bit 10 is set. The CPU runs on while a store waits. (Y5)
6. **Make the recovery time a property of the region,** not of the bus. Other reads run inside it. (Y6)
7. **Give stores to Expansion 1 a time:** about 18 cycles a byte, 35 a halfword and 69 a word, taken from the queue one after the other. (Y7)
8. **Start the timers with the console, on the system clock,** target 0. (Y10)
9. **Start with DPCR 07654321h and DICR 0,** and with the DMA address and count registers full of ones if you want a cold start. (Y10)
10. **Don't expect one fixed state at power-on.** After a short time without power the chips still hold what the last program left. (Y11)
11. **Vary where the GPU stands in its line by some 500 cycles between two starts,** not the CPU's first cycles. (Y12)

## Contents

- **What an emulator should do**
- **Conventions**
- **Which console is which**
  - Y1: What a console says about itself
  - Y2: The model number doesn't tell you the GPU
- **Which console does what**
- **Memory control**
  - Y3: What the BIOS leaves in the memory control registers
  - Y4: One SCPH-7502 changed its CD and COM_DELAY values from one start to another
  - Y5: An access to a delay register waits out the floating time of the read before it
  - Y6: The recovery time binds the next read of the same region, and other reads run inside it
  - Y7: Stores to Expansion 1 leave the queue one every 18 cycles
  - Y8: On one SCPH-7502, one or two byte stores to Expansion 2 cost no more than no-ops
- **At the start**
  - Y9: What a program finds in the other registers when our runner starts it
  - Y10: What the registers hold before the shell starts, when the BIOS has set up little more than memory control
  - Y11: Registers and chip memory outlive a short time without power
  - Y12: The first 10,000 cycles after power-on repeat exactly; the picture's start moves by about a quarter of a line
- **Open**
- **What cost us the most time**
- **Against other emulators**

## Conventions

- **Units:** SCPH-1000, 1001, 5000, 5501, 7001, 7501, 7502 (PAL), 9001 and 101. "#2" is a second unit of a model, "#3" a third. The first unit has no number. **"All" means the units in the evidence line,** never all consoles there are.
- **COM_DELAY** is 1F801020h; COM0 is its bits 0 to 3, COM2 bits 8 to 11. **CD_DELAY** is 1F801018h, **SPU_DELAY** 1F801014h, both Delay/Size registers. **Slow region** is one that has such a register.
- **Cycles** are CPU cycles, read with Timer 2 on the system clock.
- **Warm** code is in the instruction cache.
- **Old and new GPU** are as in [the graphics chapter](gpu.md), finding 1.
- **The shell** is the BIOS's own program with the logo and the menu. **The runner** is our program that receives a test over the serial port and starts it. "At a test's start" is after the BIOS, the shell or a cartridge's code, and the loader have run. **The runner also cleans up.** When it starts it copies the memory control registers, RAM_SIZE, the cache control, I_MASK, SPUCNT, the transfer control 1F801DACh, the modes and targets of Timer 0 and 1 and the kernel's 64 KB. Before each test it writes that copy back, resets the GPU and the MDEC, clears the sound RAM by DMA4 and sets Timer 2's mode to 0. Its source is `hwtests/runner`. Logs before 2026-10-08 were made without it.
- **Nocash's text** is his psx-spx as it came with no$psx 2.3. **The dev text** is the version kept by the psx-spx project on GitHub, branch `master`, looked at on 2026-12-25 (commit 241ba57b).
- "Sure" gives the number of units and logs. An evidence line lists logs as `model ×count`. Many logs of one console print the same; they are then one measurement repeated, not many.

## Which console is which

### Y1. What a console says about itself

**Two consoles with the same BIOS text, the same drive date and the same model number can still differ (finding Y2). What `machine-id` prints on twelve units:**

| Unit | BIOS text | BIOS CRC32 | PRID | RAM_SIZE | Drive's date and version | Region |
|---|---|---|---|---|---|---|
| 1000 | none | 3B601FC8 | 0 | 0B80h | 94/09/19 C0 | no answer |
| 1001, 1001 #2 | 2.1 07/17/95 A | AFF00F2F | 1 | 0B80h | 95/07/24 C1 | for U/C |
| 5000 | 2.2 12/04/95 J | 24FC7E17 | 2 | 0B88h | 95/07/24 C1 | for Japan |
| 5501, 5501 #2 | 3.0 11/18/96 A | 8D8CB7E4 | 2 | 0B88h | 97/01/10 C2 | for U/C |
| 7001 | 4.1 12/16/97 A | 502224B6 | 2 | 0B88h | 97/08/14 C2 | for U/C |
| 7501 | 4.1 12/16/97 A | 502224B6 | 2 | 0B88h | 98/06/10 C3 | for U/C |
| 7502 | 4.1 12/16/97 E | 318178BF | 2 | 0B88h | 98/06/10 C3 | for Europe |
| 9001, 9001 #2 | 4.1 12/16/97 A | 502224B6 | 2 | 0B88h | 99/02/01 C3 | for U/C |
| 101 | 4.5 05/25/00 A | 171BDCEC | 2 | 0B88h | a1/03/06 C3 | for U/C |

- **RAM_SIZE doesn't go with the GPU:** both SCPH-1001 have 0B80h, though one has the new GPU. The BIOS writes it, so it goes with its version. In our units it goes with PRID just as well. Only the lower half of the register is real. The upper half goes with the build of the test: 2484h in six early logs, 8001h in all later ones, on the same consoles. [The CPU chapter](cpu.md), finding 32, says why it can be anything.
- **The drive names its chips from version C1 on** (test command 19h with 23h, 24h and 25h). The oldest that answer name three chips (CXD1782BR, CXD2510Q, CXD1199BQ), the SCPH-5501 two (CXD2545Q twice, CXD1815Q). From the SCPH-7001 on it's one name three times: CXD1817Q there, CXD2940Q on the 7501, 7502 and 9001, CXD2941R on the 101. The SCPH-1000's drive refuses these questions and the one for the region.
- **PRID** can be read by any program (`mfc0` register 15). It is the only one of these that tells the SCPH-1000 from the SCPH-1001 without the BIOS or the drive.
Corrected 2026-12-25: the first page said that nothing else in our tests separated its seven models. It had no SCPH-1000. That one's MDEC does (the table below).
Sure: 12 units, 101 logs. Six early logs (5501, 7501 and 9001, two each) were made with a version of the test that didn't ask for PRID and the chip names. The third SCPH-5501 and the second 7501 have no such log.
Noticed by: programs that choose their settings by the console they find.
psx-spx: has the BIOS versions with the same checksums. The dev text gives PRID 1 for the SCPH-1000. Ours answers 0, in four logs. It may be another chip. Nocash's text lists three old CPUs and gives PRID 1 to two of them, the CXD8530BQ and CXD8530CQ. The third is the CXD8530AQ, seen on a PU-7 board; our 0 may be that one.
Evidence: machine-id (1000 ×4, 1001 ×12, 1001 #2 ×3, 5000 ×13, 5501 ×27, 5501 #2 ×3, 7001 ×6, 7501 ×16, 7502 ×1, 9001 ×13, 9001 #2 ×2, 101 ×1).

### Y2. The model number doesn't tell you the GPU

**Our two SCPH-1001 have the same BIOS, the same CPU revision and the same drive, but the first has the old GPU and the second (#2) the new one. The second's sound chip behaves like the oldest consoles'.** So a console can be new in one part and old in another.

| Unit | CPU, by PRID | GPU, by GP1(10h) index 07h | Sound: a one-sample hold of transfer type 1 / 0 moves SPUSTAT bit 11 by |
|---|---|---|---|
| 1000 | 0 | old | -102 to -96 / -288 |
| 1001 | 1 | old | -97 to -96 / -288 |
| **1001 #2** | **1** | **new** | -102 to -96 / -288 |
| 5501 #2, 7001, 7502, 9001 | 2 | new | 90 - 98 / 96 - 98 |
| 5501 #3, 7501 #2 | not asked | not asked | 93 - 98 / 96 - 98 |
| 101 | 2 | new | 96 - 97 / 96 |
| 5000, 5501, 7501, 9001 #2 | 2 | new | not run |

- **The GPU.** After the question GPUREAD holds 00000002h on the second unit in all three logs, once with 749B749Bh there before. On the first unit it holds what was there before, in all 12 logs.
- **The GPU's work follows that answer, too.** `gpu-cut-fill1` resets the GPU while it fills 16 x 64 pixels. With 32 no-ops between the fill's last word and GP1(01h) the first unit has done 48 pixels, as the SCPH-1000 (48). The second has done 128, as the SCPH-7001 (128). An upload by DMA2 of 256 rows of one word each, in blocks of 4 words, with the display off, takes (first of four tries) 1,606 cycles on the first, 1,588 on the SCPH-1000, 1,173 on the second and 1,171 - 1,173 on an SCPH-7502 and 9001.
- **The sound chip.** `spu-capfrac2` sets 1F801DACh to transfer type 1 or 0 for one sample and looks when SPUSTAT bit 11 turns next. The table's unit is 8 cycles, so 96 is one sample. On the newer consoles the capture ring stands still for that sample and everything after it comes 96 later. On the SCPH-1000 and both SCPH-1001 it runs two and four times too fast, and the turn comes 96 to 102 and 288 earlier. That is finding 57 of [the sound chapter](spu.md). The types 6 and 7 stop the ring on all of them (93 - 98 and 96 - 98).

**So this unit can tell which chip is behind a difference between the oldest consoles and the rest.** Where it behaves like the newer consoles, the difference goes with the GPU. Where it behaves like the older ones, it goes with something else: the CPU, the sound chip or the board. The list of tests that never ran on it stands below the next table.
Explanation: what we call the old sound chip is told by this one behaviour. That it lies in the sound chip and not in the CPU, which is old on this unit too, is our guess. We haven't opened the case, and no log tells the board's number.
Corrected 2026-12-25: the first page said that the SCPH-1001 had the old GPU. It had one unit.
Sure: the GPU 12 units, the sound 10 units, the two GPU timings on the second SCPH-1001 one log each.
Noticed by: anyone who sets up an emulator, or a list of measurements, by model number. Two reports from "an SCPH-1001" can both be right and disagree.
psx-spx: agrees that there are two kinds of PU-8 board, EARLY with the 160-pin GPU and LATE with the 208-pin one. But it puts the newer sound chip, the CXD2925Q, on the late board with the new GPU, and it files RAM_SIZE 0B80h under PU-7 and EARLY-PU-8. A unit with the new GPU, 0B80h and the old sound behaviour fits neither. Nocash's text says of RAM_SIZE bit 3 "Crashes when zero (except PU-7 and EARLY-PU-8, which <do> use bit3=0)". This unit has the bit at zero and runs. And the first unit has the drive that nocash files under LATE-PU-8, version C1 of 95/07/24, beside the old GPU.
Evidence: machine-id (1000 ×4, 1001 ×12, 1001 #2 ×3, 5000 ×13, 5501 ×27, 5501 #2 ×3, 7001 ×6, 7501 ×16, 7502 ×1, 9001 ×13, 9001 #2 ×2, 101 ×1); spu-capfrac2 (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 5501 #3 ×1, 7001 ×2, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); gpu-cut-fill1 (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1); gpu-dma-rdrow1 (1000 ×1, 1001 ×3, 1001 #2 ×1, 5501 #2 ×3, 5501 #3 ×1, 7001 ×3, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).
Left out: gpu-cut-fill1 5501 #2 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1 (rows of the graphics chapter, finding 84); gpu-dma-rdrow1 5501 #2 ×3, 5501 #3 ×1, 7001 ×3, 7501 #2 ×1, 101 ×1 (read like the consoles of their GPU; not quoted); gpu-cut-fill1 and gpu-dma-rdrow1: one row of each is quoted; their other rows belong to the graphics chapter.

## Which console does what

A program collected this table from the other chapters: every finding that names a difference between consoles, unit by unit. `system/table.json` holds the same rows as data. What it says is measured there, not here, and those pages have the numbers, the tests and the exceptions. Consoles that a row doesn't name weren't measured or read like the rest.

**"Goes with"** is computed, not judged. It names each chip that could be behind the difference: no two of the measured consoles with the same chip stand on different sides of it. The CPU is told by PRID (which chip holds also the DMA, the MDEC, the GTE and the timers), the GPU by finding Y2's question, with the PSone's as a third kind, and the sound chip as one of four kinds. Those are the old one of finding Y2, the later separate one, and the two that hold the CD's decoder as well (after the chip names in finding Y1). For the CD chapter only the controller's date is compared. **Several names mean that our consoles can't tell them apart,** not that all of them matter. A single name is no proof either: a resistor on the board, the region or the disc could go the same way. **"One unit" behind it** means that a single console stands against all others measured, so anything special about that one would fit as well. Where it is the SCPH-1000 with the CPU, the SCPH-1001 reads like the rest (in the MDEC rows only the first one ran the tests): then it isn't "the old CPU", but at most version 0 of it. "None of these" often means just that.

For the graphics chapter the GPU is of course the first guess in every row. But only a console with the old CPU and the new GPU can show it. We have one, the second SCPH-1001, and only some tests ran on it so far. Six rows rest on logs of 2026-12-25 from it and from the SCPH-1000, which are newer than the first texts of those chapters: Timers 5 and 53, GTE 48, 59, 63 and 71.

**A star at a number:** nobody but the writer has read that finding's last correction yet.

**CPU** ([cpu.md](cpu.md)).

| Finding | What differs | Goes with |
|---|---|---|
| 61. RAM_SIZE's eight memory maps | 1000, 1001, 1001 #2: the BIOS writes 0B80h; the rest: 0B88h (finding Y1) | the BIOS, which writes it |
| 39. Running code from I_STAT and I_MASK | 1000: a data bus error at 00000C9Ch, a second error made by the exception handler of its BIOS | its BIOS |
| 64. COP0's registers | 1000: version 0; 1001, 1001 #2: version 1; the rest: version 2 | CPU |

**GTE** ([gte.md](gte.md)).

| Finding | What differs | Goes with |
|---|---|---|
| 59. Code 00h is RTPS and 1Ah is DCPL, 00h not on our SCPH-1000 | 1000: one twin of two; 1001, 1001 #2, 5501, 5501 #2, 7001, 7501, 7502, 101: both are twins | CPU (one unit: 1000) |
| 60\*. Most of the other 40 codes work with what the last command left inside the GTE | 1000: the four are NCT; 1001, 1001 #2, 5501, 5501 #2, 7001, 7501, 7502, 101: the four are RTPS | CPU (one unit: 1000) |
| 63\*. Our SCPH-1000 runs eight of the codes as NCT | 1000: NCT, about 38 cycles; 1001, 1001 #2, 5501, 5501 #2, 7001, 7501, 7502, 101: like RTPS, 16 to 19 cycles | CPU (one unit: 1000) |
| 48. When a running command reads its registers | 1000: one number a tick sooner; 1001, 1001 #2, 5000, 5501, 5501 #2, 7001, 7501, 7502, 9001, 9001 #2, 101: all twenty alike | CPU (one unit: 1000) |
| 71. DPCT reads the three colours at three times, and which first depends on the ring | 1000: each a tick sooner; 1001, 1001 #2, 5000, 5501, 5501 #2, 7001, 7501, 7502, 9001, 9001 #2, 101: after 5, 9 and 14 ticks | CPU (one unit: 1000) |

**DMA and MDEC** ([dma.md](dma.md)).

| Finding | What differs | Goes with |
|---|---|---|
| D43\*. SCPH-1000 and 1001: beside an upload the CPU's loads are 3% faster, its stores 5% slower | 1000, 1001: loads 3% faster, stores 5% slower; 5000, 5501, 5501 #2, 7001, 7501, 7502, 9001, 9001 #2, 101: all alike | CPU, GPU, sound chip |
| M44\*. YCbCr to RGB, exactly | 1000: processor loses words; 1001, 5000, 5501, 5501 #2, 7001, 7501, 7502, 9001, 9001 #2, 101: no words lost | CPU (one unit: 1000) |
| M59\*. An odd number of mono blocks upsets the next command | 1000: one block fewer; 1001, 5000, 5501, 5501 #2, 7001, 7501, 7502, 9001, 9001 #2, 101: count fits | CPU (one unit: 1000) |
| M49. The seven cycles behind a reset | 1000: reads 0 or 1; 1001, 5501, 5501 #2, 7001, 7501, 7502, 101: reads the lost word | CPU (one unit: 1000) |

**Timers and screen timing** ([time.md](time.md)). **Nobody but its writer has read the last corrections of this chapter yet.**

| Finding | What differs | Goes with |
|---|---|---|
| 5. PAL mode: 3,405 video clocks a line, 314 lines, at whatever video clock the console has | 1000, 1001, 5501, 5501 #2, 7001, 7501, 9001, 9001 #2, 101: 50.22 pictures a second; 7502: 49.76 pictures a second; 1001 #2, 5000: no picture timing | none of these |
| 45. Dots against cycles: 0.198 a cycle, or 0.196 on the PAL console | 7502: 982 or 983 dots; 1000, 1001, 5000, 5501, 5501 #2, 7001, 7501, 9001, 9001 #2, 101: 991 or 992 dots | none of these (one unit: 7502) |
| 53. The field bit, GPUSTAT bit 13, changes with the field's last line, and the old GPU doesn't have it | 1000, 1001: always 0; 1001 #2, 5000, 5501, 5501 #2, 7001, 7501, 7502, 9001, 9001 #2, 101: names the half | GPU |
| 55. Timer 1 ticks where the display range ends, counted in steps of 4 dots, and bit 31 changes with the line's end | 1000, 1001: one dot sooner; 1001 #2, 5000, 5501, 5501 #2, 7001, 7501, 7502, 9001, 9001 #2, 101: 5 dots behind the edge | GPU |
| 58. When Timer 1 counts HBlanks it sees VBlank a tick late, and loses ticks at its end | 1000, 1001, 1001 #2: loses one line; 5000, 5501, 5501 #2, 7001, 7501, 7502, 9001, 9001 #2, 101: loses two lines | CPU, sound chip |
| 59. With the old CPU a MODE write can leave the sync bits as they were, and Timer 1's mode 1 counts one further | 1000, 1001, 1001 #2: takes it only as it counts; up to 262; 7001: takes it always; up to 261; 5000, 5501, 5501 #2, 7501, 9001, 9001 #2, 101: up to 261; 7502: takes it always (dots) | CPU, sound chip |

**GPU** ([gpu.md](gpu.md)).

| Finding | What differs | Goes with |
|---|---|---|
| 1. GP1(10h) index 07h tells the old GPU from the new | 1000, 1001: old chip, no answer; the rest: new chip, answers 2 | GPU |
| 2. What a program can see of the difference | 1000, 1001: old chip; the rest: new chip | CPU, GPU, sound chip |
| 15. What GP1(10h) leaves in GPUREAD | 1000, 1001: two questions fewer; the rest: all answered | CPU, GPU, sound chip |
| 88. GPUSTAT shows GP1(08h) directly, and GP0(E3h) and (E4h) keep one more Y bit on the new GPU | 1001: one bit less; the rest: one bit more | CPU, GPU, sound chip (one unit: 1001) |
| 87. GP1(0Bh) can stop the new GPU, and GP1(0Bh) = 0 starts it again | 1000, 1001: ignored; the rest: stops | CPU, GPU, sound chip |
| 65. Texel times colour, blending and the mask bit | 1000, 1001: tint in 32 steps; the rest: tint in 256 steps | CPU, GPU, sound chip |
| 68. A fill rounds its X differently on the three GPUs | 1000, 1001: steps of 16, one quirk; 101: steps of 8; the rest: steps of 16 | GPU, sound chip |
| 10\*. When GPUSTAT bits 28 and 26 come back after a small command | 1000, 1001: squares later, line sooner; the rest: squares sooner, line later | CPU, GPU, sound chip |
| 12. A GP0(A0h) upload's words | 1000, 1001: ready after 11 steps; the rest: ready after 16 steps | CPU, GPU, sound chip |
| 13. GPUSTAT bit 27 after GP0(C0h) | 1000, 1001: at most about 50 steps; the rest: at most about 39 steps | CPU, GPU, sound chip |
| 73. New GPU: fills, and what GP0(03h) does | 1000, 1001: command ignored; the rest: command obeyed | CPU, GPU, sound chip |
| 18. GP0(03h) slows later drawing, on the new GPU only | 1000, 1001: no effect; the rest: up to 4 times slower | CPU, GPU, sound chip |
| 35. Fills | 1000, 1001: 7 cycles a row; the rest: 5 cycles a row | GPU |
| 23. Rectangles by shape, new against old | 1000, 1001: 64x64 takes 2,480; the rest: 64x64 takes 2,207 | CPU, GPU, sound chip |
| 36. Line cost by slope | 1000, 1001: cheaper when flat, dearer when steep; the rest: dearer when flat, cheaper when steep | CPU, GPU, sound chip |
| 34. A copy with the mask check on costs more | 1000, 1001: a cycle a pixel more; the rest: a quarter more | CPU, GPU, sound chip |
| 24. Big drawings, old against new | 1000, 1001: slower; the rest: faster | CPU, GPU, sound chip |
| 20. The cost of one primitive in a linked list | 1000, 1001: slower, some kinds aside; the rest: faster, some kinds aside | CPU, GPU, sound chip |
| 55. The smallest rectangles cost a list node, not their drawing | 1000, 1001: 8x8 costs 91; the rest: 8x8 costs 62 | CPU, GPU, sound chip |
| 52. In 480i with GP0(E1h) bit 10 clear, a drawing pays only for the rows it writes | 1000, 1001: the top row is drawn too; the rest: only the hidden rows | CPU, GPU, sound chip |
| 59. A sprite whose texels are all in the cache | 1000, 1001: a little slower rows; the rest: as the plain rectangle | CPU, GPU, sound chip |
| 56. An undrawn texel costs less, but by how much depends on the cache | 1000, 1001: save 0.09 to 0.27; the rest: save 0.02 to 0.35 | CPU, GPU, sound chip |
| 77. A sprite that has to fetch its texels | 1001: 13 cycles a fetch; the rest: 8 cycles and a wait | CPU, GPU, sound chip (one unit: 1001) |
| 78. What a cache fill costs a triangle | 1001: 11 to 17 cycles; the rest: 8 to 13 cycles | CPU, GPU, sound chip (one unit: 1001) |
| 70. When the palette is loaded again, and what it costs | 1000, 1001: 20 or 260 cycles; the rest: 24 or 271 cycles | CPU, GPU, sound chip |
| 38. Palette loads in a row of sprites | 1000, 1001: about 240 cycles; the rest: about 252 cycles | CPU, GPU, sound chip |
| 40. Semi-transparent textured drawings | 1000, 1001: 1 cycle a pixel more than opaque for a sprite, 2 for a polygon; the rest: under 1 cycle a pixel more | CPU, GPU, sound chip |
| 92. What makes the GPU forget its cached texels | 1001: 489 or 1,658 cycles; the rest: 438 or 1,379 cycles | CPU, GPU, sound chip (one unit: 1001) |
| 26. The old GPU's drawing ignores the picture, the new GPU's does not | 1000, 1001: no effect; the rest: up to a fifth | CPU, GPU, sound chip |
| 27. What the picture costs a long polygon | 1000, 1001: at most 0.3%; the rest: 1 to 10% | CPU, GPU, sound chip |
| 28. Both GPUs pause a drawing at the start of a display line | 1000, 1001: about 41 cycles; the rest: up to about 25 cycles | CPU, GPU, sound chip |
| 29\*. In the picture the new GPU also fetches the line, which holds a drawing for longer | 1000, 1001: only the short pause; the rest: about 100 cycles | CPU, GPU, sound chip |
| 30. Copies in the picture | 1000, 1001: narrow ones 4%, others 1%; the rest: 1 to 7% | CPU, GPU, sound chip |
| 91. Switching the display off doesn't stop the new GPU from fetching the picture | 1000, 1001: picture never costs time; the rest: still pays for it | CPU, GPU, sound chip |
| 16. GP1(01h) stops a drawing part-way | 1000, 1001: ready at once; the rest: ready a moment later | CPU, GPU, sound chip |
| 84. What a reset keeps of a drawing that has just begun | 1000, 1001: exactly as calculated; the rest: a little more, then fewer | GPU |
| 90. An upload by DMA2 in blocks of 32 or 64 words loses data at some moments, in blocks of 8 or 16 never | 1001: 4.8 to 7.3%; the rest: 2.9 to 10.4% | CPU, GPU, sound chip (one unit: 1001) |
| 19. How long a transfer takes by block size | 1000, 1001: reading is slower; the rest: reading is a bit slower | CPU, GPU, sound chip |

**Sound** ([spu.md](spu.md)).

| Finding | What differs | Goes with |
|---|---|---|
| 57. The transfer type sets the speed of the capture ring | 1000, 1001, 1001 #2: the recording runs 2 or 4 times too fast; the rest: the recording stops | CPU, sound chip |
| 58. SCPH-1000 and 1001: with bits 2-3 = 0 the captures go on, but land elsewhere | 1000, 1001: writes over sound memory; the rest: no such writes | CPU, GPU, sound chip |
| 33. On some units a write to 1F801DBCh stopped all voices, on some days | 7501: stopped on three days; the rest: never stopped | none of these (one unit: 7501) |
| 6. Types other than Normal write fewer halfwords, and two groups of consoles pick different ones | 1000, 1001, 5000, 5501, 5501 #2, 7001: keeps values 1, 3, 5, 7; the rest: keeps values 2, 4, 6, 8 | sound chip |
| 7. SCPH-1000 and 1001: types 0 and 1 write four halfwords apart | 1000, 1001: spreads the data out; the rest: keeps the last value | CPU, GPU, sound chip |
| 68. DMA reads by block size and by 1F801014h | 1000, 1001: setting 1 fails; 7001: setting 1 fails; 5501 #2: setting 1 fails; the rest: setting 1 works | sound chip |

**Pads, cards, serial port** ([io.md](io.md)). **Nobody but its writer has read the last corrections of this chapter yet.**

| Finding | What differs | Goes with |
|---|---|---|
| 2. The place of a pad's /ACK | 7001: a quicker digital pad; 5501 #2, 5501 #3, 7501 #2, 101: a digital pad some 135 cycles later | perhaps the pad |
| 3. How long /ACK stays low | 5501 #2: longer; 7001, 101: shorter; 1000: most likely shorter, with the same card | perhaps the pad or card |
| 26. Parity on SIO0 | 1001, 7501 #2, 101: a pad's answers come shifted; 7001: a pad's answers come as FFh; 7502, 9001: shifted with one setting, FFh with the other | perhaps the pad |

**CD drive** ([cd.md](cd.md)).

| Finding | What differs | Goes with |
|---|---|---|
| 1. The controller reports a version date, a region and three chip names, and they separate the models | 1000: 94/09/19 C0; 1001, 1001 #2: 95/07/24 C1; 5000: 95/07/24 C1; 5501, 5501 #2: 97/01/10 C2; 7001: 97/08/14 C2; 7501: 98/06/10 C3; 7502: 98/06/10 C3; 9001, 9001 #2: 99/02/01 C3; 101: a1/03/06 C3 | drive |
| 3. The drive runs from its own oscillator, and on the oldest boards it is slower | 1000, 1001, 1001 #2, 5000: own clock, about 4.00 MHz; the rest: waits about 5% shorter | drive |
| 42. The drive's tick counter (RAM 60h) runs at 839 to 1,008 a second | 1000: 1,008 a second, disc not read; the rest: 887 to 911 idle, 839 to 870 reading | drive (one unit: 1000) |
| 2. A command's first response arrives 0.5 to 6.4 ms after the write, and the spread is wide | 1001, 5000: 19,328 / 19,474 cycles at best; the rest: 18,392 to 18,789 cycles at best | drive |
| 4. Second responses come at fixed delays after the first | 1001, 5000: 5 to 6% longer; the rest: GetID about 19,850 cycles | drive |
| 18. The interrupt flag can read half-set on early consoles | 1000, 1001, 5000: seen, 1 to 3 times in 6,000; the rest: not seen | drive |
| 11. A Getstat written just before a sector is due beats it only if it is early enough | 1001, 5000: half win at about 50,000 cycles; the rest: half win at about 46,000 cycles | drive |
| 12. A sector that waited behind a command's INT3 is announced about 16,000 cycles later | 1001, 5000: 16,712 to 16,808 cycles; the rest: 15,928 to 16,432 cycles | drive |
| 13. A sector that is already due follows a command's INT3 at once, if the INT3 is acknowledged within about 2,500 cycles | 1001, 5000: 100 to 150 cycles more allowed; the rest: half lost at about 2,550 or 2,850 cycles | drive |
| 46. When a SeekL's INT2 comes, GetlocP is usually one sector before the target and GetlocL two | 5000: at the target, with another kind of disc; 1001, 5501, 5501 #2, 7001, 7501, 7501 #2, 7502, 9001, 101: one sector before | none of these (one unit: 5000) |
| 48. A short seek ends when the disc brings the target round: a rule for its time | 7001, 7501, 7501 #2, 7502, 9001, 9001 #2, 101: least time 5.2 sectors; 1001, 5501, 5501 #2: least time 6.2 sectors; 5000: 6.2 sectors, and every seek ends a sector later, with another kind of disc | none of these |
| 63. A CD-R at double speed: some drives cannot | 7502: full speed at 8 of 10 places; 5501: poor at 2x; 7501: 8 of 10 at 2x; 7001: poor at both; 9001: none at 2x | none of these |
| 30. Spin-up time differs by model, from 1.2 s to 2.2 s | 1001, 5000: 1.24 / 1.55 s; the rest: about 2 s (1.97 to 2.23) | drive |
| 31. After a Stop made at double speed, the 1001 and 5000 take 1.7 to 1.8 times as long to spin up again | 1001, 5000: 1.7 to 1.8 times as long; the rest: no difference | drive |
| 38. A European console with an American disc took 14 to 15 s to answer after the lid shut | 7502: 14.3 to 15.4 s (foreign disc); the rest: 6.5 to 7.7 s | none of these (one unit: 7502) |
| 27. ReadTOC takes 0.6 s from the start of the disc and up to 9.0 s from 90% of the way out, with a foreign disc more than 10 s | 7502: about 6 s more (foreign disc); the rest: 0.69 to 1.07 s from the start | none of these (one unit: 7502) |
| 53. A foreign disc costs the PAL console about 6 s nearly each time the table of contents is read, and GetID then refuses it | 7502: 6.93 s, then refused (foreign disc); the rest: 0.71 to 1.00 s | none of these (one unit: 7502) |
| 40. Test 19h,04h / 05h behave two ways, by drive family | 1001, 5000, 5501, 5501 #2, 7001: goes on, sectors come first; the rest: stops by itself, answer comes first | drive |
| 41. A European drive counts the strings of an American disc but matches none | 7502: none match (foreign disc); 1001, 5501, 5501 #2, 7001, 7501, 7501 #2, 9001, 9001 #2, 101: match on The X-Files | none of these (one unit: 7502) |
| 71. Asked in the middle of a disc, the counters match no licence string | 7501, 7502, 9001: count 0; 1001, 5501, 7001: count above 0 | drive |
| 57. A Play's seek bit shows after about 2, 9 or 300 ms, and sending the Play again does not move it | 1001: about 2.4 ms after 1x; the rest: about 20 to 31 ms after 1x | drive (one unit: 1001) |
| 56. With no disc in, Init completes in about 2.2 ms and most commands fail with 80h | 101: GetID ends in SCEA; 5501 #2: GetID ends in zeros | drive |

**What the second SCPH-1001 could still settle.** These tests ran on one of the old consoles and on newer ones, but never on the second SCPH-1001. Each of them would tell whether its difference goes with the CPU and the sound chip or with the GPU:

- DMA and MDEC: D43 (`dma-contention`, `dma-arb`).
- GPU: 2 (`gpu-version`); 15 (`gpuinfo-latch`); 88 (`gpu-info1`); 87 (`gpu-gp1scan`, `gpu-revive`); 65 (`fuzz-gpu`, `gpu-version`); 68 (`fuzz-gpu`, `gpu-version`); 10 (`gpu-cmd-ready`); 12 (`gpu-a0-ready`); 13 (`gpu-c0-size`, `gpu-c0-gaps`); 73 (`gpu-shape-time`, `gpu-shape-time2`, `gpu-wh`, `gpu-whv` and 2 more); 18 (`gpu-version`); 23 (`gpu-shape-time`); 36 (`gpu-shape-time11`); 34 (`gpu-shape-time73`); 24 (`gpu-scanout`, `gpu-shape-time17`); 20 (`gpu-dmastream`, `gpu-shape-time3`); 55 (`gpu-dmastream5`); 52 (`gpu-fill-480i`, `gpu-copy-480i`); 59 (`gpu-rect-cached`, `gpu-rect-x`, `gpu-rect-x2`); 56 (`gpu-transp-cached`); 77 (`gpu-spr-w1`, `gpu-spr-w2`, `gpu-spr-row`, `gpu-spr-fill` and 1 more); 78 (`gpu-tex-fill10`); 70 (`gpu-clut-ready`, `gpu-clut-keep`, `gpu-spr28-1`, `fuzz-gpu`); 38 (`clut-cost`); 40 (`gpu-semi-shape`); 92 (`gpu-tex-flush`); 26 (`gpu-scanout`); 27 (`gpu-shape-time17`); 28 (`gpu-shape-time`, `gpu-shape-time3`, `gpu-shape-time4`, `gpu-shape-time5` and 10 more); 29 (`gpu-shape-time74`); 30 (`gpu-copy3`); 91 (`gpu-cut-fill2`, `gpu-tex-noscan`, `gpu-scanout`); 16 (`gpu-abort`); 90 (`gpu-dma-map`); 19 (`gpu-dmabs2`).
- Sound: 58 (`spu-fillhold`); 7 (`spu-xfer`); 68 (`spu-dmaread3`).

## Memory control

### Y3. What the BIOS leaves in the memory control registers

**The same nine values on ten units, apart from RAM_SIZE and from what an earlier program left behind:**

| Register | Name | Value |
|---|---|---|
| 1F801000h | Expansion 1 base | 1F000000h |
| 1F801004h | Expansion 2 base | 1F802000h |
| 1F801008h | Expansion 1 | 0013243Fh |
| 1F80100Ch | Expansion 3 | 00003022h |
| 1F801010h | BIOS ROM | 0013243Fh |
| 1F801014h | SPU | 200931E1h |
| 1F801018h | CD | 00020843h, or 00020943h |
| 1F80101Ch | Expansion 2 | 00070777h |
| 1F801020h | COM_DELAY | 00031125h, or 0000132Ch |
| 1F801060h | RAM_SIZE | 0B80h or 0B88h in the lower half (finding Y1) |
| FFFE0130h | cache control | 0001E988h |

The first nine are from `memctrl.txt`, the other two from `state-peek` (eight units). Both show what our runner found when it started, after the shell and the loader. The same values are there before the shell starts (finding Y10), so **these are the BIOS's own values. The reset state is another one:** we have no read from before the BIOS wrote them.
**The second pair in the table is one console's,** an SCPH-7502, and finding Y4 is about it.
**The BIOS and the loader don't put these registers back between two programs.** `mem-delay` prints what it finds. In three logs of 2026-10-05 and 2026-10-06 that was an earlier test's: COM_DELAY 00001325h and CD_DELAY 00020943h on an SCPH-5501, 7501 and 9001, each in the second run of a session whose first run found the usual values. The SPU's register held 220931E1h in two of them.
**Our runner does put them back,** since 2026-10-08: before each test it writes the copy it took at its own start. `memctrl.txt` is that copy, read out of the runner before a job. So its many logs repeat one reading for each start of the runner, and no later log can show what the test before had left.
Corrected 2026-12-25: a draft said that nothing puts the registers back, and took each `memctrl` log for a fresh reading.
Corrected 2026-12-25: the first page said "the same values on every model". It had seven units, and an SCPH-7502 has since shown the other pair for a month. The base and Delay/Size registers of the expansion regions hadn't been read then.
Sure: 14 units, 2167 logs. The logs are far more than the readings, see above.
Noticed by: every program that reads the CD, the SPU, the ROM or an expansion card. A test that times one of them must set these registers itself.
psx-spx: gives the same values as "usually", and both pairs for the CD and COM_DELAY. The dev text says that at reset all these registers stand at the longest delays, and that the BIOS then sets the ROM's first. We can't check that.
Evidence: memctrl (1000 ×13, 1001 ×183, 1001 #2 ×16, 5501 #2 ×97, 5501 #3 ×71, 7001 ×836, 7501 #2 ×236, 7502 ×180, 9001 ×403, 101 ×76); state-peek (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×4, 7001 ×2, 7501 ×4, 7502 ×2, 101 ×1); mem-delay (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).
Left out: mem-delay 1000 ×1, 1001 ×1, 5000 ×7, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1 (found the usual values or belong to CPU finding 30).

### Y4. One SCPH-7502 changed its CD and COM_DELAY values from one start to another

**Our one SCPH-7502 had 00020843h and 00031125h up to 2026-11-23. Since 2026-11-25 every log that prints them has 0000132Ch, and 00020943h. So the second pair is a state, not a property of the model.** A read of the CD or the SPU takes longer with it (finding 30 of [the CPU chapter](cpu.md)).

| Log | 1F801018h | 1F801020h |
|---|---|---|
| `mem-delay`, 2026-10-22 | 00020843h | 00031125h |
| `state-peek`, 2026-11-07, two logs | 00020843h | 00031125h |
| `rerun-1402-2`, a log of `fuzz-all`, 2026-11-23 | 00020843h | 00031125h |
| `spu-wqland`, 2026-11-25 | 00020943h | 0000132Ch |
| `spu-regdump`, 2026-11-25 | not printed | 0000132Ch |
| `memctrl.txt`, 2026-12-15 to 2026-12-23, 180 of 180 logs | 00020943h | 0000132Ch |

The nine other units that ran `spu-regdump` on the same day had 00031125h. None of the 1,931 `memctrl` logs of the nine shows the second pair. All rows since November are what the runner found when it started, not what the test before had left (finding Y3). Our notes (not the public logs) put the change at one restart on 2026-11-25. They also have an SCPH-101 with the second pair for some days after a power cut on 2026-11-28; its public logs from December have the usual pair again.
Explanation, a guess: psx-spx says that the BIOS writes exactly this pair when it reads a sector from the disc, and that it stays. So a start in which the BIOS read a sector would leave it, and one from a cartridge or a memory card with no sector read would not. That fits, but no log says what the BIOS did at that restart, so it stays under Open.
Corrected 2026-12-25: the first page didn't have it. A draft of our notes took the pair for the PAL kernel's.
Sure: one SCPH-7502.
Noticed by: people who compare the CD or SPU timing of two consoles, or of one console on two days. It can be a comparison of these two registers. If the guess is right, a program that runs from a disc and one from a cartridge don't find the same bus.
psx-spx: the dev text: the BIOS "sets 00031125h at boot, and its CD-ROM sector read code writes 0000132Ch to COM_DELAY (and 00020943h to DEV5)".
Evidence: mem-delay (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); state-peek (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×4, 7001 ×2, 7501 ×4, 7502 ×2, 101 ×1); rerun-1402-2 (1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 5501 #3 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-wqland (1000 ×2, 1001 ×2, 5501 #2 ×2, 7001 ×2, 7501 #2 ×1, 7502 ×2, 9001 ×2, 101 ×3); spu-regdump (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 5501 #3 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); memctrl (1000 ×13, 1001 ×183, 1001 #2 ×16, 5501 #2 ×97, 5501 #3 ×71, 7001 ×836, 7501 #2 ×236, 7502 ×180, 9001 ×403, 101 ×76).
Left out: spu-wqland 1000 ×2, 1001 ×2, 5501 #2 ×2, 7001 ×2, 7501 #2 ×1, 9001 ×2, 101 ×3 (other consoles); spu-wqland 7502 ×1 (an earlier build, which doesn't print the registers); rerun-1402-2 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 5501 #3 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1 (other consoles); mem-delay 1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 9001 ×4, 9001 #2 ×2, 101 ×1 (other consoles, finding Y3); state-peek 1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×4, 7001 ×2, 7501 ×4, 101 ×1 (other consoles, finding Y3).

### Y5. An access to a delay register waits out the floating time of the read before it

**After a read from a slow region whose register has bit 10 set, a store to CD_DELAY, SPU_DELAY or COM_DELAY, or a load of CD_DELAY, waits until COM2 - 2 cycles behind that read's end. A RAM read, an I_STAT read, a store to a DMA register or a `mfc2` in its place doesn't wait.** That is as long as a read of another slow region would wait (finding 59 of [the CPU chapter](cpu.md)). It is as if these registers lay on the external bus.

Between two Timer 2 reads: six no-ops, a byte read from the BIOS ROM, G no-ops, the access. Warm. The store is to CD_DELAY and writes the value that is there:

| COM2 | G = 0 | G = 4 | G = 8 | G = 12 |
|---|---|---|---|---|
| 1 | 19 | 21 | 22 | 26 |
| 4 | 21 | 21 | 22 | 26 |
| 8 | 25 | 25 | 25 | 26 |
| 15 | 32 | 32 | 32 | 32 |
| 15, no access | 17 | 19 | 20 | 24 |

- **In numbers of this test:** a store takes what it takes at COM2 = 1, or 17 + COM2 cycles if that is more; the load of CD_DELAY the same with 19. The value stored, and which of CD_DELAY and COM_DELAY it goes to, make no difference. This gives 200 of 200 times, those of rows without an access among them.
- **It is the floating time alone.** `bus-float5` reads the SPU, with every setting of bits 8 to 10 in SPU_DELAY and each of the three COM fields once at 12. A store waits only where bit 10 is set and COM2 is 12. Recovery (bit 8, COM0) and hold (bit 9, COM1) do nothing to it.
- **The CPU runs on while a store waits.** In `bus-float4`, with COM2 = 15, a store and N no-ops take 32 cycles from N = 0 up to 9. A store to RAM or to I_MASK right behind it costs nothing more. A read does: of RAM, of I_STAT or of the BIOS ROM. It comes only when the waiting store has gone.
- Two stores, to CD_DELAY and COM_DELAY, wait once, not twice.
Not tried: the registers of Expansion 1 to 3 and of the BIOS ROM, RAM_SIZE, a load of SPU_DELAY or COM_DELAY, and reads from the CD or an expansion region in front.
Sure: 3 units (an SCPH-1001, 7001 and 7501), one log of each test, the same to the last digit on all three.
Noticed by: programs that write a delay register right behind a read of the BIOS ROM or of an expansion region, with COM2 above 2. The registers of the CD and the SPU have bit 10 clear at the usual setting, so a CD library that changes COM_DELAY around its reads doesn't meet it.
Corrected 2026-12-25: a draft named Sony's CD library as the example.
psx-spx: nothing on this in either text.
Evidence: bus-float (1001 ×1, 7001 ×1, 7501 #2 ×1); bus-float2 (1001 ×1, 7001 ×1, 7501 #2 ×1); bus-float3 (1001 ×1, 7001 ×1, 7501 #2 ×1); bus-float4 (1001 ×1, 7001 ×1, 7501 #2 ×1); bus-float5 (1001 ×1, 7001 ×1, 7501 #2 ×1).
Left out: bus-float3 1001 ×1, 7001 ×1, 7501 #2 ×1 (see above); bus-float3: changing COM_DELAY just before, using the read's value and other COM0, COM1 and COM3 values change nothing; its rows are not quoted.

### Y6. The recovery time binds the next read of the same region, and other reads run inside it

**With bit 8 set, two reads of a 16-bit SPU register can't begin less than 16 + COM0 cycles apart, from COM0 = 5 on and at the SPU's usual register value. Anything else can be done in that time without making it longer: a read of the CD, of the BIOS ROM or of a timer, or no-ops.** So a loop that reads the SPU and then something else costs no more at COM0 = 12 than at 5, if it lasts 28 cycles anyway.

Cycles for a turn of a warm loop, at the usual COM_DELAY (COM0 = 5) and at COM0 = 12 to 15:

| Loop | 5 | 12 | 13 | 14 | 15 | 16 + COM0 at 15 |
|---|---|---|---|---|---|---|
| SPU, then Timer 1 | 25.09 | 28.05 | 29.03 | 30.02 | 31 | 31 |
| SPU, then 3 no-ops | 22.08 | 27.98 | 28.97 | 29.95 | 30.94 | 31 |
| SPU, then a ROM byte | 29.09 | 29.09 | 29.09 | 30.08 | 31.06 | 31 |
| SPU, then a CD byte | 30.09 | 30.09 | 30.09 | 30.09 | 31.08 | 31 |
| CD byte, then SPU | 30.09 | 30.09 | 30.09 | 30.09 | 31.08 | 31 |
| SPU, 1 no-op, CD byte | 32.09 | 32.09 | 32.09 | 32.09 | 32.09 | 31 |
| SPU, 3 no-ops, CD byte | 32.09 | 32.09 | 32.09 | 32.09 | 32.09 | 31 |

**The rule:** a turn takes the loop's own time, or longer if the SPU makes it wait: each read of the SPU begins at least 16 + COM0 cycles after the one before began. The own time is the shortest a loop takes at any COM_DELAY; for these eight that is the one at COM0 = 5. With one read a turn that is the larger of the two numbers. The rule gives 48 of 48 cells to a tenth of a cycle, 0.08 at the most. In `at-com0` a loop with two reads of the SPU has an own time of 40.09, at COM0 = 0 and 3. It takes 42.09 at 5, 55.98 at 12 and 61.94 at 15, which is twice 16 + COM0. COM1 and COM2 don't matter here. The CD's bit 8 is clear, so loops that read only the CD don't change (20.09 for two reads, at every COM_DELAY tried).
Explanation: 16 + COM0 is what finding 59 of [the CPU chapter](cpu.md) gives for such a read: 19 cycles for the read and COM0 - 3 of wait behind it. New here is that no other access waits for it, on eight consoles instead of three.
Corrected 2026-12-25: a draft said that the SPU's recovery at COM0 = 15 holds up the next region's read. The loop is only longer than the read it was compared with.
Sure: 8 units, 14 logs. All logs of a test are the same to the last digit.
Noticed by: programs that poll SPUSTAT and something else in one loop while the CD library has COM0 at 12.
psx-spx: the dev text has the recovery as a time in which the chip select stays off after a write, and between the parts of a wide access. That other accesses fit into it isn't there.
Evidence: at-com0b (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); at-com0 (1001 ×3, 7001 ×3).

### Y7. Stores to Expansion 1 leave the queue one every 18 cycles

**At the BIOS's setting (0013243Fh) a byte store to Expansion 1 takes about 18 cycles on the bus, a halfword about 35, a word about 69. The CPU doesn't wait as long as the write queue has room; in a long row of stores it does.** The figure is for 128 stores to one address, 1F060008h, a register of the cartridge the test needs:

| Each of the 128 | Cycles a store |
|---|---|
| 128 bytes in a row | 17.94 |
| 1 no-op after each | 17.76 - 17.94 |
| 2 no-ops after each | 17.80 |
| 3 no-ops after each | 17.76 |
| 4 no-ops after each | 17.76 - 17.81 |
| 6 no-ops after each | 17.76 |
| 128 halfwords in a row | 34.76 - 34.81 |
| 128 words in a row | 68.54 |
| byte, and a byte to RAM | 18 - 18.02 |
| byte, and a byte read from RAM | 18.19 - 18.30 |
| byte, and a byte read from Expansion 1 | 27.24 - 27.34 |
| the same with 2 no-ops between | 28.19 |
| the same with 4 no-ops between | 28.22 |

- **These are the time between two Timer 2 reads, divided by 128.** The last stores can still be in the queue at the second read, which makes the true value up to 3% higher. With one or two of them still waiting, 18, 35 and 69 cycles fit all three rows.
- **Up to six no-ops, a RAM store or a RAM read between two stores cost nothing:** they run while the queue empties.
- **A read of Expansion 1 waits for its turn** and adds 9 cycles. With two or four no-ops behind the store it is 10.
Explanation: the register's write delay is Fh, which is a strobe of 16 cycles by psx-spx. With a cycle in front and one behind that makes 18, and 17 for every further byte of a wide store.
Sure: 3 units, 7 logs, each with a cartridge that has this register.
Noticed by: cartridges and debug links that send bytes through the port.
psx-spx: the dev text has the strobe's length and the cycles around it, and says that writing is slowest by default.
Evidence: exp1-trains (1000 ×2, 1001 ×2, 7501 #2 ×3).
Left out: exp1-trains: the trains with 8 and more no-ops are longer than the 1,024 words of the instruction cache, and byte plus Expansion 1 read with 6 is just as long as it: they can time the fetching as well.

### Y8. On one SCPH-7502, one or two byte stores to Expansion 2 cost no more than no-ops

**Measured on one console. Sixteen instructions of which the first, or the first two, are a byte store to 1F802000h take as long as sixteen no-ops. With four stores they take 14 cycles more.**

| First instructions | 1 | 2 | 4 |
|---|---|---|---|
| no-ops | 23 | 23 | 23 |
| `sb` Expansion 2 | 23 | 23 | 37 |
| `sb` RAM | 23 | 23 | 23 |

So these stores wait in the queue like others. How long one holds the bus at the usual setting (00070777h) this test doesn't say: a RAM load or a timer read right behind the store costs what it costs behind a no-op. One place is odd: with five no-ops between the store and the RAM load the row reads 31, not 24, in both logs. The DRAM refresh could do that; the test doesn't tell.
Sure: one unit, two logs of the build used.
Noticed by: programs that write to the POST display.
psx-spx: nothing on the store's time.
Evidence: exp-store (7502 ×4).
Left out: exp-store 7502 ×2 (an earlier build, whose rows with no-ops alone already jump by several cycles from one count to the next).

## At the start

### Y9. What a program finds in the other registers when our runner starts it

**Not the reset state, and only in part the BIOS's work: some of these values our runner writes. A game that the BIOS loads from a disc may find others; we have no read from one.** Eight units, `state-peek`, which only reads. "Shell or loader" means one of the two, which came before the runner; the logs don't tell them apart:

| Register | Value | Who wrote it |
|---|---|---|
| DPCR | 08009899h | shell or loader; 07654321h at the cartridge's early call (Y10) |
| DICR | 00840000h | shell or loader; 00000000h at that call |
| I_MASK | 0000h | shell or loader |
| SPUCNT | C085h, on the SCPH-1000 C081h | shell or loader |
| 1F801DACh (transfer control) | 0004h | shell or loader |
| Timer 0 and 1 mode | 1C00h | shell or loader: mode 0; bits 10 to 12 read as 1 |
| Timer 0 and 1 target | 0000h | as since the reset (Y10) |
| Timer 2 mode | 1C00h | the runner writes 0 |
| Timer 2 target | 0000h, or BFFFh in three logs | as since the reset, or an earlier test: `fuzz-all` wrote BFFFh, and the runner doesn't put it back |
| DMA0 to DMA5 control | the start bit is off | the runner stops them |
| DMA4 address | 00188F64h | the runner: the end of the 1 KB of zeros it clears the sound RAM with |
| DMA6 control | 00000002h | the runner writes 0; bit 1 reads as 1 all the same |
| GP1(10h) index 02h to 05h | 000000h each | the runner's reset of the GPU, GP1(00h) |

- **SPUCNT** C081h on the SCPH-1000 has bit 2, the CD's reverb, off. We have one log of that console.
- **DPCR** is 076D4321h, with DICR 0, on consoles on which our cartridge takes over at the shell's first instruction. That is from a note in the runner's source, not from a public log. Since 2026-11-17 the runner writes DPCR and DICR itself, the two values of the table, on every console. These logs are older.
- **The other DMA channels' address and count registers hold what was last used.** They differ from log to log, and a program can't rely on them.
- **The word at address 0 isn't the exception vector's.** This is the kernel's RAM as the runner found it and put it back. In `mem-low` it reads 00000000h on seven units, which does nothing, while the one at 80h is the vector's first instruction. The three words behind it are the same at both places. So a game that calls a null pointer runs the vector without its first instruction.
Corrected 2026-12-25: a draft gave the whole table as the state after the BIOS and its shell, and DMA4's address as the shell's.
Corrected 2026-12-25: the first page had SPUCNT C085h on every model; it had no SCPH-1000. It also said that no register had been read before the BIOS ran. That still holds. Findings Y10 to Y12 have a moment much nearer to it.
Sure: 8 units, 27 logs.
Noticed by: programs that enable one DMA channel and trust the rest of DPCR; emulators that start a program without the BIOS.
psx-spx: gives DPCR's value at reset, 07654321h, which isn't what a program finds. DMA6's bit 1 it has as fixed at 1.
Evidence: state-peek (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×4, 7001 ×2, 7501 ×4, 7502 ×2, 101 ×1); mem-low (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### Y10. What the registers hold before the shell starts, when the BIOS has set up little more than memory control

**Three units (SCPH-1001, 5501 #2 and 7501 #2), read by our cartridge's code, which the BIOS calls early ("Pre-Boot" in psx-spx), before the tables of its functions in RAM are set up. This is not the reset state, but only about 10,000 cycles behind it.** Nothing of ours has run since the power came on. But what an earlier program left can still be there (Y11), so only what is alike on both units counts as the BIOS's or the chips' own. On the first two units all of this is the same:

| Register | Value |
|---|---|
| Timer 0, 1 and 2, the first three reads, one after the other | 2635h, 2651h, 266Dh |
| Timer modes and targets | 1C00h and 0000h |
| DPCR, DICR | 07654321h, 00000000h |
| DMA controls | 0; DMA6 00000002h |
| I_STAT, I_MASK | 0001h, 0000h; I_STAT 0000h on the SCPH-7501 #2 |
| COP0: EPC, SR | BFC00000h, 00000000h |
| MDEC status | 80040000h |
| Pads (JOY_MODE, CTRL, BAUD) | 0000h each |
| GP1(10h) index 02h to 05h | 000000h |
| CD status, flag and enable | 18h, E0h, E0h |
| Memory control | finding Y3's values |
| GPUSTAT, first read | 94800000h on the SCPH-1001 (old GPU), 94802000h on the 5501 #2 |

- **All three timers read as if they had counted the system clock from one common start.** The three reads lie 28 cycles apart, the pace of the cartridge's code, and say 9,781 cycles, 0.29 ms, for the first. That the start is the reset is our reading. The third unit's logs, which list only a part of the fields, have the same three numbers.
- **The DMA channels' address and count registers read 00FFFFFFh and FFFFFFFFh on the SCPH-1001, all seven of them.** On the SCPH-7501 #2 the one channel that no program used, DMA5, reads the same after each of twelve power cycles. We take that for their value at power-on. DMA4 there, and nearly all of them on the SCPH-5501 #2, hold an earlier program's numbers (finding Y11).
- **RAM, the scratchpad and most of the SPU's registers hold what looks like noise** on the SCPH-1001: 319 of 320 RAM words tried weren't zero, most of them nearly all ones.

**Not in this table:** the SCPH-1000. Its frames come from a soft restart, in which the BIOS runs again without a reset: DPCR still holds 08009899h there, from before the restart, and Timer 0 starts elsewhere.
The source of the cartridge's code isn't in the public tests; its frames are. So this finding can be read again from the logs but not repeated as it stands.
Sure: 3 units: one start of the SCPH-1001, two of the 5501 #2, twelve of the 7501 #2.
Noticed by: emulators that start without a BIOS or give their registers a start value; cartridges with Pre-Boot code.
psx-spx: of the Pre-Boot call: "almost immediately after Reset, with only some Memory Control registers initialized". It has DPCR's reset value, and no list for the rest.
Evidence: fields (1001 ×1, 5501 #2 ×2); cartcap (1000 ×4, 1001 ×1, 7501 #2 ×12); frames-decoded (1000 ×4).
Left out: cartcap 1000 ×4, 1001 ×1 (other starts: soft restarts on the SCPH-1000, and a record of the SCPH-1001 that doesn't say what kind of start it was).

### Y11. Registers and chip memory outlive a short time without power

**Our SCPH-7501 #2 was switched off for 20 seconds, twelve times. In eleven of the twelve starts DMA4's address register still held 000125A0h, an address of the test that had run last before the power went.** So "power-on state" after a short break is the last program's state.

- **The sound chip keeps its registers too:** voice 1's start address 0200h is there in 11 of the twelve starts, together with the 000125A0h. SPUCNT reads C000h in all twelve. That test, `spu-bootprobe`, writes both. That 000125A0h is an address in it we read in its built program. In the first start DMA4's register held 001898C4h, the end of the zeros of another build of our runner, and voice 1's address isn't listed.
- **RAM doesn't:** the words at 40h to 4Ch, where our cartridge leaves a mark to tell a reset from a power-on, read zero.
- **An SCPH-5501 #2 did the same.** Before anything of ours had run, DMA4's address was already 00188F64h. That is our runner's number from before the power went (finding Y9).
- **The MDEC keeps its memory.** On an SCPH-7001 `mdec-ptab` decodes without loading any table. After three power cycles it still printed what it had printed right behind another program. `mdec-powerup`, run first after the power came on, gets 31 blocks out of the MDEC that it hasn't sent, the same ones in five starts.

The 20 seconds are from the notes beside the logs. For the SCPH-7001 our notes say 15 seconds to about six minutes for the tables and up to ten minutes for the input memory; its logs don't name them.
Explanation: we haven't measured what keeps them. These consoles hang on our rig with their serial port, and some with a cartridge. A little current may come in through those lines, and a console alone on a table may forget sooner. **So this says what can happen, not how long a console remembers.**
Corrected 2026-12-25: a draft took 00188F64h for a number of the BIOS's shell. As our runner's it is the better proof.
Sure: 3 units (7501 #2 the registers, 5501 #2 DMA, 7001 the MDEC). Only the first was made for this question.
Noticed by: people who measure "power-on" values. Programs that work on a console that was on a moment ago, and fail on one that was cold.
psx-spx: nothing on the registers. Of the MDEC's matrix the dev text says that it has no fixed contents at power-up.
Evidence: cartcap (1000 ×4, 1001 ×1, 7501 #2 ×12); fields (1001 ×1, 5501 #2 ×2); mdec-powerup (7001 ×7); mdec-ptab (7001 ×6).
Left out: cartcap 1000 ×4, 1001 ×1 (other starts, finding Y10); fields 1001 ×1 (how long it had been off isn't written down, finding Y10); mdec-powerup 7001 ×2 (an earlier build of the test, which prints no blocks); mdec-ptab 7001 ×6 (seen as whole pictures; no single number is quoted).

### Y12. The first 10,000 cycles after power-on repeat exactly; the picture's start moves by about a quarter of a line

**On our SCPH-7501 #2, over twelve power cycles, the timers read the same at the cartridge's first look in all twelve. The place where the GPU stood in its line was one of at least four, 330 to 570 cycles apart from the first to the last.** A line is 2,153 cycles. The timers' numbers are those of the SCPH-1001 and 5501 #2, too (finding Y10).

The cartridge looks at GPUSTAT every 528 cycles and notes when bit 31 has changed, which it does once a line. Six such times narrow the place down. In cycles from the first look, the change from 0 to 1 lies between:

| Starts | not before | not after |
|---|---|---|
| 5 | -302 | -184 |
| 2 | -180 | -63 |
| 3 | 32 | 90 - 94 |
| 2 | 149 | 266 |

- **All twelve lie within about a quarter of a line,** and on the same one of two lines. So the place isn't random: it follows the CPU's start to within that.
- **In which line of the picture** the GPU stood, these logs don't say.
- **The sound chip's sample clock** falls differently at each start as well: [the sound chapter](spu.md), finding 25.
Explanation: that a look takes 528 cycles, and one that sees a change 158 more, we read from the distances between the changes, 1,742 and 2,270 cycles.
The logs show the repetition only up to that first look. How far it goes on towards the shell they don't say.
Corrected 2026-12-25: a draft had two groups of starts, by the first change alone. Those two lie next to each other, just before and just after the first look.
Sure: one unit, twelve starts. A disc was in the drive.
Noticed by: test programs that want the same start twice.
psx-spx: nothing on this.
Evidence: cartcap (1000 ×4, 1001 ×1, 7501 #2 ×12).
Left out: cartcap 1000 ×4, 1001 ×1 (other starts, finding Y10).

## Open

- **What leaves 00020943h and 0000132Ch** (finding Y4). The test: start one console from its memory card or cartridge without a disc, with a game disc, and with an audio disc, and read both registers each time.
- **What a game finds** (finding Y9): the same reads from a disc that the BIOS starts, without our loader and runner.
- **The registers at the reset itself.** The BIOS writes the memory control registers with its first instructions, so no program can see them before. A logic analyser on the ROM's bus could; psx-spx's text has one such look.
- **Which chip is behind each old difference** (finding Y2). The tests listed below the big table, run on the second SCPH-1001.
- **How long a console remembers without our rig** (finding Y11): the same test on a console with nothing plugged in but the power, off for a second, a minute, an hour, started from a memory card.
- **Stores to the BIOS ROM's region, to Expansion 3 and to Expansion 2 in a long row,** and any write delay other than the usual (findings Y7 and Y8).
- **The delay registers of the expansion regions and the ROM,** and RAM_SIZE, behind a floating read (finding Y5).
- **How long the BIOS's functions take, and how code runs in the ROM.** Measured, not written up: `bios-census` (SCPH-5501 #2, 101), `rom-clock`, `rom-stores` (SCPH-1001, 7001, 9001), `rom-edge` and `rom-word` (7001, 9001), `at-romloop` to `at-romloop3` (1000, 1001, 7501 #2) and `print-cost` (1001, 7001). A part is in finding 62 of [the CPU chapter](cpu.md).
- **The first SCPH-1001's frames** (finding Y10) are from one start. A second would show what in them is noise.

## What cost us the most time

**Power-on values that were a program's.** We read a console's DMA and sound registers in the first moments after power-on, and found numbers. They looked like a chip's start values, the same in eleven starts of twelve. They were addresses of our own programs, from before the power went (finding Y11). The channel nobody had used showed the true value.

**Our own runner read as the BIOS.** Before each test our runner puts the console into one state, so that tests can be compared. The first draft of this page then read that state and called it the BIOS's: a DMA address, a timer's target, nine registers in two thousand logs that were a few readings repeated. The runner's source had it all. **Before you call a value the console's, look who wrote it last** (findings Y3, Y9, Y11).

**Two consoles with one name.** The first page said "the SCPH-1001 has the old GPU", from one unit. The second one has the new GPU (finding Y2). Write down the unit, not the model.

**A PAL difference that was a register.** The SCPH-7502 read the SPU more slowly than the other consoles from one day on, and we put it down to the European kernel. Its own older logs had the usual values (finding Y4).

**A console that had become faster.** One session's CD reads were shorter than the day before. An earlier test had left its own COM_DELAY behind (finding Y3). That was before our runner put them back.

**Rows that timed the cache.** `exp1-trains` has unrolled rows of 128 stores with no-ops between them. From eight no-ops on, a row is longer than the 4 KB instruction cache, and the time per store climbs from 18 to 58. Those rows time the fetching of code, not the port (finding Y7).

**A recovery that seemed to block the whole bus.** One cell of a table was one cycle a turn longer at COM0 = 15. It took a second test with eight loops to see that the SPU was waiting for itself (finding Y6).

**The upper half of RAM_SIZE.** `machine-id` prints 32 bits, 80010B88h in one log and 24840B88h in an older one of the same console. Only the lower half is the register's; the upper changed with the build of the test (findings Y1 and 32 of [the CPU chapter](cpu.md)).

## Against other emulators

What two emulators do differently from the consoles, read in their source, **by reading, not run**. Only points of this chapter.


| Where | PCSX-Redux (commit bcf5b3ea403926dd17688ab152bd28d552cd4efc) | DuckStation (commit b09d761f37907686ed7598c05eefd361e4cc29f0) | Consoles |
|---|---|---|---|
| Parts by console | PRID 2 and GPU version 2, whatever the BIOS | the same | findings Y1, Y2 |
| Start of the memory control registers | 0 until the BIOS or the program writes them | finding Y3's values from the start, with RAM_SIZE 00000B88h | Y3 |
| Time of a slow region | none: every read costs the same | nocash's formula, for the ROM, the CD, the SPU and Expansion 1; a read of Expansion 2 or 3 costs nothing | finding 59 of the CPU chapter |
| Wait behind a slow read | none | none: the time is in the access itself, so another region's read pays nothing and the same region's next read waits for nothing | Y6 |
| An access to a delay register | no wait | no wait | Y5 |
| Stores to Expansion 1 | no time | no time | Y7 |
| DMA registers at the start | DPCR and the rest 0 until the BIOS writes | DPCR 07654321h | Y10 |

Both read FFh from an empty Expansion 1, as the consoles do.
