# Everything together

How the parts of the console work on each other: which clock each of them runs on, who holds the bus and who has to wait, what happens in one frame of a game and of a film, what a program finds when it starts, and where a mistake in one part shows up as a wrong number in another. The nine other chapters take one part each. This page is for what lies between them. Read it first if you want to build or repair an emulator. Come back to it when two parts meet and nothing fits.

**Nothing was measured for this page.** Every number in it stands in another chapter, and the link behind the sentence leads to the finding. A link such as {:cpu 22} leads to that finding of the CPU chapter, and {:dma M41} to one of the DMA chapter's second half, the film decoder. The tests, the logs and the exceptions are there. Where a page like this one and the finding say different things, the finding is right.

**Who wrote it and who checked it.** An AI wrote this page from the nine finished chapters. No human has checked it. A second AI, which had seen none of the work, read every part against the findings it cites and found eighteen real faults. All were corrected. It then read the corrected page and found five more, two of them in texts that it had proposed itself. Those are corrected too, and it has read the last changes as well. A program checks that each finding named here exists, that each number stands in a finding named in the same sentence or table row, that the sums come out, and that the links lead somewhere (`node together/check.js`). It can't check whether a sentence says the right thing about its number, and it doesn't see a wrong small number that happens to stand elsewhere in the same finding. Those were read by eye, T1 to T5 by the second AI and the rest by the writer.

**Sums of our own are marked.** The two timelines, {:T 17} and {:T 19}, are examples. We put them together from pieces that were measured one by one, on different days and by different tests. No log shows such a frame.

`together.json` holds the same for programs to read: each part of the page with the findings it rests on, and each sum with its formula.

## The parts, in plain words

- **CPU:** the processor. It runs the game's program, one instruction after another. Code that it has just run lies in a small fast memory inside it, the **cache**.
- **GTE:** a calculator for 3D beside the CPU. It works out where the corners of a scene come to lie on the screen.
- **DMA:** a copying machine. It moves blocks of data between the main memory and the other parts, so that the CPU doesn't have to. It has one channel for each job: DMA0 and DMA1 to and from the film decoder, DMA2 to the GPU and back, DMA3 from the CD, DMA4 to the sound chip and back, and DMA6 to clear lists in memory.
- **GPU:** the chip that draws. It keeps the picture in a memory of its own, VRAM, and sends it to the television.
- **SPU:** the sound chip. It plays many voices at once from a memory of its own.
- **MDEC:** the film decoder. It does the second half of the unpacking: it turns the numbers that the CPU has taken out of the film's data into pixels, block by block.
- **BIOS:** the program in the console's own ROM. It runs first after the power comes on, shows the logo and starts the game.
- **VBlank:** the short pause between two pictures, while the television goes back to the top. Games use it as their clock.

A few words more. A **register** is a small numbered place in a chip through which the program gives orders and reads answers. The CPU has some of its own, for the numbers that it is working on. A **load** reads something from memory or from a register, a **store** writes it. The **bus** is the road on which nearly all of that travels. An **interrupt** is a chip's call to the CPU: leave your program for a moment and look at me.

## What an emulator should do

These are the rules that no single part can keep alone. Each chapter has its own list for the part itself.

1. **Count everything in CPU cycles,** and derive the picture from it by a ratio: 65/41, or 432/275 for the PAL console. {time 3; time 5} On a console with two crystals let the two drift. {time 52}
2. **Keep the sound chip locked to the CPU, at 768 cycles a sample.** Give it a new place against the memory refresh at each start. {spu 25}
3. **Let the CD drive run free.** Its answers have a floor and a long tail, and no fixed place against anything else. {cd 2; cd 3}
4. **Have one bus.** The CPU's reads, its waiting stores, the fills of its cache, each DMA block and the refresh take turns on it. {cpu 53; cpu 54; dma D44; dma D45}
5. **Don't stop the CPU for a DMA.** Stop its next read that leaves the chip's core, on-chip registers included, and let code in the cache run on. {dma D40; dma D44}
6. **Decide who gets the bus again before every DMA block,** and only among those that ask at that moment. {dma D42}
7. **Lose what the consoles lose.** Most buffers here don't make the sender wait. A word too many is gone, or an older one is. {gpu 17; spu 1; dma M58}
8. **"Done" is said by one side only.** DMA4 is done before the sound memory has the last halfwords, and a CPU store is done before the bus has seen it. {spu 8; cpu 16}
9. **Raise the interrupt at its cause, and let the status follow.** SPUSTAT shows it up to a sample later. {spu 55}
10. **Let state survive.** A program starts on what the last one left in the chips, and a short time without power doesn't clear them. {system Y11; gpu 73; spu 59}
11. **Make the draws of a start new at each start,** and nothing else: the timers of one console read the same to the cycle in twelve starts. {system Y12; spu 25; spu 61}
12. **Compare with a console's spread where there is one, and to the cycle where there is none.** {T 27}

## Contents

{contents}

## Conventions

- **Cycles** are CPU cycles. 1 ms has 33,869 of them. {cd conventions}
- **A frame** is an NTSC one of 566,107.5 cycles if nothing else is said. {time 3}
- **Warm** code is in the instruction cache, **cold** code is a miss on every line, **uncached** code runs through KSEG1. {cpu conventions}
- **Old GPU** is the one of the SCPH-1000 and of our first SCPH-1001. The second SCPH-1001 has the new one, so the model number doesn't tell. {system Y2}
- **On-chip registers** are I_STAT, I_MASK, the timers, DMA, GPUSTAT, the MDEC's status and the ports'. **Slow regions** are the CD, the SPU, the BIOS ROM and the expansion regions. {cpu conventions}
- **Our sum** marks a number that no chapter prints. Its formula stands beside it or in `together.json`.
- Names of tests are folders in `hwtests/`. `gtebr` and `c001` are none: they are lists of short pieces of code that one host program runs, in `generated/`. {gte conventions}

## The clocks

### T1. Four clocks, and what hangs on which

**Nearly everything counts the CPU's clock. The picture has its own, which on the later consoles is cut from the same crystal. The CD drive's controller has a third, and the disc under its head is the slowest clock of all.** Everything below is in CPU cycles.

| Part | Its step | Hangs on | Finding |
|---|---|---|---|
| CPU, GTE, the bus | 1 cycle | the CPU's clock, 33.8688 MHz by name | {cpu conventions; gte 64} |
| Memory refresh | every 256 cycles, 5 long | the CPU's clock | {cpu 22} |
| Sound | 768 cycles a sample, 24 for each voice in it | the CPU's clock, with no drift | {spu 25; spu 54} |
| Pads and cards | the baud timer, which runs all the time | the CPU's clock | {io 1} |
| Serial port | its timer field counts down once a cycle, from BAUD / 2 | the CPU's clock | {io 15} |
| Timer 2 on clock / 8 | a divider that no write restarts | the CPU's clock | {time 44} |
| MDEC | 512 cycles a block | the CPU's clock | {dma M41} |
| Picture | 3,412.5 video clocks a line in NTSC mode, 3,405 in PAL mode | the video clock: 65 to 41 cycles, 432 to 275 on the PAL SCPH-7502 | {time 3; time 5} |
| Timer 0 on dots | 426 dots a line at 320 wide in either mode | the video clock, started anew on each line | {time 8} |
| CD controller | waits that it counts itself | about 4.00 MHz of its own on the SCPH-1000, 1001 and 5000; not read directly on the later boards | {cd 3; cd Open} |
| Disc | one sector in 451,584 cycles at 1x, 225,792 at 2x | the drive's motor, held to that mean | {cd 10; cd conventions} |

The drawing of the GPU is counted in CPU cycles in all tests. It is still not free of the picture: on the new GPU it stops for each line that is shown ({:T 11}).

**A PAL picture needs no PAL console.** Any of our consoles that shows PAL mode has 314 lines of 3,405 video clocks. But an NTSC console then shows 50.22 frames a second, and the PAL console 49.76, because the ratio is another. {time 5}

### T2. What drifts against what

**On a console with one crystal the picture and the CPU keep step for ever. On one with two they slide past each other, by some hundreds of cycles in a second. The drive slides against both on every console with its own oscillator.**

- **CPU and sound: never.** A sample is exactly 768 cycles, and in 958 of 997 sessions its place against the refresh stayed the same through every program. {spu 25}
- **CPU and picture, one crystal** (SCPH-7001, 7501, 101): a frame is 566,107.5 cycles to a hundredth, and the two clocks repeat their pattern every 41 cycles. {time 52; time conventions}
- **CPU and picture, two crystals** (SCPH-1001 and one SCPH-5501): the frame is 25.8 and 14.4 ppm longer. On the SCPH-1001 that is some 870 cycles a second. {time 52}
- **CPU and drive.** The four old drives we read had 4.002, 4.026, 4.011 and 4.004 MHz, two SCPH-1001 among them. An emulator that derives such a drive from the CPU keeps a fixed place between the two that the console doesn't have. {cd 3}
- **Two consoles on a cable** differ too: an SCPH-5501 ran 36 ppm faster than an SCPH-7501. {time 52}

So a loop that waits for VBlank and then for a sound sample meets a new pair of places each time. A test that wants the same place again has to wait for it ({:T 28}).

### T3. What is new at every start

**A console isn't quite the same machine after each power-on. A few places between its clocks are drawn anew, and most of them stay as they are until the next start.** The CPU's own first cycles aren't among them.

| What is drawn | How far apart | How long it stays | Finding |
|---|---|---|---|
| The sound sample against the memory refresh | anywhere in 0 to 255 cycles | until a reset | {spu 25} |
| The two-sample grid on which the SPU looks at Key On, against the capture ring | one of two places | until a transfer type is held that moves the ring | {spu 23; spu 61} |
| Where the GPU stands in its line | one of at least four places, 330 to 570 cycles from the first to the last | until a GP1(00h) starts the picture anew | {system Y12; time 48} |
| Where a held head turns back after a seek: at the target + 2 sectors, or at the target | after about one spin-up in eight the second | until the disc stops | {cd 47} |
| The time a spin-up takes | steps of a disc turn, 4.28M cycles at the start of the disc | each spin-up | {cd 32} |

**What isn't drawn:** the timers read 2635h, 2651h and 266Dh at the cartridge's first look after power-on, on three consoles, and on one of them in all twelve starts. {system Y10; system Y12}

### T4. The refresh is under everything

**Every 256 cycles main memory is busy with itself for a moment. Whoever comes then has to wait, and each part shows another number for the same event.** So a cost that seems to change between 6 and 10 can be one thing.

| Who meets it | Costs | Finding |
|---|---|---|
| A single read of RAM | up to 6 cycles | {cpu 22} |
| A row of loads | 2 to 6 | {cpu 26} |
| A row of cache fills | 4 | {cpu 26} |
| A row of stores | up to 10, since the row is cut and has to start again | {cpu 24} |
| A DMA block | 10 | {dma D45} |
| A read of I_STAT on an idle bus | nothing | {cpu 23} |
| Two stores that would just miss each other | 3 cycles less, 19 for 22: the refresh holds the first one until the second has joined it | {cpu 25} |

Long transfers lose 10 cycles in 256 to it, 4%. {dma D45}

### T5. A ruler: how long things take

**From the shortest to the longest, so that you see which waits can matter to which.** A CPU that waits for a sector could have run some two hundred thousand instructions.

| What | Cycles | Finding |
|---|---|---|
| An instruction from the cache | 1 | {cpu 53} |
| A read from RAM holds the bus | 6 | {cpu 53} |
| A GTE command, RTPS | 15 | {gte 64} |
| A read of a sound register holds the bus | 19 | {cpu 29} |
| An instruction from the BIOS ROM | 26 | {cpu 62} |
| A flat triangle with legs of 16 in a list, new GPU | 105.8 | {gpu 20} |
| A block of the MDEC | 512 | {dma M41} |
| A sample of sound | 768 | {spu 25} |
| A 16-word block of DMA4 | 1,109 to 1,155 by the bus setting | {spu 69} |
| A byte to a pad, and its /ACK | 1,712 to 1,767 behind a digital pad's first byte | {io 2} |
| A line of the picture | 2,152.5 | {time 3} |
| A 256x256 fill in the blanking | 5,446 | {gpu 86} |
| A sector from the CD by DMA3, 512 words | 12,592 to 12,675 | {dma D55} |
| A memory card fetching a frame | 32,288 to 32,570 on most cards | {io 20} |
| The drive's answer to Getstat | near 40,000 in the mean | {cd 2} |
| The vertical blanking, 23 lines | 49,507.5 | {time 57} |
| A sector at 2x | 225,792 | {cd conventions} |
| A frame | 566,107.5 | {time 3} |
| 320 macroblocks of a film picture | 983,544 to 983,584 | {dma M41} |
| Pause at 2x, leaving a film | 4.09M | {cd 62} |

## The bus: who holds it, who waits

### T6. One bus, and who holds it for how long

**All parts share one road to memory. The CPU leaves it free as long as its code is in the cache and it touches only the registers inside its own core and the scratchpad, a small memory beside the cache. For everything else it has to wait its turn, and so do the others.**

| Who | Holds the bus for | Who can get in between | Finding |
|---|---|---|---|
| A CPU read | 4 cycles for an on-chip register, 6 for RAM, 19 for the SPU | nobody | {cpu 53} |
| A CPU store to RAM | 6, and 2 more for each that joins in the same 1 KB | a read that isn't in the same 64 bytes goes before those still waiting | {cpu 16; cpu 17; cpu 18} |
| A cache line's fill | the line's length: four cold instructions take 9 cycles, warm ones 4 | the code runs on beside it, a jump waits for the line's end | {cpu 11; cpu 54} |
| Uncached code | 6 an instruction | its own loads and stores, the refresh, and a DMA's blocks | {cpu 55; dma D41} |
| DMA0, DMA1, DMA6 | W + 7 or W + 8 for a block of W words | one access of the CPU, or another channel | {dma D44} |
| DMA2 | W + 10: 26 for a block of 16 | the same; it doesn't ask right behind its own block | {dma D44; dma D42} |
| DMA3 without chopping | all of its transfer, about 790 for 32 words | nobody | {cd 66; dma D55} |
| DMA4 | as long as the sound chip's bus needs: 137 cycles for a block of 16, at one setting | other channels and the CPU, between its blocks | {dma D44; spu 10} |
| The refresh | 5 in 256 | nobody | {cpu 22} |

**An on-chip register is on the road too.** During a DMA block a read of Timer 2, I_STAT, DPCR or GPUSTAT waits like a read of RAM. {dma D44} So a loop that reads a timer beside a DMA shows the DMA's blocks as well as the timer.

### T7. The CPU beside a DMA

**While the DMA copies data, the program doesn't stop. It stops only when it wants to read something from outside the CPU's core, and then it waits until the DMA lets go of the road.** With luck a few reads slip in before the DMA has begun.

- **At the start.** With code from the cache DMA3 begins about four instructions behind its CHCR store, seen on one console, an SCPH-7001: a timer read 0 to 3 no-ops behind it gets through, a load from RAM never does. Uncached code never gets in. {cd 66} With DMA6 only a timer read 0 or 1 no-ops behind gets through, seen on two consoles. {dma D40}
- **Registers written just too late still count.** MADR and BCR are taken when the transfer begins, so a store up to three no-ops behind an OTC's start still changes it. {dma D52}
- **During it.** Code from the cache costs nothing extra. The first read waits for the end: N + 16 cycles behind the start when DMA6 clears N words. {dma D40}
- **Between two blocks** one access of the CPU gets through. {dma D44} So the size of the blocks decides how long the CPU can stand still.
- **What it costs the CPU.** A step of two loads and a store takes 22.27 cycles alone and 60.01 to 60.44 beside an upload to the GPU. {dma D41}
- **What it costs the DMA.** The same upload of 8,192 words takes 14,007 to 14,179 cycles beside a CPU that only polls, 15,282 to 15,398 beside a row of stores, and 18,857 to 19,285 beside reads of SPUSTAT. {dma D41}
- **DMA4 doesn't care.** It waits for the sound chip anyway. Loads, stores and arithmetic beside it don't move its end; reads of SPUSTAT do. {spu 10}

No rule yet says what one single access costs a DMA. {dma Open}

### T8. DMA beside DMA

**When two channels of the DMA have work at the same time, they take turns, block by block. Which goes first is set by a number, but the number counts only when both ask at the same moment, and a channel with a slow chip behind it hardly ever asks.** The numbers stand in the register DPCR.

- **The rule.** The lowest number goes first, and at equal numbers the channel whose last block is longest ago. {dma D42}
- **Who doesn't ask.** DMA2 and DMA4 don't ask right behind their own block, for about 4 cycles in DMA2's case, so a waiting channel gets in even with a worse number. DMA0 asks again at once. {dma D42}
- **The slow device sets the pace, not the priority.** A 16-word block of DMA4 comes about every 1,110 cycles at the BIOS's setting, and in between the bus is free. {spu 69}
- **DMA3 is the one that shuts the others out.** A sector of 512 words without chopping keeps the bus for 12,592 to 12,675 cycles, and for 35,048 to 35,128 with a slower setting of the CD's bus. DMA0 and DMA1 stand still for that time, and nothing hangs. {dma D55} Meanwhile the MDEC decodes on for about half a macroblock and then waits. {dma M55}
- **Chopping gives it back.** In an upload to the GPU each piece costs its words, the window for the CPU, and 6 or 7 cycles on top, up to 15 for pieces of 32 words and more. {dma D48} A chopped DMA3 lets a timer read in after 37 or 205 cycles, by its setting. {cd 66} How long a chopped sector then takes in all, no chapter says.
- **One interrupt for two ends.** I_STAT bit 3 follows the rise of DICR bit 31. A second channel that ends while bit 31 is up gives no interrupt of its own. {dma D51}

### T9. Slow devices: a register decides how long the bus stands

**How long a read of the CD, the sound chip, the ROM or a cartridge takes is written in a register for each of them. A program can change it, and the next program finds it changed.**

- **At the BIOS's settings** a read of 1, 2 or 4 bytes takes 8, 14 or 26 cycles from the ROM, 9, 15 or 27 from the CD, and 19, 19 or 39 from the SPU. {cpu 59}
- **COM0 and COM2, two fields of COM_DELAY, lengthen only what follows a bus cycle:** the next one of the same read, or the wait before the next read. COM3 is a lower limit for the access time that stands in bits 4 to 7 of the region's own register, if bit 11 there is set. {cpu 30; cpu 59}
- **The wait belongs to the region.** Reads of the CD, the ROM or a timer fit into the recovery time of the SPU. {system Y6}
- **Registers that aren't slow can wait as well.** A store to CD_DELAY, SPU_DELAY or COM_DELAY waits out the floating time of the read before it, but only if that read was from a region whose register has bit 10 set. {system Y5} Of the BIOS's values the ROM's has it; the CD's and the SPU's don't. {system Y3}
- **The same setting changes other chapters' numbers.** With 220931E1h in place of 200931E1h in the SPU's register, a 16-word block of DMA4 takes 1,152 to 1,155 cycles, not 1,109 or 1,110. {spu 69} With 220931E1h a DMA reads sound memory cleanly. With 200931E1h, the BIOS's value, each block of a read begins with a wrong halfword. {spu 9}

### T10. Who waits for whom

**The question to ask at every joint: if the other side isn't ready, does this side wait, or does something get lost?** This side waits:

| Who | Waits for | How long | Finding |
|---|---|---|---|
| A CPU read | a DMA block | to its end | {dma D44} |
| The sixth RAM store in a row | a place in the queue | until one is out | {cpu 16} |
| A CPU read | an older store in the same 64 bytes | until it is written | {cpu 18} |
| MFC2, CFC2, SWC2, the next GTE command | the running command | to its end; one that comes exactly a cycle early goes through | {gte 49} |
| LWC2 from RAM | its own word | about six cycles, and nothing runs beside it | {gte 10} |
| A DMA0 or DMA1 block | the MDEC's request | until the buffer is empty, or 32 words are ready | {dma M58; dma M61} |
| A command to the drive | the acknowledge of the interrupt before | until it is given | {cd 9} |
| The drive's second answer | the acknowledge of the first one | it comes 0.16 to 5.7 ms after a late acknowledge | {cd 44} |
| A sector that is due | the acknowledge of a command's answer | its INT1 comes some 16,000 cycles behind that answer, if the acknowledge comes at once | {cd 12} |
| A transfer with its channel switched off in DPCR | the enable | for ever, if none comes | {dma D50} |
| The host | a memory card's fetch | 32,288 to 32,570 cycles on most cards, 57,178 to 57,426 on one | {io 20} |

### T11. Where nobody waits

**Here one side runs on, and data are lost, or a picture takes longer. An emulator that makes the sender wait hides these faults, and one that loses at another place invents new ones.**

| Joint | What is lost | Safe | Finding |
|---|---|---|---|
| CPU or DMA2 list to the GPU's FIFO | the FIFO holds 16 words; one too many overwrites the oldest | up to 18 behind a rectangle, fill or copy, 16 behind a quad | {gpu 17; gpu 49} |
| DMA2 upload in blocks of 32 or 64 words | at 2.9 to 10.4% of the starts words are gone | blocks of 8 or 16 | {gpu 90} |
| DMA2 download in blocks over 16 words | the DMA overtakes the GPU's buffer of 64 words and gets old ones | blocks of 16 | {gpu 89} |
| A polygon or line stored 3 cycles behind an upload's last word | its first parameter | a longer gap; on the old GPU 2 to 4 no-ops weren't always enough | {gpu 82; gpu Open} |
| CPU to the sound FIFO | everything past 32 halfwords | 32 at a time | {spu 1} |
| Stop right behind DMA4's end | most of the last 32 halfwords: 4 to 8 land | wait until SPUSTAT bit 7 has been 0, or for 2,100 cycles if it never is, and then until it is 1 | {spu 8; spu 41} |
| DMA0 to the MDEC | words of a block that doesn't fit into its 32 places; the command then hangs | sizes that divide 32 | {dma M58} |
| A store right behind the MDEC's reset | the store, if it comes less than 7 cycles after | 7 cycles | {dma M49} |
| A decode command right behind a table | the command, if it reaches the MDEC less than 4 cycles behind the table's last word. From the cache that can be one stored up to 7 no-ops later, since the table's end still waits in the CPU's queue, and a few more if its code isn't cached | with 12 no-ops or more no row shows it lost | {dma M53} |
| A command right behind one that holds nothing but padding | the command and what follows it, for about 260 cycles | 272 cycles later both were taken | {dma M56} |
| DMA1 in blocks over 32 words | it reads what isn't there yet | 32 at most | {dma M61} |
| A film's sound sector that arrives while the one before still plays | that sector | sound sectors no closer on the disc than they play | {spu 39} |
| Sectors that nobody takes | the ones between the slot after the last read and the newest | the buffer has eight slots | {cd 14} |
| A ReadS written over an unanswered Setmode | the ReadS, in 3 of 9 such trials | wait for the answer | {cd 64} |

**To the picture the new GPU loses time.** At the start of a shown line a drawing is held for 74 to 103 cycles, a large flat one for up to 120. {gpu 29} The old GPU pays about 41 cycles at each line's start, in the blanking as well, and nothing more for the picture. {gpu 28; gpu 29} Switching the display off doesn't free the new GPU of it. {gpu 91}

### T12. From an event to the program's handler

**When something happens, say the picture ends or a sector has been read, the chip in question calls the CPU. That call, the interrupt, passes three stations: the chip that raises it, the register that collects them, and the CPU. Each can be late by itself.**

1. **The chip.** VBlank is raised on the line where the picture ends, once, and moving that line while it is on raises no second one. {time 54} For a voice the SPU's goes up at that voice's turn in the sample {spu 54}, and the voice reads its block 6 source samples before you hear it. {spu 19} DMA raises one only when DICR bit 31 rises. {dma D51} The drive holds the next one back until the one before is acknowledged, be it a second answer or a sector. {cd 44; cd 12}
2. **The register, I_STAT.** Its bit 9, the sound chip's, comes at once, SPUSTAT bit 6 up to a sample later, and it still shows an interrupt for as long after the acknowledge. {spu 55} The CD's flag register can be read half set on early consoles: INT1 for INT3. {cd 18} And a read of I_STAT during a DMA block waits for the block. {dma D44}
3. **The CPU.** If the interrupt is already waiting, 3 more one-cycle instructions run behind the store to I_MASK that lets it in, when that store is in the cache, and 1 to 4 when its line is being filled. {cpu 63}

Not measured: how long a new interrupt takes from I_STAT to the handler {cpu Open}, and IRQ7's own delay. {io Open}

**The upper half of a 32-bit read of I_MASK isn't part of the register.** It is the last word read from RAM, so it changes with the code around the read. {cpu 32}

## One frame of a game

### T13. The frame around it: from one VBlank to the next

**Between two pictures there is a pause, less than a tenth of the frame. Its beginning raises an interrupt, its end raises none.**

- VBlank begins on line Y2 of GP1(07h) and ends on line Y1. IRQ0 comes at the beginning only. {time 54}
- With the usual range, 16 to 256, it lasts 23 lines, 49,507.5 cycles of the frame's 566,107.5. {time 57; time 3} That is {=100*49507.5/566107.5|8.7}% of it (our sum).
- In 480i the fields take turns: 263 lines, then 262. {time 6}
- GP1(00h) starts the picture anew: the next VBlank comes 257 lines later, and one is raised at once if the picture was being shown. {time 48}

### T14. The pads and cards

**Reading a pad takes few instructions and much waiting. A memory card's fetch takes most of the time that the blanking lasts.**

- A byte takes 1,088 cycles on the wire at the usual rate {io 1}, and the program sees a digital pad's /ACK 1,712 to 1,767 cycles after the write. A DualShock's comes at one of two places about 230 cycles apart. {io 2}
- /ACK stays low for 42 to 104 cycles only. Look at the latch, JOY_STAT bit 9, not at the level. {io 3; io conventions}
- A Sony card sends byte 7 of a read on time and holds back its /ACK for 32,288 to 32,570 cycles, one card for 57,178 to 57,426, longer than the whole blanking. {io 20; time 57} It acknowledges a data byte 1,509 cycles after the write in the mean, that slower card 1,563. {io 4}
- Behind a good write the one Sony card that we tried, on one console, was deaf for almost 10 ms, more than half a frame. {io 22; time 3}
- A card whose read was cut short most likely answers into the next pad poll: both share one data line, and the times fit. {io Open; io cost}

### T15. The CPU and the GTE

**The GTE, the calculator for 3D, works beside the CPU. A program that gives it a task and goes on with other work gets that time for nothing. What costs time is moving the numbers in and out.**

- RTPT, three corners at once, takes 23 cycles, RTPS 15, NCLIP 8, AVSZ3 5, a lit corner by NCDS 19. {gte 64}
- LWC2 from RAM costs about six cycles whatever stands behind it, and nothing runs beside it. From the scratchpad it costs nothing extra. {gte 10} A plain load from RAM costs 2.02 if nobody needs the value. {cpu 2}
- A written register shows its new value two instructions later, one if the code isn't cached. {gte 52} A running command reads some of its inputs late, so a write that is too early changes the result of the command before it. {gte 48}
- Code decides as much as data. 2,048 no-ops take 2,066 cycles warm, 4,716 cold and 12,580 uncached. {cpu 33} `strlen` in the BIOS ROM takes 109.7 cycles a character. {cpu 62}
- Stores of a finished primitive go out at 2 cycles each while they stay in the same 1 KB. {cpu 16}

### T16. The list, the drawing, the sound and the disc

**Four things run at once now. The DMA walks through the list of things to draw, the GPU draws them, the sound chip plays, and the drive brings the next sector when the disc has come round, not when the program wants it.**

- **The ordering table.** DMA6 clears N words in about N + 16 cycles, plus the refreshes and the rows of memory: 1,100 to 1,110 for 1,024 words. {dma D40}
- **The list.** In a list a primitive costs about the longer of two times: its own drawing, or its set-up plus 17 to 27 cycles for its packet. {gpu 20} DMA2 sends a node's words without looking at the FIFO. Behind a fill, nodes of up to 18 words arrive whole. {gpu 49}
- **Is it done?** GPUSTAT bit 28 says that no complete command waits, bit 26 that nothing is being drawn. {gpu 83}
- **The sound.** A Key On is looked at every second sample, and the voice sounds 7.0 to 9.0 samples after the write. {spu 23; spu 26} Each other SPU store that still waits in the CPU's queue in front of it moves it back by about 8 cycles, and that can decide whether two voices start together. {spu 60} New sound data by DMA4 come at about 1,110 cycles for 16 words {spu 69}, and the last of them land up to about 2,000 cycles after CHCR says done. {spu rules}
- **The next sector.** At 2x it comes every 225,792 cycles in the mean. A single interval varies with a standard deviation of 8,640 cycles, but the errors don't add up. {cd conventions; cd 10} A Getstat written less than about 46,000 cycles before a sector is due mostly loses the race: the sector's INT1 comes first. {cd 11} If the answer comes first and the sector is due by then, the INT1 follows some 16,000 cycles behind the answer, provided that the answer is acknowledged at once. {cd 12}

### T17. An example: one frame, added up

**This frame is made up. No log shows it. It puts measured pieces side by side to show which part fills a frame and which doesn't.** NTSC, {!320x240}, new GPU, {!1,000} flat triangles with legs of {!16}, a digital pad read with {!5} bytes, CD at 2x. There are two lists and two pictures in memory: the GPU draws the list that the CPU built in the frame before, into the picture that isn't shown.

| When | Who works | What | Cycles | From |
|---|---|---|---|---|
| 0 | GPU | VBlank begins, IRQ0 | | {time 54} |
| at once | CPU | the pad: {!4} bytes with an /ACK of about {!1,740} each, the fifth without one, about {!1,430} to its flag | {=4*1740+1430|8,390|4;1740;1430} (our sum), nearly all of it waiting, the program's own pauses not counted | {io 2; io rules} |
| beside it | GPU | clears 320x240: 16 + H * (5 + W/16) with H = {!240}, W = {!320} | {=16+240*(5+320/16)|6,016|240;320} (our sum) | {gpu 73} |
| then | DMA6 | an ordering table of 1,024 words | 1,100 to 1,110 | {dma D40} |
| then | GTE | {!1,000} times RTPT, NCLIP and AVSZ3: 23 + 8 + 5 | {=1000*(23+8+5)|36,000|1000} (our sum), without the loads | {gte 64} |
| with it | CPU | {!6} words a triangle by LWC2 from RAM, about {!6} cycles each | {=1000*6*6|36,000|1000;6} (our sum) | {gte 10} |
| at 49,507.5 | GPU | VBlank ends, the picture begins | | {time 57} |
| beside the CPU | DMA2, GPU | the list of the frame before: {!1,000} times 105.8 | {=1000*105.8|105,800|1000} (our sum) in the blanking; in the picture a long flat polygon takes 6.1 to 6.3% more | {gpu 20; gpu 27} |
| all the time | SPU | a sample every 768 cycles | {=566107.5/768|737} samples a frame (our sum) | {spu 25; time 3} |
| when the disc says so | DMA3 | a sector of 512 words every 225,792 cycles | {=566107.5/225792|2.5} a frame (our sum), each 12,592 to 12,675 on the bus | {time 3; cd conventions; dma D55} |
| at 566,107.5 | GPU | the next VBlank | | {time 3} |

What it teaches: the transforms and the drawing of a thousand small triangles would take {=100*(36000+36000+105800)/566107.5|31|36000;105800}% of the frame if they ran one after the other (our sum), and they can run side by side, because the GPU draws the list of the frame before. If the loads and the commands take turns, this frame's own list is complete after {=8390+1110+36000+36000|81,500|8390;36000} cycles (our sum), and only then can it be sent. {dma D40; gte 64; gte 10} How much the loads slow down beside a list, no chapter says. The game's own code, its loads, its stores and its cold lines come on top, and this table leaves them out. The disc takes {=100*(566107.5/225792)*12675/566107.5|5.6}% of the bus, and {=100*(566107.5/225792)*35128/566107.5|15.6}% on the third console of {:dma D55}, whose CD bus was set slower (our sums). {dma D55; cd conventions; time 3} The drawing ends when the GPU is done, not when the CPU or DMA2 is: GPUSTAT bit 26 tells. {gpu 83}

## One frame of a film

### T18. The chain, and where each link can break

**A film lies on the disc as a row of packed pictures. Each of them passes through five hands: the drive reads it, the CPU or the DMA fetches it, the MDEC unpacks it, the memory holds it, and the GPU shows it. Every joint has a small buffer, and each of them can run over or run dry.**

| Step | Moves | Buffer at the joint | What to keep to | Finding |
|---|---|---|---|---|
| Drive to RAM | a sector every 225,792 cycles at 2x | eight sectors | take each INT1; a sector left half read stays in front of the next until the data request is cleared | {cd conventions; cd 14; cd 58} |
| The film's sound | XA sectors come to the sound chip by its CD input, not through RAM | - | with the filter bit the host gets only the data sectors | {spu 65; cd 61} |
| The command word | CPU to MDEC | - | the first word can't come by DMA0 | {dma M63} |
| RAM to MDEC, DMA0 | halfwords of coefficients | 32 words | blocks that divide 32, and FE00h up to a multiple of 32 words | {dma M58; dma M47} |
| MDEC | 512 cycles a block, 3,072 a colour macroblock | about half a macroblock ahead | - | {dma M41; dma M55} |
| MDEC to RAM, DMA1 | 32 words at a time | what the last picture left stays in front | blocks up to 32; at 24 bpp not by the CPU | {dma M61; dma M62; dma M51} |
| RAM to VRAM, DMA2 | the picture | the GPU's 16 words | blocks of 16 | {gpu 90} |

- **One block too many hangs the next picture, not this one.** {dma M52} So look for the fault one picture earlier.
- **DMA3 may run beside the MDEC.** It was handed down that this hangs a console. Three consoles finished it in every order tried. {dma D55}
- **XA sound is heard before the next INT1,** at 1x by about 100,000 cycles (worked out, not timed). {cd 61} Its length is exact: one sector at 37,800 Hz keeps ADPBUSY up for 3,612,588 to 3,612,753 cycles, which is 4,704 samples of 768. {spu 39}
- **Leaving a film takes long.** The X-Files' own way out takes 4.09M cycles for the Pause at 2x, and the next sector comes 2.57 to 11.91M cycles after the ReadN. {cd 62}

### T19. An example: one film picture, added up

**This picture is made up as well. No log shows it.** {!320x240} at 15 bpp, {!20} times {!15} macroblocks, shown for {!4} VBlanks, CD at 2x, sectors by DMA3 without chopping.

| Who | What | Cycles | From |
|---|---|---|---|
| The time there is | {!4} frames of 566,107.5 | {=4*566107.5|2,264,430|4} (our sum) | {time 3} |
| Drive | sectors that pass in this time, the sound's among them | {=4*566107.5/225792|10.0|4} (our sum) | {time 3; cd conventions} |
| DMA3 | at most {!10} times 512 words, at 12,592 to 12,675; with the filter bit set the sound's sectors don't come this way | up to {=10*12675|126,750|10}, or {=10*35128|351,280|10} with the CD's bus set slower (our sums); the bus is shut for everybody else | {dma D55; cd 61} |
| MDEC | 3,072 x N + 420 for N = {!300} macroblocks | {=3072*300+420|922,020|300} or {=(3072*300+420)/566107.5|1.6|300} frames (our sums) | {dma M41; time 3} |
| DMA1 | {!38,400} words in blocks of 32, W + 8 each | {=38400/32*(32+8)|48,000|38400;32} (our sum) | {dma D44; dma M61} |
| DMA2 | the same words in blocks of 16; 4,096 words take 7,244 to 7,262 | about {=38400/4096*7262|68,081|38400} (our sum) in the blanking | {gpu 19} |

What it teaches: of the parts in this table the decoder takes longest. It needs more than one frame for a full picture, so a film of this size can't show a new one at each VBlank. A DMA3 that shuts the bus for 12,675 cycles stops the decoder too, once it is half a macroblock ahead. {dma D55; dma M55} Some {=922020/225792|4|922020} sectors pass while it decodes, so it ends up to about {=4*12675|50,700|4} cycles later than the table says (our sums). {dma D55; cd conventions} Two things have no row: DMA0's words, whose number depends on the film, and the CPU's work of unpacking the stream, for which no chapter has a time. The upload fills more than the whole blanking of 49,507.5 cycles. {gpu 19; time 57}

## The start

### T20. From the power to the game's first instruction

**The first ten thousand cycles are the same each time. After that the drive sets the pace, and it takes seconds.**

1. **Reset.** The timers begin to count the system clock from a common start, which we take for the reset. {system Y10}
2. **The BIOS writes the memory control registers.** They are the same nine on ten consoles, but for RAM_SIZE and for what an earlier program left. {system Y3} That is done before a cartridge gets its first look, at 9,781 cycles, before the shell {system Y10}, and on one console at the same cycle in all twelve starts. {system Y12}
3. **The BIOS's own code is slow:** 26 cycles for each instruction from the ROM. {cpu 62}
4. **The disc spins up.** From standstill to MotorOn's answer the SCPH-1001 takes 1.24 s, the SCPH-5000 1.55 s, the later ones 1.97 to 2.23 s. {cd 30}
5. **The drive changes speed.** Near the start of the disc a read sent up to 400 ms after such a Setmode is done about 0.7 s after it going to 2x, and about 0.62 s going to 1x. {cd 35}
6. **The game starts** on whatever stands in the registers then ({:T 21}, {:T 22}).

With no disc in, an Init is done in about 2.2 ms. {cd 56}

### T21. What a program finds

**The BIOS, the console's own program, runs first and leaves numbers in the chips' registers. An emulator that starts a game without it has to write them there itself. There are three sets of such numbers, for three moments: before the BIOS starts its shell (the menu), when our tests start, and when a game starts from a disc. They are easily taken for each other.**

| Register | Before the shell {system Y10} | At the start of our tests {system Y9} |
|---|---|---|
| DPCR | 07654321h | 08009899h |
| DICR | 00000000h | 00840000h |
| I_MASK | 0000h | 0000h |
| Timer modes | 1C00h | 1C00h |
| SPUCNT | - | C085h, on the SCPH-1000 C081h |
| 1F801DACh | - | 0004h |

The third set, what a game finds that the BIOS starts from a disc, hasn't been read. {system Open} The memory control values that go with both columns are listed in {:system Y3}. Some of the second column was written by our own runner, and the finding says which. {system Y9}

### T22. What is left over from before

**A program starts on what the program before it left. Some of it even survived 20 seconds without power.** Several of these we first took for the console's own behaviour:

| What stays | What it does to the next program | What clears it | Finding |
|---|---|---|---|
| GP0(03h) on the new GPU | all drawing slower, up to 15 cycles a row | GP0(03h) = 0, or the RESET button; GP1(00h) doesn't | {gpu 73} |
| COM_DELAY and CD_DELAY | each read of the CD and the SPU longer | writing the BIOS's values | {system Y3; system Y4; cpu 30} |
| GP1(06h), the picture's width, set by the loader | Timer 1's tick lies elsewhere in the line; bit 31 stays, so the distance between the two changes | setting it | {time 9; time 55} |
| A part of a step in the capture ring | no IRQ9 from the ring | holding Rep8 a sample at a time, up to seven times; on the two oldest models that wasn't always enough | {spu 59} |
| Silent voices that still loop, a big reverb preset | interrupts from nowhere | setting all 24 voices and the reverb's registers | {spu 21; spu 63; spu cost} |
| A voice's last two samples | the first samples of the next sound | nothing that we found; a first block with filter 0 hides it | {spu 53} |
| The MDEC's 32 input words | blocks that nobody sent | padding with FE00h; no reset does | {dma M47; dma rules} |
| Output that nobody took | the next picture pushed back | taking it | {dma M62} |
| An odd count of mono blocks | the next picture a block late | a reset, or a second odd command | {dma M59} |
| Sync bits of a timer on the old CPU | a new mode that doesn't take | for Timer 1 a write that goes back to the system clock outside HBlank; for all three, by the rule, 0000h twice, a line apart (not tested by itself) | {time 59} |
| Whether the drive answers GetlocL during a seek | INT3 or INT5 | a read turns it off, some restarts on | {cd 29} |
| A sector left half read | its rest comes out in front of the next | writing the data request 0, then 80h | {cd 58} |
| DMA addresses, sound registers | numbers that look like power-on values | - | {system Y11} |

After 20 seconds without power DMA4's address held the last test's number in eleven of twelve starts, and in the other one a number of our own runner's. RAM didn't keep its mark. An MDEC kept its tables and its input words as well. {system Y11} We haven't measured how long a console remembers that has nothing plugged in. {system Open}

## Traps

### T23. Wrong here, seen there

**When a test of one part fails, the fault is often in another. This table goes from what you see to where it was.** Each row happened to us, or is what the finding warns of.

| You see | In truth it was | Finding |
|---|---|---|
| **GPU:** every drawing 2 cycles a row slower since last night | words that an upload lost were read as commands, GP0(03h) among them | {gpu cost; gpu 73} |
| **GPU:** a "display off" time that changes with the place in the frame | the new GPU goes on fetching the picture | {gpu 91} |
| **GPU:** a ready bit that comes back too early in single rows | the probe's code wasn't in the cache | {gpu cost} |
| **GPU:** a wrong shape in a list | the FIFO was overrun by a long node | {gpu 49} |
| **Sound:** clicks at the ends of samples | the Stop came right behind DMA4's end | {spu 8} |
| **Sound:** half of the consoles give no IRQ from the capture ring | an earlier test left the ring between two steps | {spu 59} |
| **Sound:** an interrupt that comes too soon | SPUSTAT still showed the one before | {spu 55} |
| **MDEC:** hangs now and then, by where the code lies | the enables came less than 7 cycles behind the reset or not, by whether the code was in the cache | {dma M49; dma cost} |
| **MDEC:** loses a command stored up to 7 no-ops behind a table | the table's last words were still waiting in the CPU's store queue | {dma M53} |
| **MDEC:** the second picture hangs | the first one's data had a block too many | {dma M52} |
| **DMA:** priorities do nothing | the sound chip was so slow that the two channels never asked together | {dma D42; dma cost} |
| **DMA:** two old consoles seem to treat loads in quite another way | mostly the test, which looked too seldom and counted a turn with the bus free; a real 3 to 5% is left | {dma D43} |
| **Timers:** a frame of 566,108.23 cycles on every console with one crystal | the frame, and a 64th of the polling loop's own step | {time 3; time cost} |
| **Timers:** a frame of 1,287 lines | one read of Timer 1 that came out too low | {time 60; time cost} |
| **Timers:** bit 31 leads by another share of a line | another loader, with another GP1(06h) | {time cost; time 9} |
| **CPU:** a jump into I_STAT ends differently each time | the upper half is the last word read from RAM | {cpu 32; cpu 39} |
| **CPU:** a console hangs on one harmless load | the address lay past the region's window, a bus error | {cpu 60} |
| **GTE:** RTPS takes 20 cycles | the timed code and the routine that loads the registers shared cache lines | {gte cost; gte 64} |
| **Pads:** a pad answers 00h | most likely the card beside it, still busy with a read that was cut short | {io cost} |
| **Drive:** some consoles refuse GetlocL during a seek | the state the last program left | {cd 29} |
| **Drive:** Pauses and positions differ on one console | it had another kind of disc in | {cd 45; cd cost} |
| **Any:** the CD reads faster than yesterday | an earlier test's COM_DELAY | {system Y3; system cost} |
| **Any:** one console reads the CD and the SPU more slowly from one day on | another pair of values in CD_DELAY and COM_DELAY; who wrote it is open | {system Y4; system cost} |

## What cost us the most time

### T24. Five mistakes that came back

**Every chapter has its own stories. Read together, most of them are one of five.**

1. **We took a state for a trait.** A difference between consoles that held in run after run was what an earlier program had left: in the drive's GetlocL {cd 29}, in the sound chip's ring {spu 59}, in the GPU's waiting time {gpu 73}, in the DMA registers after power-on {system Y11}. What gave it away: two units of one model on opposite sides {spu cost}, a console that changed overnight {gpu cost}, a test that set the state itself {cd cost}.
2. **We measured our own loop.** The frame that was a share of the polling step {time 3}, the length of /ACK that was a count of instructions {io cost}, the upload that took one turn longer because the test looked too seldom {dma D43}. That many logs agree says that the loop is the same, not that the number is right. {time cost}
3. **The code wasn't where we thought.** Timed code that shared cache lines with its caller ran cold every time. It happened in the GPU's tests {gpu cost} and in the GTE's. {gte cost} In the expansion port's the timed rows were longer than the whole cache. {system cost} The header of a test can't tell you; the built program can.
4. **A test that couldn't show it.** Two channels that never ask together show no priority. {dma cost} Zeros in a matrix show no late read of a register. {gte cost} Very short blocks showed a race and not the rule. {dma M59; dma cost} "No effect" is a statement about the test first.
5. **A rule that fits everything and is wrong.** One free start value for each row hid a wrong table of the noise. {spu cost} The timers' rule fitted 583 rows with five dots on the wrong side. {time cost} One cost for a cache line came out right because two errors cancelled. {gpu cost} The first fell when all rows had to share one start value, the other two when they met inputs that they hadn't been made on.

A sixth is on the readers' side: right numbers under a wrong name. In more than a third of the drive's findings a fresh reader found that the text said something else than the test did. {cd cost} No script finds that, on this page either.

## In which order to build

### T25. The order we advise, and a test for each step

**This order is our advice, not a measurement. Build from the inside out: what everything else is timed with has to be right first.** A step is done when its tests print what the consoles printed. The logs of every console lie in `consoles/`.

| Step | What | Tests to run | Don't go on before |
|---|---|---|---|
| 1 | CPU, instructions and the load delay | `fuzz-cpu`, its last column only, the hash of the values | every hash is right in the 2,583 programs that don't read HI or LO before writing them; the other {=4096-2583|1,513} (our sum) of the 4,096 depend on what ran before. {cpu 56} The test has no jumps but the call and the return, no `mult` or `div` and no `lwl`, `lwr`, `swl` or `swr`: those need tests of their own {cpu 53} |
| 2 | Timer 2 on the system clock, because all other tests read it | `timer2-lap` | a lap is T + 2 {time 51} |
| 3 | Warm code: loads, store queue, on-chip registers | `load-use`, `pair-warm`, `wb-drain` | the pairs are exact but for a few in a thousand {cpu 2; cpu 16; cpu 53} |
| 4 | Cold code: line fills | `pair-cold`, `line-fill` | a cold line costs 9 and a warm one 4 {cpu 11; cpu 54} |
| 5 | The refresh | `refresh-io`, `refresh-store` | a read moves by 6, 5, 4 ... 1 over it, and a row of stores is cut {cpu 22; cpu 24} |
| 6 | Slow regions and their registers | `slow-read`, `exp1-read`, `mem-delay` | each setting gives its length {cpu 59; cpu 30} |
| 7 | GTE: results, then lengths | `fuzz-gte`, `gtebr`, `c001` and the lists behind it, `gte-latch-cached` | all bits by `fuzz-gte`, whose times are too coarse for the lengths; the 22 lengths by the lists; then the late reads, at least as late as `gte-latch-cached` has them {gte 64; gte 48} |
| 8 | The picture's clock, VBlank, Timers 0 and 1 | `pal-line`, `line-split`, `vblank-edge`, `gp1-reset`, `gpustat31`, `pal-dots`, `t1-vedges` | 263 lines of 2,152.5 cycles (`pal-line` itself prints 566,108.23 for the frame), bit 31 with the line, whole dots on Timer 0, and Timer 1's modes with VBlank {time 3; time 8; time 9; time 48; time 54; time 57} |
| 9 | Interrupts | `irq-unmask3` | 3 instructions warm, 2, 1, 4, 3 cold {cpu 63} |
| 10 | DMA: the start, DMA6, DICR | `dma-rates`, its OTC rows, and `dma-dicr-ack` | a read behind an OTC of N words comes back N + 16 cycles after the start, plus the refreshes and the rows of memory, and DICR's flags and bit 31 go as they should {dma D40; dma D51} |
| 11 | GPU: the pixels | `fuzz-gpu` | all 2,048 programs match {gpu 61} |
| 12 | GPU: FIFO, ready bits, then the drawing times | `fifo-burst`, `gpu-fifo-cpuover3`, `gpu-stat28`, `gpu-dmastream`, `gpu-shape-time` | words past the FIFO are lost at the same number, and bits 26 and 28 tell a lone drawing from two {gpu 17; gpu 20; gpu 71; gpu 75; gpu 83} |
| 13 | SPU: the voices bit for bit | `spu-adpcm`, `spu-envring`, `fuzz-spu`, `spu-noise`, `spu-reverb` | the capture ring holds the same samples, the noise the same steps, and the reverb's work area the same halfwords {spu 44; spu 47; spu 50; spu 64} |
| 14 | SPU: when things show, interrupts, DMA4 | `spu-latch`, `spu-koff2`, `spu-busy`, `spu-irqgap`, `spu-statx-tail`, `spu-dma` | SPUSTAT changes once a sample, Key On is taken at the same place, and each voice's interrupt comes at its turn {spu 8; spu 12; spu 23; spu 41; spu 54; spu 60} |
| 15 | MDEC: pictures, then time and buffers | `fuzz-mdec`, `mdec-time2`, `mdec-reset2`, `mdec-phgate6` | 512 cycles a block, and the old words come out behind a short command {dma M41; dma M45; dma M47; dma M49} |
| 16 | Pads and cards | `ack-per-device`, `pad-ack-hist`, `card-fetch2` | the flag and /ACK come where that accessory gives them {io 1; io 2; io 20} |
| 17 | CD: answers and sectors | `cd-ack-times`, `cd-int1-spread`, `cd-queue`, `cd-race` | floor and spread are those of a console {cd 2; cd 10; cd 11; cd 14} |
| 18 | CD: the head and the disc | `cd-seek-path6`, `cd-seek-phase`, `cd-speed`, `cd-init` | times fall into groups a turn apart {cd 23; cd 33; cd 35; cd 48} |
| 19 | Parts together | the DMA's blocks and priorities: `mdec-dma01`, `dma-tie6`, `dma-tie24p`, `gpu-dma-hold`; then `mdec-cddma`, `cd-dma3grid`, `dma-arb`, `cd-xa`, `cd-game-steps` | a held read comes back at the block's end, the right channel goes first, and whole sequences lie in the consoles' range {dma D42; dma D44; dma D55; cd 66; dma D41; cd 61; cd 68} |

### T26. Why in this order

**Every test uses the CPU to look at the clock, to start the part, and to wait until it is done. If the emulator's CPU takes the wrong time for those three, every number behind them is wrong too, and by an amount that changes with the code.** The three are a load, a store and a loop.

- Nearly all times in these chapters were read with Timer 2 on the system clock, by a program on the CPU. {cpu conventions; spu conventions; gpu conventions} Two such reads with nothing between them are 4 cycles apart in the cache {cpu conventions} and 8 uncached. {cpu 35}
- A DMA's numbers are the times at which a held read comes back. {dma D44} So the read has to be right first.
- The GPU's times contain how fast the words were stored: the same triangle finishes 4 to 7 cycles later when its words come back to back. {gpu 81}
- The MDEC's hang behind a reset depends on whether the code is in the cache. {dma M49; dma cost} The decoder may be right and the CPU wrong.
- The drive comes last because it needs none of the others to the cycle. Its answers spread over tens of thousands of cycles. {cd 2}

Don't fit a later part to hide an earlier one's error. If a number of the GPU can only be reached by changing the CPU's loads, one of the two is wrong, and the CPU's tests say which.

## What varies, and how to test against it

### T27. What is exact and what is a spread

**Some parts need exactly the same time each time, and on nearly every console: the processor, its calculator for 3D (GTE), the copying machine (DMA) and the film decoder (MDEC). The CD drive never does. Between them lie parts that are exact once you know where they stood at the start.**

| Exact to the cycle, the same on every console | Exact once the starting place is known | A spread |
|---|---|---|
| CPU, cache and bus {cpu 1} | sound: the sample's edge {spu 25}, class A or B {spu 23} | the drive's answers: floor about 18,400, mean near 40,000, now and then more than 100,000 {cd 2} |
| GTE lengths {gte 64} | drawing in the picture: tied to Timer 0 the runs agree within about 1 cycle, free they differ by up to dozens {gpu 31} | the interval between two sectors {cd 10} |
| the MDEC: ten logs of five units alike to the cycle {dma M41} | a pad's receive flag, by the baud timer's place {io 1} | seeks: groups a turn apart {cd 23} |
| DMA blocks {dma D44} | anything beside a refresh {cpu 22} | a DualShock's /ACK: two places, with shares {io 2} |

**The exceptions on the left** are the oldest consoles: an SCPH-1000's GTE reads its registers a cycle sooner {gte 48}, and on the SCPH-1000 and 1001 the CPU's loads and stores beside an upload differ by 3 and 5%. {dma D43} When the CPU fetches the MDEC's words, the SCPH-1000 loses more of them than the others. {dma M51}

**Exact doesn't mean without surprises.** Now and then a read of Timer 1 on the HBlank clock is too low, a mix of old and new bits, on 9 of the 10 units that ran the test. {time 60}

### T28. How to test against a spread

**One run of a console isn't the truth, it is one draw. Compare your emulator with all the draws you have, and make it draw too.**

1. **Look at the shape first.** One value, two values, or a cloud? A DualShock's /ACK comes at one of two places, and a mean of the two is a time that no pad shows. {io 2}
2. **When a share differs between consoles, ask first what it is a share of.** How often a sector follows a command's answer at once seemed to go by console, until the tries in which no sector was due yet were taken out. {cd cost}
3. **Compare the floor, the middle and the tail,** not the mean alone. The drive's answer has a hard floor and a long tail. {cd 2}
4. **Put the jitter where it belongs.** A long interval between two sectors is followed by a short one, so the error is the sector's, not the interval's. {cd 10}
5. **Tie the start.** Wait for the edge of the thing you measure against: SPUSTAT bit 11 for sound {spu conventions}, Timer 0 for a drawing in the picture {gpu 31}.
6. **Set every register you depend on,** before each test ({:T 22}). Then run the test behind two different programs. If the numbers differ, one is missing.
7. **Take two units before you name a model,** and write down the unit and the disc. {system Y2; cd 45; cd conventions}
8. **An emulator that gives one number each time is a console that was never switched off.** Give it the draws of {:T 3}, and compare the spreads.

## Open

What nobody here knows yet where two parts meet. The chapters' own lists have more, with the tests that would tell.

- **Interrupts end to end.** How long a new one takes from I_STAT to the handler's first instruction {cpu Open}, IRQ7's own delay {io Open}, two interrupts in one cycle, and IRQ0's place to the cycle. {time Open}
- **An interrupt that falls on a GTE command.** psx-spx says that the command runs twice if the handler returns to it. We have no log. {gte Open}
- **What one access of the CPU costs a DMA, one by one,** and why a store costs an upload more than a load. {dma Open; dma D41}
- **Why loads and stores beside an upload differ by 3 and 5% on the SCPH-1000 and 1001.** {dma D43; dma Open}
- **Three DMA channels that wait at once with equal numbers,** and why two blocks run together when all three numbers differ. DMA5, and SyncMode 3. {dma Open; dma D42; dma D44}
- **Loads through KSEG1 behind waiting stores:** whether they wait for every store before them or only for those in their own 64 bytes. Every one is likely, not settled. {gte 68; cpu Open}
- **The GTE and the slow regions:** LWC2 from the CD or the SPU. {gte Open}
- **Stores to slow regions:** how long they hold the bus. {cpu Open; system Open}
- **The GPU and the CPU's stores:** when the old GPU loses a word behind an upload. {gpu Open}
- **A sprite's texels and the picture:** what a fetch costs a semi-transparent sprite. {gpu Open}
- **What the MDEC does in the 4 cycles behind a table,** and whether a command written right after the status shows idle is always taken. One row takes a command that by the rules comes too early. {dma M53; dma Open}
- **SPUSTAT's request bits between the blocks of a DMA read.** {spu Open}
- **Where the capture ring stands right after power-on.** {spu Open}
- **What a game finds in the registers when the BIOS starts it from a disc,** and who leaves 00020943h and 0000132Ch behind. {system Open}
- **How long a console remembers without power** when nothing is plugged in. {system Open}
- **What a start by hand leaves in the drive** that a start by the runner doesn't. {cd Open; cd cost}
