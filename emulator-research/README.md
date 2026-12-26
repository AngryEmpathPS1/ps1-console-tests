# Emulator research

What the logs in [`consoles/`](../consoles/README.md) show about the original PlayStation. Each finding gives the numbers, the tests behind them, and the consoles and run counts. You can also [search all of it](https://angryempathps1.github.io/ps1-console-tests/).

There are two ways in, and both lead to the same findings:

- **By part**: the chapters below.
- **By console**: [each model's page](consoles/README.md) says what is different on it, and [the comparison](comparison.md) shows all of them side by side.

## By part

| Part | What is in it | Findings | State |
|---|---|---:|---|
| **[Everything together](together.md)** | Start here if you are building an emulator: how the parts work on each other. Which clock each runs on, who holds the bus and who waits, one frame of a game and of a film, and in which order to build. With a file for programs: [together.json](together.json). | 28 parts, no findings of its own | new (2026-12-25), written from the other chapters. It measures nothing itself; a script checks that every number stands in the finding it names |
| **[CD-ROM drive](cd.md)** | Seeking, reading, pausing, spinning up, the lid, music discs, no disc: what the drive does and how long it takes. With a file for programs: [cd.json](cd.json). | 71 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[Graphics](gpu.md)** | What the GPU draws, pixel by pixel, and how long it takes: polygons, sprites, fills, copies, the command FIFO, uploads and downloads, and the two graphics chips. With a file for programs: [gpu.json](gpu.json). | 78 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[Sound](spu.md)** | Sound memory, voices, envelopes, reverb, the capture buffers and CD audio. With a file for programs: [spu.json](spu.json). | 74 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[Processor and memory](cpu.md)** | What an instruction, a load, a store and cold code cost, multiply and divide, the instruction cache, the store queue, main memory and its refresh. With a file for programs: [cpu.json](cpu.json). | 54 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[DMA and movies (MDEC)](dma.md)** | The seven DMA channels, who gets the bus and for how long; and the decoder for films, from its input to the pixels. With a file for programs: [dma.json](dma.json). | 34 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[3D math unit (GTE)](gte.md)** | What each command computes, how long it takes, who waits for it, and what a register gives back meanwhile. With a file for programs: [gte.json](gte.json). | 26 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[Timers and the screen's timing](time.md)** | How long a line and a frame last on which console, HBlank and VBlank, and what the three timers count, stop and lose. With a file for programs: [time.json](time.json). | 25 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[Controllers, cards and serial port](io.md)** | Pads, memory cards, the Multitap, the PocketStation and the serial port, on the wire. With a file for programs: [io.json](io.json). | 33 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[The consoles: models, start and memory control](system.md)** | Which console has which parts, what a program finds at its start, the memory control registers, and one table of everything that differs between consoles. With a file for programs: [system.json](system.json). | 12 | new (2026-12-25), every finding worked out again by a fresh reader |

407 findings in all. **New, checked twice**: written anew, every number can be taken out of the logs again by a script, and a second AI tried to prove it wrong.

## Run it yourself

**[How to build the rig](rig/README.md)** that took these logs: the cable, the Pico programs, the test runner, and how to compare your console with ours.

## How far to trust this

An AI wrote these chapters, and another AI checked them. That is not a check by a person. The logs are the evidence: if a finding and a log disagree, the log wins, and please [say so](https://github.com/AngryEmpathPS1/ps1-console-tests/issues).

**The CD-ROM chapter** (2026-12-25). `node emulator-research/check.js`, run in the top folder of a checkout, takes every number out of the logs again and counts the runs again. It needs only Node.js. A separate AI read the chapter against the logs twice. Finding 29 was rewritten after that, from tests run on 2026-12-25, and read a third time. The corrections of all three readings are in. `recheck.js` works the tables of finding 29 and of some others out again with separate code. Findings 1 to 42 keep their numbers, and each one that changed says so.

**The other chapters** were written on 2026-12-25 and made the same way. An AI wrote each one. Other AIs, which had not seen that work, then went through its findings with the logs and the tests' sources. Where they speak of a real fault, the numbers themselves were nearly always right; the text said too much about them, left out a condition, or gave them the wrong name. Now and then a rule was wrong. All the faults below are corrected. **No human has checked any of these chapters.** To check the numbers of one yourself, put its name behind the command: `node emulator-research/check.js gpu`.

- **[Everything together](together.md)**, a guide and the place to start if you are building an emulator. It has no findings of its own: an AI wrote it from the nine other chapters alone. A program checks that every number in it stands in the finding it names. A second reader, which had seen none of the work, went through every part and found eighteen real faults, then five more in the corrected text. Those are mended too, and it has read the last changes as well. No human has checked it.
- **[Graphics](gpu.md)** (78 findings). The rules for every dot are also written as a program. It draws the same 2,048 random pictures as the consoles do. Four readers who had never seen the chapter worked out all its findings again and found a real fault in 42. They read the corrections and asked for more in 27. One of them read those 27 once more and agreed to all but two; these two now have that reader's own text. A fifth reader, new to the chapter, worked them out again; one stands, the other needed one correction.
- **[Sound](spu.md)** (74 findings). The rules are also written as programs and compared with every sample the consoles printed. Every finding was worked out again by at least one reader who had never seen the chapter. In two draws of 15 findings they found a real fault in 4 and in 6, and in the other 44 in 18. Most corrections were worked out again too, but nine were only read or not looked at. A further reader, new to the chapter, then worked those nine and the last changes out again. One finding (68) needed a correction.
- **[Processor](cpu.md)** (54 findings). The rules for how long code takes are also written as programs, and the page says how often they are exact. A first reader found something wrong or unclear in 21 findings. Three new ones then found a real fault in 24. They read the changes to their own findings and named nine that still weren't right. The last changes to those have been read and agreed to as well. Trust the tables here more than the sentences.
- **[Pads, memory cards and serial ports](io.md)** (33 findings). Two readers took half each and found a real fault in 21. They read the corrections and found five still wrong. Those are mended. A third reader checked them and found one more sentence to correct, which is mended too. Many findings here rest on one accessory or one run.
- **[DMA and the MDEC](dma.md)** (34 findings), the parts that move data and decode films. The film decoder is also written as a program, and it gets all of 1,024 random pictures right, on eight consoles. Two readers took half each and found a real fault in 17. They read the corrections and named 13 where something was left. A third reader, new to the chapter, then worked most of the last changes out again and found one sentence wrong (M49). Parts of M59 only its author and one of the first two have checked.
- **[Timers and the screen's timing](time.md)** (25 findings). Two readers took half each and found a real fault in 13. The largest was a rule for where the pause at the end of a line begins: it was wrong at some picture widths. They read the corrected text and named more, which is changed too. One finding (59) was written anew after that from new tests, and one of the two read it again. A third reader, new to the chapter, then checked every place changed last and found no fault; two small things it could not check.
- **[3D math, the GTE](gte.md)** (26 findings). The commands are also written as a program, and it gives the same results as the consoles for 3,781 random programs. Two readers took half each and found a real fault in 15. They read the changes to their own findings and named seven places where more was wrong. A third reader looked at the changes made after that and found three slips more. Those are mended, and it checked the newest part of that against the logs too.
- **[The consoles themselves](system.md)** (12 findings): which console has which parts, what a program finds when it starts, and one table of everything in all chapters that differs between consoles. That table is collected from the other chapters by a program. One reader went through all of it and found a real fault in 9 findings, mostly in who had written a value: the console's own start program, or one of ours. It read the corrected text and named small faults in three findings and three rows of the table. Those are mended, and nobody has read them since. Several findings here rest on one to three consoles.

Many results rest on few runs, and a few on one unit or one run. Each finding says which. Where a mechanism is given it is an explanation of the numbers, not something a log shows directly.

## Against psx-spx

Every finding of the older chapters was also compared with three texts: nocash's own, the `stable` branch of [psx-spx](https://github.com/psx-spx/psx-spx.github.io), and its `master` branch ("dev" here), read on 2026-10-30. Dev moves quickly and its pages say most recent changes are AI-written and not all reviewed.

| Chapter | Findings | Already there | There, this adds numbers, models or conditions | In none of the three | One of them says otherwise |
|---|---:|---:|---:|---:|---:|
| CPU and bus | 52 | 9 | 22 | 18 | 3 |
| GPU and MDEC | 60 | 13 | 24 | 16 | 7 |
| SPU | 43 | 5 | 23 | 9 | 6 |
| Ports and serial | 26 | 4 | 16 | 2 | 4 |
| Total | 181 | 31 | 85 | 45 | 20 |

These are one reader's calls and "in none of the three" means a text search found nothing, so treat them as a guide. The CPU, SPU, GPU and ports rows count the 52, 43, 60 and 26 findings of the chapters as they were. The CD-ROM chapter's 71 findings, the ports chapter's 33, the 34 on DMA and the MDEC, the 25 on the timers and the screen, the 26 on the GTE, the 12 on the consoles themselves and the new CPU, SPU and GPU ones have not been counted this way. Where one of them compares itself with nocash's text, it has a line that begins with "psx-spx".

### Where they disagree

Which text says what, and what the logs show. Details are in the finding named.

| Finding | Text | It says | The logs show |
|---|---|---|---|
| CPU-14 | dev (until 2026-11-15) | a RAM load with LDSCH off costs about 2 more | 4 more (seven units); dev now says the same |
| CPU-18 | all | a read waits for a queued store to the same location | it waits for a queued store within its own 64 bytes |
| CPU-37 | stable, dev | CAUSE.CE unchanged except on Coprocessor Unusable | after a bus error, bits 26-27 of the opcode one behind EPC; nocash says opcode bits 26-27 |
| CPU 58 | stable, dev | a miss with a matching tag refills the whole line | only the words from the missed one on |
| GPU 73 | dev | GP0(03h) unknown | a wait of 0 to 15 cycles after each row's writes, on the new GPU only; nocash has the slowing without a law |
| GPU 90 | all | the old GPU fails DMA to VRAM above 10h-word blocks | both GPUs lose data in 20h- and 40h-word blocks, none in 8 or 10h, at 3 to 10% of the frame's places: mostly where the upload starts just as a screen line does. So gpu-version's result depends on where its upload lands |
| GPU 9, now [timing 9](time.md) | all (dev until 2026-11-12) | GPUSTAT.31 always zero during VBlank | the low bit of the display Y; dev now says the same |
| GPU 24 | nocash | old GPUs run at about 60% of the new speed | 1.0 to 3.0 times as slow, by primitive |
| GPU 34 | nocash | new-GPU masked copy figures | about a quarter of a cycle a pixel more |
| GPU 50 | dev | GPUSTAT.25 reads 0 at about 11 words queued | 9 counted, as nocash says: word 10 written (seven units) |
| GPU 51 | nocash | a quad leaves its last vertex in the FIFO | all its words but one vertex's |
| GPU 56 | dev | 0000h texels cached 0.04 cycle a pixel faster on v2 | 0.02 |
| SPU 6 | all | Rep types write eight halfwords | 4, 2 and 1 locations, differing by board group |
| SPU 11 | all | STATX bit 9 DMA read, bit 8 DMA write | bit 9 write, bit 8 read |
| SPU 28 | nocash | Key On copies start address to repeat address | it does not, as dev says |
| SPU 33 | all | writes to 1DBCh seem to have no effect on sound | on some units a write stopped all voices: one SCPH-7501 here, an SCPH-5501 and an SCPH-9002 on a re-run |
| SPU 41 | dev | polling bit 7 after CHCR goes idle keeps every byte | a 32-halfword block lost most of itself in 74 of 104 trials: bit 7 had not fallen yet (seven units) |
| SPU 42 | dev | exponential decrease stops at F001h; the Phase bit seems to have no effect | Phase 0 goes to 0; Phase 1 stops at a level set by the rate (seven units) |
| CD 20 | nocash, stable | Read after Pause resumes at the most recent sector | one before, as dev says, in 62 of 77 runs; the most recent one in 15 runs on three consoles, all started by hand |
| CD 27 | nocash | ReadTOC takes about 1 second | about 1 s only near the start of the disc; up to 9.0 s from 90% of the way out |
| CD 29 | all | GetlocL fails during a seek | always during a SeekP. During a SeekL it fails once a read has delivered a sector; after a Stop and Init it can be answered, by where the head stood at the Stop |
| CD 39 | all | SCEx strings only in the lead-in | on some discs also with the head at 00:02:00, on others not; never at 00:03:00 |
| CD 42 | all | RAM 060h increments at about 16 Hz (or another rate when spinning) | 839 to 1,008 a second |
| DMA D40 | nocash | the CPU is stopped during DMA; running it from the cache isn't supported | it runs on from its cache until it needs the bus; dev says the same |
| DMA D42 | nocash | at equal priority the channel number decides, DMA6 first | the channel served longest ago goes first; dev says the same |
| DMA D47 | nocash | about 17 clocks for 16 words, for the row address | far less: a new row costs 4 or 5 cycles, and comes only every 256 words |
| MDEC M42 | all | 16 bits for the number of words | 15 can be used |
| MDEC M44 | dev | at 15 bpp the 8-bit colour is rounded again | one rounding |
| MDEC M57 | nocash | while output is waiting, the status names the output's block | it names the block that is being decoded or waited for; dev says the same |
| Timing 5 | nocash | 3406 video clocks a line in PAL mode, with a question mark | 3,405; dev says the same |
| Timing 51 | nocash | with reset at target the counter goes up to and including the target | a lap is target + 2 cycles on the system clock, 8 x target on the clock / 8; dev says the same |
| GTE 48 | dev | an SCPH-1000 reads a command's inputs at the same times as later consoles | ours reads DCPL's IR1 and DPCT's three colours a cycle sooner (one unit, three logs) |
| GTE 49 | nocash | a read of a GTE register waits until the command is done | one that comes exactly one cycle too early doesn't wait; dev says the same |
| GTE 56 | nocash | in two places, that RTPS and RTPT limit IR1 to IR3 as if lm = 0 | they obey lm; a third place there and dev say so |
| GTE 60 | dev | 0Ah and 0Eh are RTPS with sf = 0 and lm = 0 | in none of 16 programs; of 05h, 0Bh, 0Fh and 3Ch it holds, but for some FLAG bits |
| GTE 63 | dev | the undocumented codes give the same on an SCPH-1000 | on ours eight of them are NCT, not RTPS (one unit, three logs) |
| GTE 66 | nocash | reading IRGB costs an extra cycle while a command runs | two more when none runs, too |
| Ports 3 | stable | /ACK at least 2 us wide | 42 to 104 cycles (1.2 to 3.1 us), by accessory and by console; a Sony card is the shortest |
| Ports 7 | all | the Multitap's full mode can only be asked for with a pad in slot A | through slot B it works too, with slot A empty (one run) |
| CPU 59 (once Ports: COM0) | all | the COM_DELAY read formula lengthens a read's first bus cycle too | COM0 and COM2 lengthen only what comes after it; dev now adds that the first access doesn't follow the formula |
| System Y1 | dev | an SCPH-1000 answers PRID 1 | ours answers 0 (one unit, four logs) |
| System Y2 | nocash | RAM_SIZE with bit 3 at zero crashes, but for PU-7 and EARLY-PU-8 boards, which have the old GPU | an SCPH-1001 with the new GPU has it at zero and runs (one unit) |
| Ports 18 | nocash | a write to protected sectors 16-55 returns FEh | FDh, on one PocketStation; the dev text has it so |
| Ports 26, 30 | nocash | parity bit 5 of JOY_MODE and SIO_MODE: 0 even, 1 odd, "seems to be vice-versa" | it is: 0 odd, 1 even; stable has it so for SIO1 |

SIO_STAT's timer (bits 11 and up) was in this table until 2026-12-25 and was our mistake: it does count down at the CPU's clock, from half the BAUD value, and our reading had missed whole rounds of it.

CD 18 (the half-set interrupt flag) was in this table until 2026-12-25. It happens, on three early consoles here, but in a few events only. They are too few to give a rate against psx-spx's 1%.

Re-run on six other consoles with these prebuilt tests (2026-11-15: SCPH-1000, SCPH-1001 with the new GPU, two SCPH-5501s, SCPH-7001, PAL SCPH-9002):
- Held: CPU-14, CPU-18, CPU-37, GPU 9, GPU 24, GPU 34, GPU 50, GPU 51, GPU 56, SPU 6, SPU 11, SPU 28, SPU 41, SPU 42, CD 18 and COM0 (now CPU 59). psx-spx dev now says so where it did not ([#244](https://github.com/psx-spx/psx-spx.github.io/pull/244), [#245](https://github.com/psx-spx/psx-spx.github.io/pull/245)). Dev's GPU 9 text was rewritten on 2026-11-12 and already agreed.
- Held on more units than ours: SPU 33 ([issue 2](https://github.com/AngryEmpathPS1/ps1-console-tests/issues/2)).
- Differed: GPU 2, where 64-word blocks did lose halfwords ([issue 1](https://github.com/AngryEmpathPS1/ps1-console-tests/issues/1); dev fixed in [#246](https://github.com/psx-spx/psx-spx.github.io/pull/246)). The reason was where in the frame the upload landed, not the consoles: `gpu-dma-map` maps it, and 32-word blocks lose too (findings GPU 2).
- Not re-run there: CD 20, CD 29, CD 39 and CD 42, which need a game disc, and Ports 3, 7 and 18, which need their own accessories.
