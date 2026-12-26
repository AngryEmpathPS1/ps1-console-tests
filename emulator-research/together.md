# Everything together

How the parts of the console work on each other: which clock each of them runs on, who holds the bus and who has to wait, what happens in one frame of a game and of a film, what a program finds when it starts, and where a mistake in one part shows up as a wrong number in another. The nine other chapters take one part each. This page is for what lies between them. Read it first if you want to build or repair an emulator. Come back to it when two parts meet and nothing fits.

**Nothing was measured for this page.** Every number in it stands in another chapter, and the link behind the sentence leads to the finding. A link such as [CPU 22](cpu.md#22-when-it-comes-and-what-it-costs-a-read) leads to that finding of the CPU chapter, and [DMA M41](dma.md#m41-a-block-takes-512-cycles-whatever-is-in-it) to one of the DMA chapter's second half, the film decoder. The tests, the logs and the exceptions are there. Where a page like this one and the finding say different things, the finding is right.

**Who wrote it and who checked it.** An AI wrote this page from the nine finished chapters. No human has checked it. A second AI, which had seen none of the work, read every part against the findings it cites and found eighteen real faults. All were corrected. It then read the corrected page and found five more, two of them in texts that it had proposed itself. Those are corrected too, and it has read the last changes as well. A program checks that each finding named here exists, that each number stands in a finding named in the same sentence or table row, that the sums come out, and that the links lead somewhere (`node together/check.js`). It can't check whether a sentence says the right thing about its number, and it doesn't see a wrong small number that happens to stand elsewhere in the same finding. Those were read by eye, T1 to T5 by the second AI and the rest by the writer.

**Sums of our own are marked.** The two timelines, [T17](#t17-an-example-one-frame-added-up) and [T19](#t19-an-example-one-film-picture-added-up), are examples. We put them together from pieces that were measured one by one, on different days and by different tests. No log shows such a frame.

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

1. **Count everything in CPU cycles,** and derive the picture from it by a ratio: 65/41, or 432/275 for the PAL console. ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them), [Timing 5](time.md#5-pal-mode-3405-video-clocks-a-line-314-lines-at-whatever-video-clock-the-console-has)) On a console with two crystals let the two drift. ([Timing 52](time.md#52-how-far-each-consoles-crystal-is-off))
2. **Keep the sound chip locked to the CPU, at 768 cycles a sample.** Give it a new place against the memory refresh at each start. ([SPU 25](spu.md#25-the-spus-sample-clock-and-the-dram-refresh-keep-their-distance-through-a-power-on-and-get-a-new-one-at-the-next))
3. **Let the CD drive run free.** Its answers have a floor and a long tail, and no fixed place against anything else. ([CD 2](cd.md#2-a-commands-first-response-arrives-05-to-64-ms-after-the-write-and-the-spread-is-wide), [CD 3](cd.md#3-the-drive-runs-from-its-own-oscillator-and-on-the-oldest-boards-it-is-slower))
4. **Have one bus.** The CPU's reads, its waiting stores, the fills of its cache, each DMA block and the refresh take turns on it. ([CPU 53](cpu.md#53-what-warm-code-costs-as-rules), [CPU 54](cpu.md#54-what-cold-code-costs-as-rules), [DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two), [DMA D45](dma.md#d45-the-refresh-lengthens-a-block-by-10-cycles))
5. **Don't stop the CPU for a DMA.** Stop its next read that leaves the chip's core, on-chip registers included, and let code in the cache run on. ([DMA D40](dma.md#d40-an-otc-doesnt-stop-the-cpu-only-its-next-read-over-the-bus), [DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two))
6. **Decide who gets the bus again before every DMA block,** and only among those that ask at that moment. ([DMA D42](dma.md#d42-the-priorities-work-at-equal-priority-the-channel-served-longest-ago-goes-first))
7. **Lose what the consoles lose.** Most buffers here don't make the sender wait. A word too many is gone, or an older one is. ([GPU 17](gpu.md#17-a-full-fifo-doesnt-stop-the-cpu-new-words-overwrite-old-ones), [SPU 1](spu.md#1-the-fifo-holds-32-halfwords), [DMA M58](dma.md#m58-dma0-blocks-words-beyond-32-in-the-input-buffer-are-lost))
8. **"Done" is said by one side only.** DMA4 is done before the sound memory has the last halfwords, and a CPU store is done before the bus has seen it. ([SPU 8](spu.md#8-a-dma-writes-last-halfwords-are-still-on-their-way-when-dma4-is-done), [CPU 16](cpu.md#16-how-deep-it-is-and-how-fast-it-drains))
9. **Raise the interrupt at its cause, and let the status follow.** SPUSTAT shows it up to a sample later. ([SPU 55](spu.md#55-spustat-shows-the-irq-flag-up-to-a-sample-after-the-interrupt-and-hides-an-acknowledge-as-long))
10. **Let state survive.** A program starts on what the last one left in the chips, and a short time without power doesn't clear them. ([System Y11](system.md#y11-registers-and-chip-memory-outlive-a-short-time-without-power), [GPU 73](gpu.md#73-new-gpu-fills-and-what-gp003h-does), [SPU 59](spu.md#59-the-capture-ring-raises-irq9-only-when-its-position-has-no-fraction-left-over))
11. **Make the draws of a start new at each start,** and nothing else: the timers of one console read the same to the cycle in twelve starts. ([System Y12](system.md#y12-the-first-10000-cycles-after-power-on-repeat-exactly-the-pictures-start-moves-by-about-a-quarter-of-a-line), [SPU 25](spu.md#25-the-spus-sample-clock-and-the-dram-refresh-keep-their-distance-through-a-power-on-and-get-a-new-one-at-the-next), [SPU 61](spu.md#61-both-classes-turn-up-on-nearly-every-console))
12. **Compare with a console's spread where there is one, and to the cycle where there is none.** ([T27](#t27-what-is-exact-and-what-is-a-spread))

## Contents

- [The parts, in plain words](#the-parts-in-plain-words)
- [What an emulator should do](#what-an-emulator-should-do)
- [Conventions](#conventions)
- [The clocks](#the-clocks)
  - [T1. Four clocks, and what hangs on which](#t1-four-clocks-and-what-hangs-on-which)
  - [T2. What drifts against what](#t2-what-drifts-against-what)
  - [T3. What is new at every start](#t3-what-is-new-at-every-start)
  - [T4. The refresh is under everything](#t4-the-refresh-is-under-everything)
  - [T5. A ruler: how long things take](#t5-a-ruler-how-long-things-take)
- [The bus: who holds it, who waits](#the-bus-who-holds-it-who-waits)
  - [T6. One bus, and who holds it for how long](#t6-one-bus-and-who-holds-it-for-how-long)
  - [T7. The CPU beside a DMA](#t7-the-cpu-beside-a-dma)
  - [T8. DMA beside DMA](#t8-dma-beside-dma)
  - [T9. Slow devices: a register decides how long the bus stands](#t9-slow-devices-a-register-decides-how-long-the-bus-stands)
  - [T10. Who waits for whom](#t10-who-waits-for-whom)
  - [T11. Where nobody waits](#t11-where-nobody-waits)
  - [T12. From an event to the program's handler](#t12-from-an-event-to-the-programs-handler)
- [One frame of a game](#one-frame-of-a-game)
  - [T13. The frame around it: from one VBlank to the next](#t13-the-frame-around-it-from-one-vblank-to-the-next)
  - [T14. The pads and cards](#t14-the-pads-and-cards)
  - [T15. The CPU and the GTE](#t15-the-cpu-and-the-gte)
  - [T16. The list, the drawing, the sound and the disc](#t16-the-list-the-drawing-the-sound-and-the-disc)
  - [T17. An example: one frame, added up](#t17-an-example-one-frame-added-up)
- [One frame of a film](#one-frame-of-a-film)
  - [T18. The chain, and where each link can break](#t18-the-chain-and-where-each-link-can-break)
  - [T19. An example: one film picture, added up](#t19-an-example-one-film-picture-added-up)
- [The start](#the-start)
  - [T20. From the power to the game's first instruction](#t20-from-the-power-to-the-games-first-instruction)
  - [T21. What a program finds](#t21-what-a-program-finds)
  - [T22. What is left over from before](#t22-what-is-left-over-from-before)
- [Traps](#traps)
  - [T23. Wrong here, seen there](#t23-wrong-here-seen-there)
- [What cost us the most time](#what-cost-us-the-most-time)
  - [T24. Five mistakes that came back](#t24-five-mistakes-that-came-back)
- [In which order to build](#in-which-order-to-build)
  - [T25. The order we advise, and a test for each step](#t25-the-order-we-advise-and-a-test-for-each-step)
  - [T26. Why in this order](#t26-why-in-this-order)
- [What varies, and how to test against it](#what-varies-and-how-to-test-against-it)
  - [T27. What is exact and what is a spread](#t27-what-is-exact-and-what-is-a-spread)
  - [T28. How to test against a spread](#t28-how-to-test-against-a-spread)
- [Open](#open)

## Conventions

- **Cycles** are CPU cycles. 1 ms has 33,869 of them. ([CD conventions](cd.md#conventions))
- **A frame** is an NTSC one of 566,107.5 cycles if nothing else is said. ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them))
- **Warm** code is in the instruction cache, **cold** code is a miss on every line, **uncached** code runs through KSEG1. ([CPU conventions](cpu.md#conventions))
- **Old GPU** is the one of the SCPH-1000 and of our first SCPH-1001. The second SCPH-1001 has the new one, so the model number doesn't tell. ([System Y2](system.md#y2-the-model-number-doesnt-tell-you-the-gpu))
- **On-chip registers** are I_STAT, I_MASK, the timers, DMA, GPUSTAT, the MDEC's status and the ports'. **Slow regions** are the CD, the SPU, the BIOS ROM and the expansion regions. ([CPU conventions](cpu.md#conventions))
- **Our sum** marks a number that no chapter prints. Its formula stands beside it or in `together.json`.
- Names of tests are folders in `hwtests/`. `gtebr` and `c001` are none: they are lists of short pieces of code that one host program runs, in `generated/`. ([GTE conventions](gte.md#conventions))

## The clocks

### T1. Four clocks, and what hangs on which

**Nearly everything counts the CPU's clock. The picture has its own, which on the later consoles is cut from the same crystal. The CD drive's controller has a third, and the disc under its head is the slowest clock of all.** Everything below is in CPU cycles.

| Part | Its step | Hangs on | Finding |
|---|---|---|---|
| CPU, GTE, the bus | 1 cycle | the CPU's clock, 33.8688 MHz by name | ([CPU conventions](cpu.md#conventions), [GTE 64](gte.md#64-how-long-each-command-runs)) |
| Memory refresh | every 256 cycles, 5 long | the CPU's clock | ([CPU 22](cpu.md#22-when-it-comes-and-what-it-costs-a-read)) |
| Sound | 768 cycles a sample, 24 for each voice in it | the CPU's clock, with no drift | ([SPU 25](spu.md#25-the-spus-sample-clock-and-the-dram-refresh-keep-their-distance-through-a-power-on-and-get-a-new-one-at-the-next), [SPU 54](spu.md#54-each-voice-has-its-own-24-cycles-of-the-sample-and-its-irq-and-envx-follow-the-voice-numbers)) |
| Pads and cards | the baud timer, which runs all the time | the CPU's clock | ([Ports 1](io.md#1-the-receive-flag)) |
| Serial port | its timer field counts down once a cycle, from BAUD / 2 | the CPU's clock | ([Ports 15](io.md#15-the-timer-field-of-sio_stat)) |
| Timer 2 on clock / 8 | a divider that no write restarts | the CPU's clock | ([Timing 44](time.md#44-timer-2s-divider-by-8-runs-on-through-every-write)) |
| MDEC | 512 cycles a block | the CPU's clock | ([DMA M41](dma.md#m41-a-block-takes-512-cycles-whatever-is-in-it)) |
| Picture | 3,412.5 video clocks a line in NTSC mode, 3,405 in PAL mode | the video clock: 65 to 41 cycles, 432 to 275 on the PAL SCPH-7502 | ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them), [Timing 5](time.md#5-pal-mode-3405-video-clocks-a-line-314-lines-at-whatever-video-clock-the-console-has)) |
| Timer 0 on dots | 426 dots a line at 320 wide in either mode | the video clock, started anew on each line | ([Timing 8](time.md#8-timer-0-counts-whole-dots-the-same-number-on-every-line)) |
| CD controller | waits that it counts itself | about 4.00 MHz of its own on the SCPH-1000, 1001 and 5000; not read directly on the later boards | ([CD 3](cd.md#3-the-drive-runs-from-its-own-oscillator-and-on-the-oldest-boards-it-is-slower), [CD Open](cd.md#open)) |
| Disc | one sector in 451,584 cycles at 1x, 225,792 at 2x | the drive's motor, held to that mean | ([CD 10](cd.md#10-sectors-arrive-on-a-steady-clock-with-up-to-about-34000-cycles-of-jitter-per-interval-at-both-speeds), [CD conventions](cd.md#conventions)) |

The drawing of the GPU is counted in CPU cycles in all tests. It is still not free of the picture: on the new GPU it stops for each line that is shown ([T11](#t11-where-nobody-waits)).

**A PAL picture needs no PAL console.** Any of our consoles that shows PAL mode has 314 lines of 3,405 video clocks. But an NTSC console then shows 50.22 frames a second, and the PAL console 49.76, because the ratio is another. ([Timing 5](time.md#5-pal-mode-3405-video-clocks-a-line-314-lines-at-whatever-video-clock-the-console-has))

### T2. What drifts against what

**On a console with one crystal the picture and the CPU keep step for ever. On one with two they slide past each other, by some hundreds of cycles in a second. The drive slides against both on every console with its own oscillator.**

- **CPU and sound: never.** A sample is exactly 768 cycles, and in 958 of 997 sessions its place against the refresh stayed the same through every program. ([SPU 25](spu.md#25-the-spus-sample-clock-and-the-dram-refresh-keep-their-distance-through-a-power-on-and-get-a-new-one-at-the-next))
- **CPU and picture, one crystal** (SCPH-7001, 7501, 101): a frame is 566,107.5 cycles to a hundredth, and the two clocks repeat their pattern every 41 cycles. ([Timing 52](time.md#52-how-far-each-consoles-crystal-is-off), [Timing conventions](time.md#conventions))
- **CPU and picture, two crystals** (SCPH-1001 and one SCPH-5501): the frame is 25.8 and 14.4 ppm longer. On the SCPH-1001 that is some 870 cycles a second. ([Timing 52](time.md#52-how-far-each-consoles-crystal-is-off))
- **CPU and drive.** The four old drives we read had 4.002, 4.026, 4.011 and 4.004 MHz, two SCPH-1001 among them. An emulator that derives such a drive from the CPU keeps a fixed place between the two that the console doesn't have. ([CD 3](cd.md#3-the-drive-runs-from-its-own-oscillator-and-on-the-oldest-boards-it-is-slower))
- **Two consoles on a cable** differ too: an SCPH-5501 ran 36 ppm faster than an SCPH-7501. ([Timing 52](time.md#52-how-far-each-consoles-crystal-is-off))

So a loop that waits for VBlank and then for a sound sample meets a new pair of places each time. A test that wants the same place again has to wait for it ([T28](#t28-how-to-test-against-a-spread)).

### T3. What is new at every start

**A console isn't quite the same machine after each power-on. A few places between its clocks are drawn anew, and most of them stay as they are until the next start.** The CPU's own first cycles aren't among them.

| What is drawn | How far apart | How long it stays | Finding |
|---|---|---|---|
| The sound sample against the memory refresh | anywhere in 0 to 255 cycles | until a reset | ([SPU 25](spu.md#25-the-spus-sample-clock-and-the-dram-refresh-keep-their-distance-through-a-power-on-and-get-a-new-one-at-the-next)) |
| The two-sample grid on which the SPU looks at Key On, against the capture ring | one of two places | until a transfer type is held that moves the ring | ([SPU 23](spu.md#23-a-key-on-is-taken-on-a-two-sample-grid-and-the-grid-sits-one-of-two-ways), [SPU 61](spu.md#61-both-classes-turn-up-on-nearly-every-console)) |
| Where the GPU stands in its line | one of at least four places, 330 to 570 cycles from the first to the last | until a GP1(00h) starts the picture anew | ([System Y12](system.md#y12-the-first-10000-cycles-after-power-on-repeat-exactly-the-pictures-start-moves-by-about-a-quarter-of-a-line), [Timing 48](time.md#48-gp100h-restarts-the-pictures-timing-down-and-across)) |
| Where a held head turns back after a seek: at the target + 2 sectors, or at the target | after about one spin-up in eight the second | until the disc stops | ([CD 47](cd.md#47-the-hold-after-a-seekl-the-head-reads-to-target--2-or-on-some-spin-ups-only-to-the-target-then-jumps-back-one-turn)) |
| The time a spin-up takes | steps of a disc turn, 4.28M cycles at the start of the disc | each spin-up | ([CD 32](cd.md#32-spin-up-times-fall-in-clusters-one-disc-turn-apart)) |

**What isn't drawn:** the timers read 2635h, 2651h and 266Dh at the cartridge's first look after power-on, on three consoles, and on one of them in all twelve starts. ([System Y10](system.md#y10-what-the-registers-hold-before-the-shell-starts-when-the-bios-has-set-up-little-more-than-memory-control), [System Y12](system.md#y12-the-first-10000-cycles-after-power-on-repeat-exactly-the-pictures-start-moves-by-about-a-quarter-of-a-line))

### T4. The refresh is under everything

**Every 256 cycles main memory is busy with itself for a moment. Whoever comes then has to wait, and each part shows another number for the same event.** So a cost that seems to change between 6 and 10 can be one thing.

| Who meets it | Costs | Finding |
|---|---|---|
| A single read of RAM | up to 6 cycles | ([CPU 22](cpu.md#22-when-it-comes-and-what-it-costs-a-read)) |
| A row of loads | 2 to 6 | ([CPU 26](cpu.md#26-in-code-that-keeps-the-bus-busy)) |
| A row of cache fills | 4 | ([CPU 26](cpu.md#26-in-code-that-keeps-the-bus-busy)) |
| A row of stores | up to 10, since the row is cut and has to start again | ([CPU 24](cpu.md#24-what-it-costs-a-store)) |
| A DMA block | 10 | ([DMA D45](dma.md#d45-the-refresh-lengthens-a-block-by-10-cycles)) |
| A read of I_STAT on an idle bus | nothing | ([CPU 23](cpu.md#23-an-i_stat-read-never-waits-for-the-refresh-by-itself)) |
| Two stores that would just miss each other | 3 cycles less, 19 for 22: the refresh holds the first one until the second has joined it | ([CPU 25](cpu.md#25-when-a-refresh-makes-two-stores-cheaper)) |

Long transfers lose 10 cycles in 256 to it, 4%. ([DMA D45](dma.md#d45-the-refresh-lengthens-a-block-by-10-cycles))

### T5. A ruler: how long things take

**From the shortest to the longest, so that you see which waits can matter to which.** A CPU that waits for a sector could have run some two hundred thousand instructions.

| What | Cycles | Finding |
|---|---|---|
| An instruction from the cache | 1 | ([CPU 53](cpu.md#53-what-warm-code-costs-as-rules)) |
| A read from RAM holds the bus | 6 | ([CPU 53](cpu.md#53-what-warm-code-costs-as-rules)) |
| A GTE command, RTPS | 15 | ([GTE 64](gte.md#64-how-long-each-command-runs)) |
| A read of a sound register holds the bus | 19 | ([CPU 29](cpu.md#29-an-spu-register)) |
| An instruction from the BIOS ROM | 26 | ([CPU 62](cpu.md#62-code-in-the-bios-rom)) |
| A flat triangle with legs of 16 in a list, new GPU | 105.8 | ([GPU 20](gpu.md#20-the-cost-of-one-primitive-in-a-linked-list)) |
| A block of the MDEC | 512 | ([DMA M41](dma.md#m41-a-block-takes-512-cycles-whatever-is-in-it)) |
| A sample of sound | 768 | ([SPU 25](spu.md#25-the-spus-sample-clock-and-the-dram-refresh-keep-their-distance-through-a-power-on-and-get-a-new-one-at-the-next)) |
| A 16-word block of DMA4 | 1,109 to 1,155 by the bus setting | ([SPU 69](spu.md#69-how-long-dma4-takes-for-a-block)) |
| A byte to a pad, and its /ACK | 1,712 to 1,767 behind a digital pad's first byte | ([Ports 2](io.md#2-the-place-of-a-pads-ack)) |
| A line of the picture | 2,152.5 | ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)) |
| A 256x256 fill in the blanking | 5,446 | ([GPU 86](gpu.md#86-a-long-fill-in-the-picture-by-display-width)) |
| A sector from the CD by DMA3, 512 words | 12,592 to 12,675 | ([DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec)) |
| A memory card fetching a frame | 32,288 to 32,570 on most cards | ([Ports 20](io.md#20-how-long-a-card-fetches-a-sector)) |
| The drive's answer to Getstat | near 40,000 in the mean | ([CD 2](cd.md#2-a-commands-first-response-arrives-05-to-64-ms-after-the-write-and-the-spread-is-wide)) |
| The vertical blanking, 23 lines | 49,507.5 | ([Timing 57](time.md#57-timer-1s-sync-modes-on-the-system-clock-follow-vblank)) |
| A sector at 2x | 225,792 | ([CD conventions](cd.md#conventions)) |
| A frame | 566,107.5 | ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)) |
| 320 macroblocks of a film picture | 983,544 to 983,584 | ([DMA M41](dma.md#m41-a-block-takes-512-cycles-whatever-is-in-it)) |
| Pause at 2x, leaving a film | 4.09M | ([CD 62](cd.md#62-leaving-a-movie-stream-pause-setmode-setloc-setmode-readn-always-lands-on-the-right-sector-at-2x-008-to-035-s-later)) |

## The bus: who holds it, who waits

### T6. One bus, and who holds it for how long

**All parts share one road to memory. The CPU leaves it free as long as its code is in the cache and it touches only the registers inside its own core and the scratchpad, a small memory beside the cache. For everything else it has to wait its turn, and so do the others.**

| Who | Holds the bus for | Who can get in between | Finding |
|---|---|---|---|
| A CPU read | 4 cycles for an on-chip register, 6 for RAM, 19 for the SPU | nobody | ([CPU 53](cpu.md#53-what-warm-code-costs-as-rules)) |
| A CPU store to RAM | 6, and 2 more for each that joins in the same 1 KB | a read that isn't in the same 64 bytes goes before those still waiting | ([CPU 16](cpu.md#16-how-deep-it-is-and-how-fast-it-drains), [CPU 17](cpu.md#17-which-stores-belong-together), [CPU 18](cpu.md#18-a-read-goes-before-stores-that-still-wait)) |
| A cache line's fill | the line's length: four cold instructions take 9 cycles, warm ones 4 | the code runs on beside it, a jump waits for the line's end | ([CPU 11](cpu.md#11-what-a-miss-costs), [CPU 54](cpu.md#54-what-cold-code-costs-as-rules)) |
| Uncached code | 6 an instruction | its own loads and stores, the refresh, and a DMA's blocks | ([CPU 55](cpu.md#55-what-uncached-code-costs), [DMA D41](dma.md#d41-what-the-cpu-does-during-an-upload-changes-the-uploads-time)) |
| DMA0, DMA1, DMA6 | W + 7 or W + 8 for a block of W words | one access of the CPU, or another channel | ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two)) |
| DMA2 | W + 10: 26 for a block of 16 | the same; it doesn't ask right behind its own block | ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two), [DMA D42](dma.md#d42-the-priorities-work-at-equal-priority-the-channel-served-longest-ago-goes-first)) |
| DMA3 without chopping | all of its transfer, about 790 for 32 words | nobody | ([CD 66](cd.md#66-dma3-starts-about-four-instructions-after-its-chcr-store-a-timer-read-before-that-goes-first), [DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec)) |
| DMA4 | as long as the sound chip's bus needs: 137 cycles for a block of 16, at one setting | other channels and the CPU, between its blocks | ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two), [SPU 10](spu.md#10-dma4-rates-seen-from-a-polling-cpu)) |
| The refresh | 5 in 256 | nobody | ([CPU 22](cpu.md#22-when-it-comes-and-what-it-costs-a-read)) |

**An on-chip register is on the road too.** During a DMA block a read of Timer 2, I_STAT, DPCR or GPUSTAT waits like a read of RAM. ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two)) So a loop that reads a timer beside a DMA shows the DMA's blocks as well as the timer.

### T7. The CPU beside a DMA

**While the DMA copies data, the program doesn't stop. It stops only when it wants to read something from outside the CPU's core, and then it waits until the DMA lets go of the road.** With luck a few reads slip in before the DMA has begun.

- **At the start.** With code from the cache DMA3 begins about four instructions behind its CHCR store, seen on one console, an SCPH-7001: a timer read 0 to 3 no-ops behind it gets through, a load from RAM never does. Uncached code never gets in. ([CD 66](cd.md#66-dma3-starts-about-four-instructions-after-its-chcr-store-a-timer-read-before-that-goes-first)) With DMA6 only a timer read 0 or 1 no-ops behind gets through, seen on two consoles. ([DMA D40](dma.md#d40-an-otc-doesnt-stop-the-cpu-only-its-next-read-over-the-bus))
- **Registers written just too late still count.** MADR and BCR are taken when the transfer begins, so a store up to three no-ops behind an OTC's start still changes it. ([DMA D52](dma.md#d52-madr-and-bcr-stored-just-behind-the-start-are-still-taken))
- **During it.** Code from the cache costs nothing extra. The first read waits for the end: N + 16 cycles behind the start when DMA6 clears N words. ([DMA D40](dma.md#d40-an-otc-doesnt-stop-the-cpu-only-its-next-read-over-the-bus))
- **Between two blocks** one access of the CPU gets through. ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two)) So the size of the blocks decides how long the CPU can stand still.
- **What it costs the CPU.** A step of two loads and a store takes 22.27 cycles alone and 60.01 to 60.44 beside an upload to the GPU. ([DMA D41](dma.md#d41-what-the-cpu-does-during-an-upload-changes-the-uploads-time))
- **What it costs the DMA.** The same upload of 8,192 words takes 14,007 to 14,179 cycles beside a CPU that only polls, 15,282 to 15,398 beside a row of stores, and 18,857 to 19,285 beside reads of SPUSTAT. ([DMA D41](dma.md#d41-what-the-cpu-does-during-an-upload-changes-the-uploads-time))
- **DMA4 doesn't care.** It waits for the sound chip anyway. Loads, stores and arithmetic beside it don't move its end; reads of SPUSTAT do. ([SPU 10](spu.md#10-dma4-rates-seen-from-a-polling-cpu))

No rule yet says what one single access costs a DMA. ([DMA Open](dma.md#open))

### T8. DMA beside DMA

**When two channels of the DMA have work at the same time, they take turns, block by block. Which goes first is set by a number, but the number counts only when both ask at the same moment, and a channel with a slow chip behind it hardly ever asks.** The numbers stand in the register DPCR.

- **The rule.** The lowest number goes first, and at equal numbers the channel whose last block is longest ago. ([DMA D42](dma.md#d42-the-priorities-work-at-equal-priority-the-channel-served-longest-ago-goes-first))
- **Who doesn't ask.** DMA2 and DMA4 don't ask right behind their own block, for about 4 cycles in DMA2's case, so a waiting channel gets in even with a worse number. DMA0 asks again at once. ([DMA D42](dma.md#d42-the-priorities-work-at-equal-priority-the-channel-served-longest-ago-goes-first))
- **The slow device sets the pace, not the priority.** A 16-word block of DMA4 comes about every 1,110 cycles at the BIOS's setting, and in between the bus is free. ([SPU 69](spu.md#69-how-long-dma4-takes-for-a-block))
- **DMA3 is the one that shuts the others out.** A sector of 512 words without chopping keeps the bus for 12,592 to 12,675 cycles, and for 35,048 to 35,128 with a slower setting of the CD's bus. DMA0 and DMA1 stand still for that time, and nothing hangs. ([DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec)) Meanwhile the MDEC decodes on for about half a macroblock and then waits. ([DMA M55](dma.md#m55-how-far-the-decoder-runs-ahead))
- **Chopping gives it back.** In an upload to the GPU each piece costs its words, the window for the CPU, and 6 or 7 cycles on top, up to 15 for pieces of 32 words and more. ([DMA D48](dma.md#d48-chopping-each-piece-costs-its-words-its-cpu-window-and-6-to-7-cycles-more)) A chopped DMA3 lets a timer read in after 37 or 205 cycles, by its setting. ([CD 66](cd.md#66-dma3-starts-about-four-instructions-after-its-chcr-store-a-timer-read-before-that-goes-first)) How long a chopped sector then takes in all, no chapter says.
- **One interrupt for two ends.** I_STAT bit 3 follows the rise of DICR bit 31. A second channel that ends while bit 31 is up gives no interrupt of its own. ([DMA D51](dma.md#d51-dicr-step-by-step))

### T9. Slow devices: a register decides how long the bus stands

**How long a read of the CD, the sound chip, the ROM or a cartridge takes is written in a register for each of them. A program can change it, and the next program finds it changed.**

- **At the BIOS's settings** a read of 1, 2 or 4 bytes takes 8, 14 or 26 cycles from the ROM, 9, 15 or 27 from the CD, and 19, 19 or 39 from the SPU. ([CPU 59](cpu.md#59-how-long-a-slow-regions-read-takes-by-its-delaysize-register))
- **COM0 and COM2, two fields of COM_DELAY, lengthen only what follows a bus cycle:** the next one of the same read, or the wait before the next read. COM3 is a lower limit for the access time that stands in bits 4 to 7 of the region's own register, if bit 11 there is set. ([CPU 30](cpu.md#30-com0-on-the-cd-and-the-spu), [CPU 59](cpu.md#59-how-long-a-slow-regions-read-takes-by-its-delaysize-register))
- **The wait belongs to the region.** Reads of the CD, the ROM or a timer fit into the recovery time of the SPU. ([System Y6](system.md#y6-the-recovery-time-binds-the-next-read-of-the-same-region-and-other-reads-run-inside-it))
- **Registers that aren't slow can wait as well.** A store to CD_DELAY, SPU_DELAY or COM_DELAY waits out the floating time of the read before it, but only if that read was from a region whose register has bit 10 set. ([System Y5](system.md#y5-an-access-to-a-delay-register-waits-out-the-floating-time-of-the-read-before-it)) Of the BIOS's values the ROM's has it; the CD's and the SPU's don't. ([System Y3](system.md#y3-what-the-bios-leaves-in-the-memory-control-registers))
- **The same setting changes other chapters' numbers.** With 220931E1h in place of 200931E1h in the SPU's register, a 16-word block of DMA4 takes 1,152 to 1,155 cycles, not 1,109 or 1,110. ([SPU 69](spu.md#69-how-long-dma4-takes-for-a-block)) With 220931E1h a DMA reads sound memory cleanly. With 200931E1h, the BIOS's value, each block of a read begins with a wrong halfword. ([SPU 9](spu.md#9-with-1f801014h-bits-24-27--0-a-dma-read-of-sound-ram-is-unstable))

### T10. Who waits for whom

**The question to ask at every joint: if the other side isn't ready, does this side wait, or does something get lost?** This side waits:

| Who | Waits for | How long | Finding |
|---|---|---|---|
| A CPU read | a DMA block | to its end | ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two)) |
| The sixth RAM store in a row | a place in the queue | until one is out | ([CPU 16](cpu.md#16-how-deep-it-is-and-how-fast-it-drains)) |
| A CPU read | an older store in the same 64 bytes | until it is written | ([CPU 18](cpu.md#18-a-read-goes-before-stores-that-still-wait)) |
| MFC2, CFC2, SWC2, the next GTE command | the running command | to its end; one that comes exactly a cycle early goes through | ([GTE 49](gte.md#49-a-read-of-a-gte-register-waits-for-the-command-and-skips-the-last-cycle)) |
| LWC2 from RAM | its own word | about six cycles, and nothing runs beside it | ([GTE 10](gte.md#10-lwc2-from-ram-is-a-load-that-nothing-runs-beside)) |
| A DMA0 or DMA1 block | the MDEC's request | until the buffer is empty, or 32 words are ready | ([DMA M58](dma.md#m58-dma0-blocks-words-beyond-32-in-the-input-buffer-are-lost), [DMA M61](dma.md#m61-dma1-blocks-more-than-32-words-are-read-before-they-exist)) |
| A command to the drive | the acknowledge of the interrupt before | until it is given | ([CD 9](cd.md#9-a-command-written-behind-an-unacknowledged-interrupt-waits-for-the-acknowledge-then-takes-about-its-usual-time)) |
| The drive's second answer | the acknowledge of the first one | it comes 0.16 to 5.7 ms after a late acknowledge | ([CD 44](cd.md#44-a-second-response-held-behind-a-late-acknowledge-comes-016-to-57-ms-after-the-acknowledge-not-at-once)) |
| A sector that is due | the acknowledge of a command's answer | its INT1 comes some 16,000 cycles behind that answer, if the acknowledge comes at once | ([CD 12](cd.md#12-a-sector-that-waited-behind-a-commands-int3-is-announced-about-16000-cycles-later)) |
| A transfer with its channel switched off in DPCR | the enable | for ever, if none comes | ([DMA D50](dma.md#d50-a-channel-whose-enable-is-off-waits-and-starts-when-it-is-switched-on)) |
| The host | a memory card's fetch | 32,288 to 32,570 cycles on most cards, 57,178 to 57,426 on one | ([Ports 20](io.md#20-how-long-a-card-fetches-a-sector)) |

### T11. Where nobody waits

**Here one side runs on, and data are lost, or a picture takes longer. An emulator that makes the sender wait hides these faults, and one that loses at another place invents new ones.**

| Joint | What is lost | Safe | Finding |
|---|---|---|---|
| CPU or DMA2 list to the GPU's FIFO | the FIFO holds 16 words; one too many overwrites the oldest | up to 18 behind a rectangle, fill or copy, 16 behind a quad | ([GPU 17](gpu.md#17-a-full-fifo-doesnt-stop-the-cpu-new-words-overwrite-old-ones), [GPU 49](gpu.md#49-a-linked-list-overruns-the-fifo-in-the-same-way)) |
| DMA2 upload in blocks of 32 or 64 words | at 2.9 to 10.4% of the starts words are gone | blocks of 8 or 16 | ([GPU 90](gpu.md#90-an-upload-by-dma2-in-blocks-of-32-or-64-words-loses-data-at-some-moments-in-blocks-of-8-or-16-never)) |
| DMA2 download in blocks over 16 words | the DMA overtakes the GPU's buffer of 64 words and gets old ones | blocks of 16 | ([GPU 89](gpu.md#89-a-download-by-dma2-in-blocks-over-16-words-overruns-the-gpus-64-word-read-buffer)) |
| A polygon or line stored 3 cycles behind an upload's last word | its first parameter | a longer gap; on the old GPU 2 to 4 no-ops weren't always enough | ([GPU 82](gpu.md#82-a-polygon-or-line-stored-right-behind-an-upload-loses-its-first-parameter), [GPU Open](gpu.md#open)) |
| CPU to the sound FIFO | everything past 32 halfwords | 32 at a time | ([SPU 1](spu.md#1-the-fifo-holds-32-halfwords)) |
| Stop right behind DMA4's end | most of the last 32 halfwords: 4 to 8 land | wait until SPUSTAT bit 7 has been 0, or for 2,100 cycles if it never is, and then until it is 1 | ([SPU 8](spu.md#8-a-dma-writes-last-halfwords-are-still-on-their-way-when-dma4-is-done), [SPU 41](spu.md#41-after-a-dma-write-spustat-bits-7-and-9-fall-then-rise-once-polling-bit-7-alone-fails-on-a-short-block)) |
| DMA0 to the MDEC | words of a block that doesn't fit into its 32 places; the command then hangs | sizes that divide 32 | ([DMA M58](dma.md#m58-dma0-blocks-words-beyond-32-in-the-input-buffer-are-lost)) |
| A store right behind the MDEC's reset | the store, if it comes less than 7 cycles after | 7 cycles | ([DMA M49](dma.md#m49-the-seven-cycles-behind-a-reset)) |
| A decode command right behind a table | the command, if it reaches the MDEC less than 4 cycles behind the table's last word. From the cache that can be one stored up to 7 no-ops later, since the table's end still waits in the CPU's queue, and a few more if its code isn't cached | with 12 no-ops or more no row shows it lost | ([DMA M53](dma.md#m53-behind-a-table-the-mdec-loses-what-reaches-it-in-the-next-3-cycles)) |
| A command right behind one that holds nothing but padding | the command and what follows it, for about 260 cycles | 272 cycles later both were taken | ([DMA M56](dma.md#m56-behind-a-command-of-padding-only-the-mdec-is-deaf-for-about-260-cycles)) |
| DMA1 in blocks over 32 words | it reads what isn't there yet | 32 at most | ([DMA M61](dma.md#m61-dma1-blocks-more-than-32-words-are-read-before-they-exist)) |
| A film's sound sector that arrives while the one before still plays | that sector | sound sectors no closer on the disc than they play | ([SPU 39](spu.md#39-how-long-xa-plays-and-what-adpbusy-shows)) |
| Sectors that nobody takes | the ones between the slot after the last read and the newest | the buffer has eight slots | ([CD 14](cd.md#14-the-buffer-holds-eight-sectors-int1-shows-the-slot-after-the-last-one-read-then-the-newest-sector)) |
| A ReadS written over an unanswered Setmode | the ReadS, in 3 of 9 such trials | wait for the answer | ([CD 64](cd.md#64-a-setmode-and-a-reads-without-waiting-for-the-answer)) |

**To the picture the new GPU loses time.** At the start of a shown line a drawing is held for 74 to 103 cycles, a large flat one for up to 120. ([GPU 29](gpu.md#29-in-the-picture-the-new-gpu-also-fetches-the-line-which-holds-a-drawing-for-longer)) The old GPU pays about 41 cycles at each line's start, in the blanking as well, and nothing more for the picture. ([GPU 28](gpu.md#28-both-gpus-pause-a-drawing-at-the-start-of-a-display-line), [GPU 29](gpu.md#29-in-the-picture-the-new-gpu-also-fetches-the-line-which-holds-a-drawing-for-longer)) Switching the display off doesn't free the new GPU of it. ([GPU 91](gpu.md#91-switching-the-display-off-doesnt-stop-the-new-gpu-from-fetching-the-picture))

### T12. From an event to the program's handler

**When something happens, say the picture ends or a sector has been read, the chip in question calls the CPU. That call, the interrupt, passes three stations: the chip that raises it, the register that collects them, and the CPU. Each can be late by itself.**

1. **The chip.** VBlank is raised on the line where the picture ends, once, and moving that line while it is on raises no second one. ([Timing 54](time.md#54-vblank-begins-on-the-line-y2-and-ends-on-the-line-y1)) For a voice the SPU's goes up at that voice's turn in the sample ([SPU 54](spu.md#54-each-voice-has-its-own-24-cycles-of-the-sample-and-its-irq-and-envx-follow-the-voice-numbers)), and the voice reads its block 6 source samples before you hear it. ([SPU 19](spu.md#19-an-irq-on-a-blocks-start-comes-6-source-samples-before-the-block-is-heard)) DMA raises one only when DICR bit 31 rises. ([DMA D51](dma.md#d51-dicr-step-by-step)) The drive holds the next one back until the one before is acknowledged, be it a second answer or a sector. ([CD 44](cd.md#44-a-second-response-held-behind-a-late-acknowledge-comes-016-to-57-ms-after-the-acknowledge-not-at-once), [CD 12](cd.md#12-a-sector-that-waited-behind-a-commands-int3-is-announced-about-16000-cycles-later))
2. **The register, I_STAT.** Its bit 9, the sound chip's, comes at once, SPUSTAT bit 6 up to a sample later, and it still shows an interrupt for as long after the acknowledge. ([SPU 55](spu.md#55-spustat-shows-the-irq-flag-up-to-a-sample-after-the-interrupt-and-hides-an-acknowledge-as-long)) The CD's flag register can be read half set on early consoles: INT1 for INT3. ([CD 18](cd.md#18-the-interrupt-flag-can-read-half-set-on-early-consoles)) And a read of I_STAT during a DMA block waits for the block. ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two))
3. **The CPU.** If the interrupt is already waiting, 3 more one-cycle instructions run behind the store to I_MASK that lets it in, when that store is in the cache, and 1 to 4 when its line is being filled. ([CPU 63](cpu.md#63-an-interrupt-that-was-waiting-when-it-is-unmasked))

Not measured: how long a new interrupt takes from I_STAT to the handler ([CPU Open](cpu.md#open)), and IRQ7's own delay. ([Ports Open](io.md#open))

**The upper half of a 32-bit read of I_MASK isn't part of the register.** It is the last word read from RAM, so it changes with the code around the read. ([CPU 32](cpu.md#32-the-upper-half-of-a-32-bit-read-from-a-16-bit-register))

## One frame of a game

### T13. The frame around it: from one VBlank to the next

**Between two pictures there is a pause, less than a tenth of the frame. Its beginning raises an interrupt, its end raises none.**

- VBlank begins on line Y2 of GP1(07h) and ends on line Y1. IRQ0 comes at the beginning only. ([Timing 54](time.md#54-vblank-begins-on-the-line-y2-and-ends-on-the-line-y1))
- With the usual range, 16 to 256, it lasts 23 lines, 49,507.5 cycles of the frame's 566,107.5. ([Timing 57](time.md#57-timer-1s-sync-modes-on-the-system-clock-follow-vblank), [Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)) That is 8.7% of it (our sum).
- In 480i the fields take turns: 263 lines, then 262. ([Timing 6](time.md#6-in-480i-the-two-fields-have-263-and-262-lines-in-pal-313-and-312))
- GP1(00h) starts the picture anew: the next VBlank comes 257 lines later, and one is raised at once if the picture was being shown. ([Timing 48](time.md#48-gp100h-restarts-the-pictures-timing-down-and-across))

### T14. The pads and cards

**Reading a pad takes few instructions and much waiting. A memory card's fetch takes most of the time that the blanking lasts.**

- A byte takes 1,088 cycles on the wire at the usual rate ([Ports 1](io.md#1-the-receive-flag)), and the program sees a digital pad's /ACK 1,712 to 1,767 cycles after the write. A DualShock's comes at one of two places about 230 cycles apart. ([Ports 2](io.md#2-the-place-of-a-pads-ack))
- /ACK stays low for 42 to 104 cycles only. Look at the latch, JOY_STAT bit 9, not at the level. ([Ports 3](io.md#3-how-long-ack-stays-low), [Ports conventions](io.md#conventions))
- A Sony card sends byte 7 of a read on time and holds back its /ACK for 32,288 to 32,570 cycles, one card for 57,178 to 57,426, longer than the whole blanking. ([Ports 20](io.md#20-how-long-a-card-fetches-a-sector), [Timing 57](time.md#57-timer-1s-sync-modes-on-the-system-clock-follow-vblank)) It acknowledges a data byte 1,509 cycles after the write in the mean, that slower card 1,563. ([Ports 4](io.md#4-a-sony-cards-bytes-in-a-read))
- Behind a good write the one Sony card that we tried, on one console, was deaf for almost 10 ms, more than half a frame. ([Ports 22](io.md#22-when-a-card-stores-a-write), [Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them))
- A card whose read was cut short most likely answers into the next pad poll: both share one data line, and the times fit. ([Ports Open](io.md#open), [Ports stories](io.md#what-cost-us-the-most-time))

### T15. The CPU and the GTE

**The GTE, the calculator for 3D, works beside the CPU. A program that gives it a task and goes on with other work gets that time for nothing. What costs time is moving the numbers in and out.**

- RTPT, three corners at once, takes 23 cycles, RTPS 15, NCLIP 8, AVSZ3 5, a lit corner by NCDS 19. ([GTE 64](gte.md#64-how-long-each-command-runs))
- LWC2 from RAM costs about six cycles whatever stands behind it, and nothing runs beside it. From the scratchpad it costs nothing extra. ([GTE 10](gte.md#10-lwc2-from-ram-is-a-load-that-nothing-runs-beside)) A plain load from RAM costs 2.02 if nobody needs the value. ([CPU 2](cpu.md#2-a-load-from-ram-doesnt-stall-the-cpu-for-its-whole-length))
- A written register shows its new value two instructions later, one if the code isn't cached. ([GTE 52](gte.md#52-a-register-written-is-there-two-instructions-later-one-if-the-code-isnt-cached)) A running command reads some of its inputs late, so a write that is too early changes the result of the command before it. ([GTE 48](gte.md#48-when-a-running-command-reads-its-registers))
- Code decides as much as data. 2,048 no-ops take 2,066 cycles warm, 4,716 cold and 12,580 uncached. ([CPU 33](cpu.md#33-a-fetch-from-ram-through-kseg1)) `strlen` in the BIOS ROM takes 109.7 cycles a character. ([CPU 62](cpu.md#62-code-in-the-bios-rom))
- Stores of a finished primitive go out at 2 cycles each while they stay in the same 1 KB. ([CPU 16](cpu.md#16-how-deep-it-is-and-how-fast-it-drains))

### T16. The list, the drawing, the sound and the disc

**Four things run at once now. The DMA walks through the list of things to draw, the GPU draws them, the sound chip plays, and the drive brings the next sector when the disc has come round, not when the program wants it.**

- **The ordering table.** DMA6 clears N words in about N + 16 cycles, plus the refreshes and the rows of memory: 1,100 to 1,110 for 1,024 words. ([DMA D40](dma.md#d40-an-otc-doesnt-stop-the-cpu-only-its-next-read-over-the-bus))
- **The list.** In a list a primitive costs about the longer of two times: its own drawing, or its set-up plus 17 to 27 cycles for its packet. ([GPU 20](gpu.md#20-the-cost-of-one-primitive-in-a-linked-list)) DMA2 sends a node's words without looking at the FIFO. Behind a fill, nodes of up to 18 words arrive whole. ([GPU 49](gpu.md#49-a-linked-list-overruns-the-fifo-in-the-same-way))
- **Is it done?** GPUSTAT bit 28 says that no complete command waits, bit 26 that nothing is being drawn. ([GPU 83](gpu.md#83-while-one-drawing-runs-bit-28-says-whether-another-one-waits))
- **The sound.** A Key On is looked at every second sample, and the voice sounds 7.0 to 9.0 samples after the write. ([SPU 23](spu.md#23-a-key-on-is-taken-on-a-two-sample-grid-and-the-grid-sits-one-of-two-ways), [SPU 26](spu.md#26-from-the-key-on-write-to-the-first-sound)) Each other SPU store that still waits in the CPU's queue in front of it moves it back by about 8 cycles, and that can decide whether two voices start together. ([SPU 60](spu.md#60-key-on-and-key-off-are-read-at-the-end-of-the-sample-and-stores-that-wait-in-line-push-them-back)) New sound data by DMA4 come at about 1,110 cycles for 16 words ([SPU 69](spu.md#69-how-long-dma4-takes-for-a-block)), and the last of them land up to about 2,000 cycles after CHCR says done. ([SPU rules](spu.md#what-an-emulator-should-do))
- **The next sector.** At 2x it comes every 225,792 cycles in the mean. A single interval varies with a standard deviation of 8,640 cycles, but the errors don't add up. ([CD conventions](cd.md#conventions), [CD 10](cd.md#10-sectors-arrive-on-a-steady-clock-with-up-to-about-34000-cycles-of-jitter-per-interval-at-both-speeds)) A Getstat written less than about 46,000 cycles before a sector is due mostly loses the race: the sector's INT1 comes first. ([CD 11](cd.md#11-a-getstat-written-just-before-a-sector-is-due-beats-it-only-if-it-is-early-enough)) If the answer comes first and the sector is due by then, the INT1 follows some 16,000 cycles behind the answer, provided that the answer is acknowledged at once. ([CD 12](cd.md#12-a-sector-that-waited-behind-a-commands-int3-is-announced-about-16000-cycles-later))

### T17. An example: one frame, added up

**This frame is made up. No log shows it. It puts measured pieces side by side to show which part fills a frame and which doesn't.** NTSC, 320x240, new GPU, 1,000 flat triangles with legs of 16, a digital pad read with 5 bytes, CD at 2x. There are two lists and two pictures in memory: the GPU draws the list that the CPU built in the frame before, into the picture that isn't shown.

| When | Who works | What | Cycles | From |
|---|---|---|---|---|
| 0 | GPU | VBlank begins, IRQ0 | | ([Timing 54](time.md#54-vblank-begins-on-the-line-y2-and-ends-on-the-line-y1)) |
| at once | CPU | the pad: 4 bytes with an /ACK of about 1,740 each, the fifth without one, about 1,430 to its flag | 8,390 (our sum), nearly all of it waiting, the program's own pauses not counted | ([Ports 2](io.md#2-the-place-of-a-pads-ack), [Ports rules](io.md#what-an-emulator-should-do)) |
| beside it | GPU | clears 320x240: 16 + H * (5 + W/16) with H = 240, W = 320 | 6,016 (our sum) | ([GPU 73](gpu.md#73-new-gpu-fills-and-what-gp003h-does)) |
| then | DMA6 | an ordering table of 1,024 words | 1,100 to 1,110 | ([DMA D40](dma.md#d40-an-otc-doesnt-stop-the-cpu-only-its-next-read-over-the-bus)) |
| then | GTE | 1,000 times RTPT, NCLIP and AVSZ3: 23 + 8 + 5 | 36,000 (our sum), without the loads | ([GTE 64](gte.md#64-how-long-each-command-runs)) |
| with it | CPU | 6 words a triangle by LWC2 from RAM, about 6 cycles each | 36,000 (our sum) | ([GTE 10](gte.md#10-lwc2-from-ram-is-a-load-that-nothing-runs-beside)) |
| at 49,507.5 | GPU | VBlank ends, the picture begins | | ([Timing 57](time.md#57-timer-1s-sync-modes-on-the-system-clock-follow-vblank)) |
| beside the CPU | DMA2, GPU | the list of the frame before: 1,000 times 105.8 | 105,800 (our sum) in the blanking; in the picture a long flat polygon takes 6.1 to 6.3% more | ([GPU 20](gpu.md#20-the-cost-of-one-primitive-in-a-linked-list), [GPU 27](gpu.md#27-what-the-picture-costs-a-long-polygon)) |
| all the time | SPU | a sample every 768 cycles | 737 samples a frame (our sum) | ([SPU 25](spu.md#25-the-spus-sample-clock-and-the-dram-refresh-keep-their-distance-through-a-power-on-and-get-a-new-one-at-the-next), [Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)) |
| when the disc says so | DMA3 | a sector of 512 words every 225,792 cycles | 2.5 a frame (our sum), each 12,592 to 12,675 on the bus | ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them), [CD conventions](cd.md#conventions), [DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec)) |
| at 566,107.5 | GPU | the next VBlank | | ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)) |

What it teaches: the transforms and the drawing of a thousand small triangles would take 31% of the frame if they ran one after the other (our sum), and they can run side by side, because the GPU draws the list of the frame before. If the loads and the commands take turns, this frame's own list is complete after 81,500 cycles (our sum), and only then can it be sent. ([DMA D40](dma.md#d40-an-otc-doesnt-stop-the-cpu-only-its-next-read-over-the-bus), [GTE 64](gte.md#64-how-long-each-command-runs), [GTE 10](gte.md#10-lwc2-from-ram-is-a-load-that-nothing-runs-beside)) How much the loads slow down beside a list, no chapter says. The game's own code, its loads, its stores and its cold lines come on top, and this table leaves them out. The disc takes 5.6% of the bus, and 15.6% on the third console of [DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec), whose CD bus was set slower (our sums). ([DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec), [CD conventions](cd.md#conventions), [Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)) The drawing ends when the GPU is done, not when the CPU or DMA2 is: GPUSTAT bit 26 tells. ([GPU 83](gpu.md#83-while-one-drawing-runs-bit-28-says-whether-another-one-waits))

## One frame of a film

### T18. The chain, and where each link can break

**A film lies on the disc as a row of packed pictures. Each of them passes through five hands: the drive reads it, the CPU or the DMA fetches it, the MDEC unpacks it, the memory holds it, and the GPU shows it. Every joint has a small buffer, and each of them can run over or run dry.**

| Step | Moves | Buffer at the joint | What to keep to | Finding |
|---|---|---|---|---|
| Drive to RAM | a sector every 225,792 cycles at 2x | eight sectors | take each INT1; a sector left half read stays in front of the next until the data request is cleared | ([CD conventions](cd.md#conventions), [CD 14](cd.md#14-the-buffer-holds-eight-sectors-int1-shows-the-slot-after-the-last-one-read-then-the-newest-sector), [CD 58](cd.md#58-a-sector-left-half-read-stays-in-front-of-the-next-one-even-across-an-init)) |
| The film's sound | XA sectors come to the sound chip by its CD input, not through RAM | - | with the filter bit the host gets only the data sectors | ([SPU 65](spu.md#65-the-cd-input-ring-first-then-the-volume-then-the-reverb), [CD 61](cd.md#61-the-xa-filter-bit-alone-keeps-real-time-audio-from-the-host-and-an-xa-sector-is-heard-before-the-next-int1)) |
| The command word | CPU to MDEC | - | the first word can't come by DMA0 | ([DMA M63](dma.md#m63-the-command-word-has-to-come-from-the-cpu)) |
| RAM to MDEC, DMA0 | halfwords of coefficients | 32 words | blocks that divide 32, and FE00h up to a multiple of 32 words | ([DMA M58](dma.md#m58-dma0-blocks-words-beyond-32-in-the-input-buffer-are-lost), [DMA M47](dma.md#m47-the-input-buffer-keeps-old-words-and-a-short-command-decodes-them)) |
| MDEC | 512 cycles a block, 3,072 a colour macroblock | about half a macroblock ahead | - | ([DMA M41](dma.md#m41-a-block-takes-512-cycles-whatever-is-in-it), [DMA M55](dma.md#m55-how-far-the-decoder-runs-ahead)) |
| MDEC to RAM, DMA1 | 32 words at a time | what the last picture left stays in front | blocks up to 32; at 24 bpp not by the CPU | ([DMA M61](dma.md#m61-dma1-blocks-more-than-32-words-are-read-before-they-exist), [DMA M62](dma.md#m62-output-that-nobody-took-stays-in-front), [DMA M51](dma.md#m51-at-24-bpp-a-cpu-read-gets-half-a-word-of-the-next-block)) |
| RAM to VRAM, DMA2 | the picture | the GPU's 16 words | blocks of 16 | ([GPU 90](gpu.md#90-an-upload-by-dma2-in-blocks-of-32-or-64-words-loses-data-at-some-moments-in-blocks-of-8-or-16-never)) |

- **One block too many hangs the next picture, not this one.** ([DMA M52](dma.md#m52-blocks-behind-the-last-macroblock)) So look for the fault one picture earlier.
- **DMA3 may run beside the MDEC.** It was handed down that this hangs a console. Three consoles finished it in every order tried. ([DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec))
- **XA sound is heard before the next INT1,** at 1x by about 100,000 cycles (worked out, not timed). ([CD 61](cd.md#61-the-xa-filter-bit-alone-keeps-real-time-audio-from-the-host-and-an-xa-sector-is-heard-before-the-next-int1)) Its length is exact: one sector at 37,800 Hz keeps ADPBUSY up for 3,612,588 to 3,612,753 cycles, which is 4,704 samples of 768. ([SPU 39](spu.md#39-how-long-xa-plays-and-what-adpbusy-shows))
- **Leaving a film takes long.** The X-Files' own way out takes 4.09M cycles for the Pause at 2x, and the next sector comes 2.57 to 11.91M cycles after the ReadN. ([CD 62](cd.md#62-leaving-a-movie-stream-pause-setmode-setloc-setmode-readn-always-lands-on-the-right-sector-at-2x-008-to-035-s-later))

### T19. An example: one film picture, added up

**This picture is made up as well. No log shows it.** 320x240 at 15 bpp, 20 times 15 macroblocks, shown for 4 VBlanks, CD at 2x, sectors by DMA3 without chopping.

| Who | What | Cycles | From |
|---|---|---|---|
| The time there is | 4 frames of 566,107.5 | 2,264,430 (our sum) | ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)) |
| Drive | sectors that pass in this time, the sound's among them | 10.0 (our sum) | ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them), [CD conventions](cd.md#conventions)) |
| DMA3 | at most 10 times 512 words, at 12,592 to 12,675; with the filter bit set the sound's sectors don't come this way | up to 126,750, or 351,280 with the CD's bus set slower (our sums); the bus is shut for everybody else | ([DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec), [CD 61](cd.md#61-the-xa-filter-bit-alone-keeps-real-time-audio-from-the-host-and-an-xa-sector-is-heard-before-the-next-int1)) |
| MDEC | 3,072 x N + 420 for N = 300 macroblocks | 922,020 or 1.6 frames (our sums) | ([DMA M41](dma.md#m41-a-block-takes-512-cycles-whatever-is-in-it), [Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)) |
| DMA1 | 38,400 words in blocks of 32, W + 8 each | 48,000 (our sum) | ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two), [DMA M61](dma.md#m61-dma1-blocks-more-than-32-words-are-read-before-they-exist)) |
| DMA2 | the same words in blocks of 16; 4,096 words take 7,244 to 7,262 | about 68,081 (our sum) in the blanking | ([GPU 19](gpu.md#19-how-long-a-transfer-takes-by-block-size)) |

What it teaches: of the parts in this table the decoder takes longest. It needs more than one frame for a full picture, so a film of this size can't show a new one at each VBlank. A DMA3 that shuts the bus for 12,675 cycles stops the decoder too, once it is half a macroblock ahead. ([DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec), [DMA M55](dma.md#m55-how-far-the-decoder-runs-ahead)) Some 4 sectors pass while it decodes, so it ends up to about 50,700 cycles later than the table says (our sums). ([DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec), [CD conventions](cd.md#conventions)) Two things have no row: DMA0's words, whose number depends on the film, and the CPU's work of unpacking the stream, for which no chapter has a time. The upload fills more than the whole blanking of 49,507.5 cycles. ([GPU 19](gpu.md#19-how-long-a-transfer-takes-by-block-size), [Timing 57](time.md#57-timer-1s-sync-modes-on-the-system-clock-follow-vblank))

## The start

### T20. From the power to the game's first instruction

**The first ten thousand cycles are the same each time. After that the drive sets the pace, and it takes seconds.**

1. **Reset.** The timers begin to count the system clock from a common start, which we take for the reset. ([System Y10](system.md#y10-what-the-registers-hold-before-the-shell-starts-when-the-bios-has-set-up-little-more-than-memory-control))
2. **The BIOS writes the memory control registers.** They are the same nine on ten consoles, but for RAM_SIZE and for what an earlier program left. ([System Y3](system.md#y3-what-the-bios-leaves-in-the-memory-control-registers)) That is done before a cartridge gets its first look, at 9,781 cycles, before the shell ([System Y10](system.md#y10-what-the-registers-hold-before-the-shell-starts-when-the-bios-has-set-up-little-more-than-memory-control)), and on one console at the same cycle in all twelve starts. ([System Y12](system.md#y12-the-first-10000-cycles-after-power-on-repeat-exactly-the-pictures-start-moves-by-about-a-quarter-of-a-line))
3. **The BIOS's own code is slow:** 26 cycles for each instruction from the ROM. ([CPU 62](cpu.md#62-code-in-the-bios-rom))
4. **The disc spins up.** From standstill to MotorOn's answer the SCPH-1001 takes 1.24 s, the SCPH-5000 1.55 s, the later ones 1.97 to 2.23 s. ([CD 30](cd.md#30-spin-up-time-differs-by-model-from-12-s-to-22-s))
5. **The drive changes speed.** Near the start of the disc a read sent up to 400 ms after such a Setmode is done about 0.7 s after it going to 2x, and about 0.62 s going to 1x. ([CD 35](cd.md#35-a-read-or-seek-sent-soon-after-a-speed-change-completes-at-a-fixed-time-after-the-setmode-not-after-its-usual-time))
6. **The game starts** on whatever stands in the registers then ([T21](#t21-what-a-program-finds), [T22](#t22-what-is-left-over-from-before)).

With no disc in, an Init is done in about 2.2 ms. ([CD 56](cd.md#56-with-no-disc-in-init-completes-in-about-22-ms-and-most-commands-fail-with-80h))

### T21. What a program finds

**The BIOS, the console's own program, runs first and leaves numbers in the chips' registers. An emulator that starts a game without it has to write them there itself. There are three sets of such numbers, for three moments: before the BIOS starts its shell (the menu), when our tests start, and when a game starts from a disc. They are easily taken for each other.**

| Register | Before the shell ([System Y10](system.md#y10-what-the-registers-hold-before-the-shell-starts-when-the-bios-has-set-up-little-more-than-memory-control)) | At the start of our tests ([System Y9](system.md#y9-what-a-program-finds-in-the-other-registers-when-our-runner-starts-it)) |
|---|---|---|
| DPCR | 07654321h | 08009899h |
| DICR | 00000000h | 00840000h |
| I_MASK | 0000h | 0000h |
| Timer modes | 1C00h | 1C00h |
| SPUCNT | - | C085h, on the SCPH-1000 C081h |
| 1F801DACh | - | 0004h |

The third set, what a game finds that the BIOS starts from a disc, hasn't been read. ([System Open](system.md#open)) The memory control values that go with both columns are listed in [System Y3](system.md#y3-what-the-bios-leaves-in-the-memory-control-registers). Some of the second column was written by our own runner, and the finding says which. ([System Y9](system.md#y9-what-a-program-finds-in-the-other-registers-when-our-runner-starts-it))

### T22. What is left over from before

**A program starts on what the program before it left. Some of it even survived 20 seconds without power.** Several of these we first took for the console's own behaviour:

| What stays | What it does to the next program | What clears it | Finding |
|---|---|---|---|
| GP0(03h) on the new GPU | all drawing slower, up to 15 cycles a row | GP0(03h) = 0, or the RESET button; GP1(00h) doesn't | ([GPU 73](gpu.md#73-new-gpu-fills-and-what-gp003h-does)) |
| COM_DELAY and CD_DELAY | each read of the CD and the SPU longer | writing the BIOS's values | ([System Y3](system.md#y3-what-the-bios-leaves-in-the-memory-control-registers), [System Y4](system.md#y4-one-scph-7502-changed-its-cd-and-com_delay-values-from-one-start-to-another), [CPU 30](cpu.md#30-com0-on-the-cd-and-the-spu)) |
| GP1(06h), the picture's width, set by the loader | Timer 1's tick lies elsewhere in the line; bit 31 stays, so the distance between the two changes | setting it | ([Timing 9](time.md#9-gpustat-bit-31-is-the-lowest-bit-of-the-vram-line-being-shown), [Timing 55](time.md#55-timer-1-ticks-where-the-display-range-ends-counted-in-steps-of-4-dots-and-bit-31-changes-with-the-lines-end)) |
| A part of a step in the capture ring | no IRQ9 from the ring | holding Rep8 a sample at a time, up to seven times; on the two oldest models that wasn't always enough | ([SPU 59](spu.md#59-the-capture-ring-raises-irq9-only-when-its-position-has-no-fraction-left-over)) |
| Silent voices that still loop, a big reverb preset | interrupts from nowhere | setting all 24 voices and the reverb's registers | ([SPU 21](spu.md#21-a-keyed-off-silent-voice-still-reads-sound-ram-and-raises-irq9), [SPU 63](spu.md#63-a-reverb-offset-larger-than-the-work-area-reaches-low-sound-ram), [SPU stories](spu.md#what-cost-us-the-most-time)) |
| A voice's last two samples | the first samples of the next sound | nothing that we found; a first block with filter 0 hides it | ([SPU 53](spu.md#53-key-on-on-a-sounding-voice-five-silent-samples-and-the-old-decoder-history-lives-on)) |
| The MDEC's 32 input words | blocks that nobody sent | padding with FE00h; no reset does | ([DMA M47](dma.md#m47-the-input-buffer-keeps-old-words-and-a-short-command-decodes-them), [DMA rules](dma.md#what-an-emulator-should-do)) |
| Output that nobody took | the next picture pushed back | taking it | ([DMA M62](dma.md#m62-output-that-nobody-took-stays-in-front)) |
| An odd count of mono blocks | the next picture a block late | a reset, or a second odd command | ([DMA M59](dma.md#m59-an-odd-number-of-mono-blocks-upsets-the-next-command)) |
| Sync bits of a timer on the old CPU | a new mode that doesn't take | for Timer 1 a write that goes back to the system clock outside HBlank; for all three, by the rule, 0000h twice, a line apart (not tested by itself) | ([Timing 59](time.md#59-with-the-old-cpu-a-mode-write-can-leave-the-sync-bits-as-they-were-and-timer-1s-mode-1-counts-one-further)) |
| Whether the drive answers GetlocL during a seek | INT3 or INT5 | a read turns it off, some restarts on | ([CD 29](cd.md#29-whether-getlocl-is-answered-during-a-seekl-is-a-state-of-the-drive-a-read-turns-it-off-some-restarts-of-the-disc-turn-it-on)) |
| A sector left half read | its rest comes out in front of the next | writing the data request 0, then 80h | ([CD 58](cd.md#58-a-sector-left-half-read-stays-in-front-of-the-next-one-even-across-an-init)) |
| DMA addresses, sound registers | numbers that look like power-on values | - | ([System Y11](system.md#y11-registers-and-chip-memory-outlive-a-short-time-without-power)) |

After 20 seconds without power DMA4's address held the last test's number in eleven of twelve starts, and in the other one a number of our own runner's. RAM didn't keep its mark. An MDEC kept its tables and its input words as well. ([System Y11](system.md#y11-registers-and-chip-memory-outlive-a-short-time-without-power)) We haven't measured how long a console remembers that has nothing plugged in. ([System Open](system.md#open))

## Traps

### T23. Wrong here, seen there

**When a test of one part fails, the fault is often in another. This table goes from what you see to where it was.** Each row happened to us, or is what the finding warns of.

| You see | In truth it was | Finding |
|---|---|---|
| **GPU:** every drawing 2 cycles a row slower since last night | words that an upload lost were read as commands, GP0(03h) among them | ([GPU stories](gpu.md#what-cost-us-the-most-time), [GPU 73](gpu.md#73-new-gpu-fills-and-what-gp003h-does)) |
| **GPU:** a "display off" time that changes with the place in the frame | the new GPU goes on fetching the picture | ([GPU 91](gpu.md#91-switching-the-display-off-doesnt-stop-the-new-gpu-from-fetching-the-picture)) |
| **GPU:** a ready bit that comes back too early in single rows | the probe's code wasn't in the cache | ([GPU stories](gpu.md#what-cost-us-the-most-time)) |
| **GPU:** a wrong shape in a list | the FIFO was overrun by a long node | ([GPU 49](gpu.md#49-a-linked-list-overruns-the-fifo-in-the-same-way)) |
| **Sound:** clicks at the ends of samples | the Stop came right behind DMA4's end | ([SPU 8](spu.md#8-a-dma-writes-last-halfwords-are-still-on-their-way-when-dma4-is-done)) |
| **Sound:** half of the consoles give no IRQ from the capture ring | an earlier test left the ring between two steps | ([SPU 59](spu.md#59-the-capture-ring-raises-irq9-only-when-its-position-has-no-fraction-left-over)) |
| **Sound:** an interrupt that comes too soon | SPUSTAT still showed the one before | ([SPU 55](spu.md#55-spustat-shows-the-irq-flag-up-to-a-sample-after-the-interrupt-and-hides-an-acknowledge-as-long)) |
| **MDEC:** hangs now and then, by where the code lies | the enables came less than 7 cycles behind the reset or not, by whether the code was in the cache | ([DMA M49](dma.md#m49-the-seven-cycles-behind-a-reset), [DMA stories](dma.md#what-cost-us-the-most-time)) |
| **MDEC:** loses a command stored up to 7 no-ops behind a table | the table's last words were still waiting in the CPU's store queue | ([DMA M53](dma.md#m53-behind-a-table-the-mdec-loses-what-reaches-it-in-the-next-3-cycles)) |
| **MDEC:** the second picture hangs | the first one's data had a block too many | ([DMA M52](dma.md#m52-blocks-behind-the-last-macroblock)) |
| **DMA:** priorities do nothing | the sound chip was so slow that the two channels never asked together | ([DMA D42](dma.md#d42-the-priorities-work-at-equal-priority-the-channel-served-longest-ago-goes-first), [DMA stories](dma.md#what-cost-us-the-most-time)) |
| **DMA:** two old consoles seem to treat loads in quite another way | mostly the test, which looked too seldom and counted a turn with the bus free; a real 3 to 5% is left | ([DMA D43](dma.md#d43-scph-1000-and-1001-beside-an-upload-the-cpus-loads-are-3-faster-its-stores-5-slower)) |
| **Timers:** a frame of 566,108.23 cycles on every console with one crystal | the frame, and a 64th of the polling loop's own step | ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them), [Timing stories](time.md#what-cost-us-the-most-time)) |
| **Timers:** a frame of 1,287 lines | one read of Timer 1 that came out too low | ([Timing 60](time.md#60-a-read-of-a-timer-can-come-out-too-low-while-the-timer-counts-hblanks-or-dots), [Timing stories](time.md#what-cost-us-the-most-time)) |
| **Timers:** bit 31 leads by another share of a line | another loader, with another GP1(06h) | ([Timing stories](time.md#what-cost-us-the-most-time), [Timing 9](time.md#9-gpustat-bit-31-is-the-lowest-bit-of-the-vram-line-being-shown)) |
| **CPU:** a jump into I_STAT ends differently each time | the upper half is the last word read from RAM | ([CPU 32](cpu.md#32-the-upper-half-of-a-32-bit-read-from-a-16-bit-register), [CPU 39](cpu.md#39-running-code-from-i_stat-and-i_mask)) |
| **CPU:** a console hangs on one harmless load | the address lay past the region's window, a bus error | ([CPU 60](cpu.md#60-the-expansion-regions-windows)) |
| **GTE:** RTPS takes 20 cycles | the timed code and the routine that loads the registers shared cache lines | ([GTE stories](gte.md#what-cost-us-the-most-time), [GTE 64](gte.md#64-how-long-each-command-runs)) |
| **Pads:** a pad answers 00h | most likely the card beside it, still busy with a read that was cut short | ([Ports stories](io.md#what-cost-us-the-most-time)) |
| **Drive:** some consoles refuse GetlocL during a seek | the state the last program left | ([CD 29](cd.md#29-whether-getlocl-is-answered-during-a-seekl-is-a-state-of-the-drive-a-read-turns-it-off-some-restarts-of-the-disc-turn-it-on)) |
| **Drive:** Pauses and positions differ on one console | it had another kind of disc in | ([CD 45](cd.md#45-the-subchannel-q-runs-about-15-or-26-sectors-ahead-of-the-data-depending-on-how-the-disc-was-pressed), [CD stories](cd.md#what-cost-us-the-most-time)) |
| **Any:** the CD reads faster than yesterday | an earlier test's COM_DELAY | ([System Y3](system.md#y3-what-the-bios-leaves-in-the-memory-control-registers), [System stories](system.md#what-cost-us-the-most-time)) |
| **Any:** one console reads the CD and the SPU more slowly from one day on | another pair of values in CD_DELAY and COM_DELAY; who wrote it is open | ([System Y4](system.md#y4-one-scph-7502-changed-its-cd-and-com_delay-values-from-one-start-to-another), [System stories](system.md#what-cost-us-the-most-time)) |

## What cost us the most time

### T24. Five mistakes that came back

**Every chapter has its own stories. Read together, most of them are one of five.**

1. **We took a state for a trait.** A difference between consoles that held in run after run was what an earlier program had left: in the drive's GetlocL ([CD 29](cd.md#29-whether-getlocl-is-answered-during-a-seekl-is-a-state-of-the-drive-a-read-turns-it-off-some-restarts-of-the-disc-turn-it-on)), in the sound chip's ring ([SPU 59](spu.md#59-the-capture-ring-raises-irq9-only-when-its-position-has-no-fraction-left-over)), in the GPU's waiting time ([GPU 73](gpu.md#73-new-gpu-fills-and-what-gp003h-does)), in the DMA registers after power-on ([System Y11](system.md#y11-registers-and-chip-memory-outlive-a-short-time-without-power)). What gave it away: two units of one model on opposite sides ([SPU stories](spu.md#what-cost-us-the-most-time)), a console that changed overnight ([GPU stories](gpu.md#what-cost-us-the-most-time)), a test that set the state itself ([CD stories](cd.md#what-cost-us-the-most-time)).
2. **We measured our own loop.** The frame that was a share of the polling step ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them)), the length of /ACK that was a count of instructions ([Ports stories](io.md#what-cost-us-the-most-time)), the upload that took one turn longer because the test looked too seldom ([DMA D43](dma.md#d43-scph-1000-and-1001-beside-an-upload-the-cpus-loads-are-3-faster-its-stores-5-slower)). That many logs agree says that the loop is the same, not that the number is right. ([Timing stories](time.md#what-cost-us-the-most-time))
3. **The code wasn't where we thought.** Timed code that shared cache lines with its caller ran cold every time. It happened in the GPU's tests ([GPU stories](gpu.md#what-cost-us-the-most-time)) and in the GTE's. ([GTE stories](gte.md#what-cost-us-the-most-time)) In the expansion port's the timed rows were longer than the whole cache. ([System stories](system.md#what-cost-us-the-most-time)) The header of a test can't tell you; the built program can.
4. **A test that couldn't show it.** Two channels that never ask together show no priority. ([DMA stories](dma.md#what-cost-us-the-most-time)) Zeros in a matrix show no late read of a register. ([GTE stories](gte.md#what-cost-us-the-most-time)) Very short blocks showed a race and not the rule. ([DMA M59](dma.md#m59-an-odd-number-of-mono-blocks-upsets-the-next-command), [DMA stories](dma.md#what-cost-us-the-most-time)) "No effect" is a statement about the test first.
5. **A rule that fits everything and is wrong.** One free start value for each row hid a wrong table of the noise. ([SPU stories](spu.md#what-cost-us-the-most-time)) The timers' rule fitted 583 rows with five dots on the wrong side. ([Timing stories](time.md#what-cost-us-the-most-time)) One cost for a cache line came out right because two errors cancelled. ([GPU stories](gpu.md#what-cost-us-the-most-time)) The first fell when all rows had to share one start value, the other two when they met inputs that they hadn't been made on.

A sixth is on the readers' side: right numbers under a wrong name. In more than a third of the drive's findings a fresh reader found that the text said something else than the test did. ([CD stories](cd.md#what-cost-us-the-most-time)) No script finds that, on this page either.

## In which order to build

### T25. The order we advise, and a test for each step

**This order is our advice, not a measurement. Build from the inside out: what everything else is timed with has to be right first.** A step is done when its tests print what the consoles printed. The logs of every console lie in `consoles/`.

| Step | What | Tests to run | Don't go on before |
|---|---|---|---|
| 1 | CPU, instructions and the load delay | `fuzz-cpu`, its last column only, the hash of the values | every hash is right in the 2,583 programs that don't read HI or LO before writing them; the other 1,513 (our sum) of the 4,096 depend on what ran before. ([CPU 56](cpu.md#56-what-a-program-computes-around-the-load-delay)) The test has no jumps but the call and the return, no `mult` or `div` and no `lwl`, `lwr`, `swl` or `swr`: those need tests of their own ([CPU 53](cpu.md#53-what-warm-code-costs-as-rules)) |
| 2 | Timer 2 on the system clock, because all other tests read it | `timer2-lap` | a lap is T + 2 ([Timing 51](time.md#51-with-reset-at-target-a-lap-is-8t-on-the-system-clock--8-t--2-on-the-system-clock)) |
| 3 | Warm code: loads, store queue, on-chip registers | `load-use`, `pair-warm`, `wb-drain` | the pairs are exact but for a few in a thousand ([CPU 2](cpu.md#2-a-load-from-ram-doesnt-stall-the-cpu-for-its-whole-length), [CPU 16](cpu.md#16-how-deep-it-is-and-how-fast-it-drains), [CPU 53](cpu.md#53-what-warm-code-costs-as-rules)) |
| 4 | Cold code: line fills | `pair-cold`, `line-fill` | a cold line costs 9 and a warm one 4 ([CPU 11](cpu.md#11-what-a-miss-costs), [CPU 54](cpu.md#54-what-cold-code-costs-as-rules)) |
| 5 | The refresh | `refresh-io`, `refresh-store` | a read moves by 6, 5, 4 ... 1 over it, and a row of stores is cut ([CPU 22](cpu.md#22-when-it-comes-and-what-it-costs-a-read), [CPU 24](cpu.md#24-what-it-costs-a-store)) |
| 6 | Slow regions and their registers | `slow-read`, `exp1-read`, `mem-delay` | each setting gives its length ([CPU 59](cpu.md#59-how-long-a-slow-regions-read-takes-by-its-delaysize-register), [CPU 30](cpu.md#30-com0-on-the-cd-and-the-spu)) |
| 7 | GTE: results, then lengths | `fuzz-gte`, `gtebr`, `c001` and the lists behind it, `gte-latch-cached` | all bits by `fuzz-gte`, whose times are too coarse for the lengths; the 22 lengths by the lists; then the late reads, at least as late as `gte-latch-cached` has them ([GTE 64](gte.md#64-how-long-each-command-runs), [GTE 48](gte.md#48-when-a-running-command-reads-its-registers)) |
| 8 | The picture's clock, VBlank, Timers 0 and 1 | `pal-line`, `line-split`, `vblank-edge`, `gp1-reset`, `gpustat31`, `pal-dots`, `t1-vedges` | 263 lines of 2,152.5 cycles (`pal-line` itself prints 566,108.23 for the frame), bit 31 with the line, whole dots on Timer 0, and Timer 1's modes with VBlank ([Timing 3](time.md#3-an-ntsc-line-is-34125-video-clocks-21525-cycles-and-a-frame-263-of-them), [Timing 8](time.md#8-timer-0-counts-whole-dots-the-same-number-on-every-line), [Timing 9](time.md#9-gpustat-bit-31-is-the-lowest-bit-of-the-vram-line-being-shown), [Timing 48](time.md#48-gp100h-restarts-the-pictures-timing-down-and-across), [Timing 54](time.md#54-vblank-begins-on-the-line-y2-and-ends-on-the-line-y1), [Timing 57](time.md#57-timer-1s-sync-modes-on-the-system-clock-follow-vblank)) |
| 9 | Interrupts | `irq-unmask3` | 3 instructions warm, 2, 1, 4, 3 cold ([CPU 63](cpu.md#63-an-interrupt-that-was-waiting-when-it-is-unmasked)) |
| 10 | DMA: the start, DMA6, DICR | `dma-rates`, its OTC rows, and `dma-dicr-ack` | a read behind an OTC of N words comes back N + 16 cycles after the start, plus the refreshes and the rows of memory, and DICR's flags and bit 31 go as they should ([DMA D40](dma.md#d40-an-otc-doesnt-stop-the-cpu-only-its-next-read-over-the-bus), [DMA D51](dma.md#d51-dicr-step-by-step)) |
| 11 | GPU: the pixels | `fuzz-gpu` | all 2,048 programs match ([GPU 61](gpu.md#61-one-set-of-rules-gives-every-pixel-of-2048-random-programs)) |
| 12 | GPU: FIFO, ready bits, then the drawing times | `fifo-burst`, `gpu-fifo-cpuover3`, `gpu-stat28`, `gpu-dmastream`, `gpu-shape-time` | words past the FIFO are lost at the same number, and bits 26 and 28 tell a lone drawing from two ([GPU 17](gpu.md#17-a-full-fifo-doesnt-stop-the-cpu-new-words-overwrite-old-ones), [GPU 20](gpu.md#20-the-cost-of-one-primitive-in-a-linked-list), [GPU 71](gpu.md#71-new-gpu-a-flat-rectangle), [GPU 75](gpu.md#75-old-gpu-simpler-laws-exact-for-nearly-every-shape), [GPU 83](gpu.md#83-while-one-drawing-runs-bit-28-says-whether-another-one-waits)) |
| 13 | SPU: the voices bit for bit | `spu-adpcm`, `spu-envring`, `fuzz-spu`, `spu-noise`, `spu-reverb` | the capture ring holds the same samples, the noise the same steps, and the reverb's work area the same halfwords ([SPU 44](spu.md#44-the-adpcm-decoder-bit-for-bit-two-products-each-cut-to-a-whole-number), [SPU 47](spu.md#47-the-envelope-runs-on-one-free-counter-for-all-voices-and-steps-in-the-middle-of-its-period), [SPU 50](spu.md#50-the-noise-generator-ticks-unevenly-the-step-bits-add-ticks-they-do-not-shorten-a-timer), [SPU 64](spu.md#64-the-reverbs-arithmetic-bit-for-bit)) |
| 14 | SPU: when things show, interrupts, DMA4 | `spu-latch`, `spu-koff2`, `spu-busy`, `spu-irqgap`, `spu-statx-tail`, `spu-dma` | SPUSTAT changes once a sample, Key On is taken at the same place, and each voice's interrupt comes at its turn ([SPU 8](spu.md#8-a-dma-writes-last-halfwords-are-still-on-their-way-when-dma4-is-done), [SPU 12](spu.md#12-spustat-is-refreshed-once-a-sample), [SPU 23](spu.md#23-a-key-on-is-taken-on-a-two-sample-grid-and-the-grid-sits-one-of-two-ways), [SPU 41](spu.md#41-after-a-dma-write-spustat-bits-7-and-9-fall-then-rise-once-polling-bit-7-alone-fails-on-a-short-block), [SPU 54](spu.md#54-each-voice-has-its-own-24-cycles-of-the-sample-and-its-irq-and-envx-follow-the-voice-numbers), [SPU 60](spu.md#60-key-on-and-key-off-are-read-at-the-end-of-the-sample-and-stores-that-wait-in-line-push-them-back)) |
| 15 | MDEC: pictures, then time and buffers | `fuzz-mdec`, `mdec-time2`, `mdec-reset2`, `mdec-phgate6` | 512 cycles a block, and the old words come out behind a short command ([DMA M41](dma.md#m41-a-block-takes-512-cycles-whatever-is-in-it), [DMA M45](dma.md#m45-from-halfwords-to-coefficients-to-64-samples), [DMA M47](dma.md#m47-the-input-buffer-keeps-old-words-and-a-short-command-decodes-them), [DMA M49](dma.md#m49-the-seven-cycles-behind-a-reset)) |
| 16 | Pads and cards | `ack-per-device`, `pad-ack-hist`, `card-fetch2` | the flag and /ACK come where that accessory gives them ([Ports 1](io.md#1-the-receive-flag), [Ports 2](io.md#2-the-place-of-a-pads-ack), [Ports 20](io.md#20-how-long-a-card-fetches-a-sector)) |
| 17 | CD: answers and sectors | `cd-ack-times`, `cd-int1-spread`, `cd-queue`, `cd-race` | floor and spread are those of a console ([CD 2](cd.md#2-a-commands-first-response-arrives-05-to-64-ms-after-the-write-and-the-spread-is-wide), [CD 10](cd.md#10-sectors-arrive-on-a-steady-clock-with-up-to-about-34000-cycles-of-jitter-per-interval-at-both-speeds), [CD 11](cd.md#11-a-getstat-written-just-before-a-sector-is-due-beats-it-only-if-it-is-early-enough), [CD 14](cd.md#14-the-buffer-holds-eight-sectors-int1-shows-the-slot-after-the-last-one-read-then-the-newest-sector)) |
| 18 | CD: the head and the disc | `cd-seek-path6`, `cd-seek-phase`, `cd-speed`, `cd-init` | times fall into groups a turn apart ([CD 23](cd.md#23-the-same-seek-takes-one-of-a-few-separate-times-sectors-and-disc-turns-apart), [CD 33](cd.md#33-an-init-sent-right-after-another-init-takes-about-124-ms-right-after-a-read-or-a-seek-longer-and-after-a-stop-the-spin-up-time), [CD 35](cd.md#35-a-read-or-seek-sent-soon-after-a-speed-change-completes-at-a-fixed-time-after-the-setmode-not-after-its-usual-time), [CD 48](cd.md#48-a-short-seek-ends-when-the-disc-brings-the-target-round-a-rule-for-its-time)) |
| 19 | Parts together | the DMA's blocks and priorities: `mdec-dma01`, `dma-tie6`, `dma-tie24p`, `gpu-dma-hold`; then `mdec-cddma`, `cd-dma3grid`, `dma-arb`, `cd-xa`, `cd-game-steps` | a held read comes back at the block's end, the right channel goes first, and whole sequences lie in the consoles' range ([DMA D42](dma.md#d42-the-priorities-work-at-equal-priority-the-channel-served-longest-ago-goes-first), [DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two), [DMA D55](dma.md#d55-dma3-finishes-beside-a-running-mdec), [CD 66](cd.md#66-dma3-starts-about-four-instructions-after-its-chcr-store-a-timer-read-before-that-goes-first), [DMA D41](dma.md#d41-what-the-cpu-does-during-an-upload-changes-the-uploads-time), [CD 61](cd.md#61-the-xa-filter-bit-alone-keeps-real-time-audio-from-the-host-and-an-xa-sector-is-heard-before-the-next-int1), [CD 68](cd.md#68-a-file-search-pause-seekl-one-to-four-sectors-on-readn-pause)) |

### T26. Why in this order

**Every test uses the CPU to look at the clock, to start the part, and to wait until it is done. If the emulator's CPU takes the wrong time for those three, every number behind them is wrong too, and by an amount that changes with the code.** The three are a load, a store and a loop.

- Nearly all times in these chapters were read with Timer 2 on the system clock, by a program on the CPU. ([CPU conventions](cpu.md#conventions), [SPU conventions](spu.md#conventions), [GPU conventions](gpu.md#conventions)) Two such reads with nothing between them are 4 cycles apart in the cache ([CPU conventions](cpu.md#conventions)) and 8 uncached. ([CPU 35](cpu.md#35-two-timer-reads-in-uncached-code))
- A DMA's numbers are the times at which a held read comes back. ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two)) So the read has to be right first.
- The GPU's times contain how fast the words were stored: the same triangle finishes 4 to 7 cycles later when its words come back to back. ([GPU 81](gpu.md#81-words-stored-back-to-back-finish-4-to-7-cycles-later-than-spaced-words))
- The MDEC's hang behind a reset depends on whether the code is in the cache. ([DMA M49](dma.md#m49-the-seven-cycles-behind-a-reset), [DMA stories](dma.md#what-cost-us-the-most-time)) The decoder may be right and the CPU wrong.
- The drive comes last because it needs none of the others to the cycle. Its answers spread over tens of thousands of cycles. ([CD 2](cd.md#2-a-commands-first-response-arrives-05-to-64-ms-after-the-write-and-the-spread-is-wide))

Don't fit a later part to hide an earlier one's error. If a number of the GPU can only be reached by changing the CPU's loads, one of the two is wrong, and the CPU's tests say which.

## What varies, and how to test against it

### T27. What is exact and what is a spread

**Some parts need exactly the same time each time, and on nearly every console: the processor, its calculator for 3D (GTE), the copying machine (DMA) and the film decoder (MDEC). The CD drive never does. Between them lie parts that are exact once you know where they stood at the start.**

| Exact to the cycle, the same on every console | Exact once the starting place is known | A spread |
|---|---|---|
| CPU, cache and bus ([CPU 1](cpu.md#1-do-the-models-differ)) | sound: the sample's edge ([SPU 25](spu.md#25-the-spus-sample-clock-and-the-dram-refresh-keep-their-distance-through-a-power-on-and-get-a-new-one-at-the-next)), class A or B ([SPU 23](spu.md#23-a-key-on-is-taken-on-a-two-sample-grid-and-the-grid-sits-one-of-two-ways)) | the drive's answers: floor about 18,400, mean near 40,000, now and then more than 100,000 ([CD 2](cd.md#2-a-commands-first-response-arrives-05-to-64-ms-after-the-write-and-the-spread-is-wide)) |
| GTE lengths ([GTE 64](gte.md#64-how-long-each-command-runs)) | drawing in the picture: tied to Timer 0 the runs agree within about 1 cycle, free they differ by up to dozens ([GPU 31](gpu.md#31-short-timings-in-the-picture-differ-from-run-to-run-unless-the-start-is-tied-to-the-line)) | the interval between two sectors ([CD 10](cd.md#10-sectors-arrive-on-a-steady-clock-with-up-to-about-34000-cycles-of-jitter-per-interval-at-both-speeds)) |
| the MDEC: ten logs of five units alike to the cycle ([DMA M41](dma.md#m41-a-block-takes-512-cycles-whatever-is-in-it)) | a pad's receive flag, by the baud timer's place ([Ports 1](io.md#1-the-receive-flag)) | seeks: groups a turn apart ([CD 23](cd.md#23-the-same-seek-takes-one-of-a-few-separate-times-sectors-and-disc-turns-apart)) |
| DMA blocks ([DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two)) | anything beside a refresh ([CPU 22](cpu.md#22-when-it-comes-and-what-it-costs-a-read)) | a DualShock's /ACK: two places, with shares ([Ports 2](io.md#2-the-place-of-a-pads-ack)) |

**The exceptions on the left** are the oldest consoles: an SCPH-1000's GTE reads its registers a cycle sooner ([GTE 48](gte.md#48-when-a-running-command-reads-its-registers)), and on the SCPH-1000 and 1001 the CPU's loads and stores beside an upload differ by 3 and 5%. ([DMA D43](dma.md#d43-scph-1000-and-1001-beside-an-upload-the-cpus-loads-are-3-faster-its-stores-5-slower)) When the CPU fetches the MDEC's words, the SCPH-1000 loses more of them than the others. ([DMA M51](dma.md#m51-at-24-bpp-a-cpu-read-gets-half-a-word-of-the-next-block))

**Exact doesn't mean without surprises.** Now and then a read of Timer 1 on the HBlank clock is too low, a mix of old and new bits, on 9 of the 10 units that ran the test. ([Timing 60](time.md#60-a-read-of-a-timer-can-come-out-too-low-while-the-timer-counts-hblanks-or-dots))

### T28. How to test against a spread

**One run of a console isn't the truth, it is one draw. Compare your emulator with all the draws you have, and make it draw too.**

1. **Look at the shape first.** One value, two values, or a cloud? A DualShock's /ACK comes at one of two places, and a mean of the two is a time that no pad shows. ([Ports 2](io.md#2-the-place-of-a-pads-ack))
2. **When a share differs between consoles, ask first what it is a share of.** How often a sector follows a command's answer at once seemed to go by console, until the tries in which no sector was due yet were taken out. ([CD stories](cd.md#what-cost-us-the-most-time))
3. **Compare the floor, the middle and the tail,** not the mean alone. The drive's answer has a hard floor and a long tail. ([CD 2](cd.md#2-a-commands-first-response-arrives-05-to-64-ms-after-the-write-and-the-spread-is-wide))
4. **Put the jitter where it belongs.** A long interval between two sectors is followed by a short one, so the error is the sector's, not the interval's. ([CD 10](cd.md#10-sectors-arrive-on-a-steady-clock-with-up-to-about-34000-cycles-of-jitter-per-interval-at-both-speeds))
5. **Tie the start.** Wait for the edge of the thing you measure against: SPUSTAT bit 11 for sound ([SPU conventions](spu.md#conventions)), Timer 0 for a drawing in the picture ([GPU 31](gpu.md#31-short-timings-in-the-picture-differ-from-run-to-run-unless-the-start-is-tied-to-the-line)).
6. **Set every register you depend on,** before each test ([T22](#t22-what-is-left-over-from-before)). Then run the test behind two different programs. If the numbers differ, one is missing.
7. **Take two units before you name a model,** and write down the unit and the disc. ([System Y2](system.md#y2-the-model-number-doesnt-tell-you-the-gpu), [CD 45](cd.md#45-the-subchannel-q-runs-about-15-or-26-sectors-ahead-of-the-data-depending-on-how-the-disc-was-pressed), [CD conventions](cd.md#conventions))
8. **An emulator that gives one number each time is a console that was never switched off.** Give it the draws of [T3](#t3-what-is-new-at-every-start), and compare the spreads.

## Open

What nobody here knows yet where two parts meet. The chapters' own lists have more, with the tests that would tell.

- **Interrupts end to end.** How long a new one takes from I_STAT to the handler's first instruction ([CPU Open](cpu.md#open)), IRQ7's own delay ([Ports Open](io.md#open)), two interrupts in one cycle, and IRQ0's place to the cycle. ([Timing Open](time.md#open))
- **An interrupt that falls on a GTE command.** psx-spx says that the command runs twice if the handler returns to it. We have no log. ([GTE Open](gte.md#open))
- **What one access of the CPU costs a DMA, one by one,** and why a store costs an upload more than a load. ([DMA Open](dma.md#open), [DMA D41](dma.md#d41-what-the-cpu-does-during-an-upload-changes-the-uploads-time))
- **Why loads and stores beside an upload differ by 3 and 5% on the SCPH-1000 and 1001.** ([DMA D43](dma.md#d43-scph-1000-and-1001-beside-an-upload-the-cpus-loads-are-3-faster-its-stores-5-slower), [DMA Open](dma.md#open))
- **Three DMA channels that wait at once with equal numbers,** and why two blocks run together when all three numbers differ. DMA5, and SyncMode 3. ([DMA Open](dma.md#open), [DMA D42](dma.md#d42-the-priorities-work-at-equal-priority-the-channel-served-longest-ago-goes-first), [DMA D44](dma.md#d44-a-block-holds-the-bus-for-its-words-plus-6-to-8-cycles-and-the-cpu-gets-in-between-two))
- **Loads through KSEG1 behind waiting stores:** whether they wait for every store before them or only for those in their own 64 bytes. Every one is likely, not settled. ([GTE 68](gte.md#68-how-far-these-rules-go), [CPU Open](cpu.md#open))
- **The GTE and the slow regions:** LWC2 from the CD or the SPU. ([GTE Open](gte.md#open))
- **Stores to slow regions:** how long they hold the bus. ([CPU Open](cpu.md#open), [System Open](system.md#open))
- **The GPU and the CPU's stores:** when the old GPU loses a word behind an upload. ([GPU Open](gpu.md#open))
- **A sprite's texels and the picture:** what a fetch costs a semi-transparent sprite. ([GPU Open](gpu.md#open))
- **What the MDEC does in the 4 cycles behind a table,** and whether a command written right after the status shows idle is always taken. One row takes a command that by the rules comes too early. ([DMA M53](dma.md#m53-behind-a-table-the-mdec-loses-what-reaches-it-in-the-next-3-cycles), [DMA Open](dma.md#open))
- **SPUSTAT's request bits between the blocks of a DMA read.** ([SPU Open](spu.md#open))
- **Where the capture ring stands right after power-on.** ([SPU Open](spu.md#open))
- **What a game finds in the registers when the BIOS starts it from a disc,** and who leaves 00020943h and 0000132Ch behind. ([System Open](system.md#open))
- **How long a console remembers without power** when nothing is plugged in. ([System Open](system.md#open))
- **What a start by hand leaves in the drive** that a start by the runner doesn't. ([CD Open](cd.md#open), [CD stories](cd.md#what-cost-us-the-most-time))
