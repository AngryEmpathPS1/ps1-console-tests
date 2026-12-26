# Emulator research

What the logs in [`consoles/`](../consoles/README.md) show about the original PlayStation. Each finding gives the numbers, the tests behind them, and the consoles and run counts. You can also [search all of it](https://angryempathps1.github.io/ps1-console-tests/).

There are two ways in, and both lead to the same findings:

- **By part**: the chapters below.
- **By console**: [each model's page](consoles/README.md) says what is different on it, and [the comparison](comparison.md) shows all of them side by side.

## By part

| Part | What is in it | Findings | State |
|---|---|---:|---|
| **[CD-ROM drive](cd.md)** | Seeking, reading, pausing, spinning up, the lid, music discs, no disc: what the drive does and how long it takes. With a file for programs: [cd.json](cd.json). | 71 | new (2026-12-25), every finding worked out again by a fresh reader |
| **[Graphics, video and movies](gpu.md)** | The two graphics chips, the timing of the picture, what drawing costs, and the movie decoder (MDEC). | 60 | first edition, being redone |
| **[Sound](spu.md)** | Sound memory, voices, envelopes, reverb, the capture buffers and CD audio. | 43 | first edition, being redone |
| **[Processor and memory](cpu.md)** | What loads, stores and cold code cost, the memory refresh, DMA, the timers and the 3D math unit (GTE). | 52 | first edition, being redone |
| **[Controllers, cards, serial port and start-up](io.md)** | Pads, memory cards, the Multitap, the PocketStation, the serial port, and the state a console starts in. | 26 | first edition, being redone |

252 findings in all. **New, checked twice**: written anew, every number can be taken out of the logs again by a script, and a second AI tried to prove it wrong. **First edition**: older text, most of it checked once, being redone the same way.

## How far to trust this

An AI wrote these chapters, and another AI checked them. That is not a check by a person. The logs are the evidence: if a finding and a log disagree, the log wins, and please [say so](https://github.com/AngryEmpathPS1/ps1-console-tests/issues).

**The CD-ROM chapter** (2026-12-25). `node emulator-research/check.js`, run in the top folder of a checkout, takes every number out of the logs again and counts the runs again. It needs only Node.js. A separate AI read the chapter against the logs twice. Finding 29 was rewritten after that, from tests run on 2026-12-25, and read a third time. The corrections of all three readings are in. `recheck.js` works the tables of finding 29 and of some others out again with separate code. Findings 1 to 42 keep their numbers, and each one that changed says so.

**The other chapters** (2026-10-30 to 2026-11-15). Findings 48-60 of the GPU chapter, 50-52 of the CPU chapter and 41-43 of the SPU chapter came a night later, from one unit, and have not had the second pass.

A separate AI pass went through every finding there was before those, the CD-ROM chapter's older ones included, recomputed its numbers from the logs and recounted its runs. It found something to correct in 57 of the 204, mostly ranges and run counts, and those corrections are in.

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

These are one reader's calls and "in none of the three" means a text search found nothing, so treat them as a guide. The CD-ROM chapter's 71 findings have not been counted this way. Where one of them compares itself with nocash's text, it has a line that begins with "psx-spx".

### Where they disagree

Which text says what, and what the logs show. Details are in the finding named.

| Finding | Text | It says | The logs show |
|---|---|---|---|
| CPU-14 | dev | a RAM load with LDSCH off costs about 2 more | 4 more (one unit) |
| CPU-18 | all | a read waits for a queued store to the same location | it waits for a queued store within its own 64 bytes |
| CPU-37 | stable, dev | CAUSE.CE unchanged except on Coprocessor Unusable | opcode bits 26-27 after a bus error, as nocash says |
| GPU 2 | all | the old GPU fails DMA to VRAM above 10h-word blocks | both GPUs lose data in 20h- and 40h-word blocks, none in 8 or 10h, at 3-9% of the frame's places: where the display's fetch holds VRAM. So gpu-version's result depends on where its upload lands: none in our runner's 101 runs, some under psxmon |
| GPU 9 | all | GPUSTAT.31 always zero during VBlank | the low bit of the display Y |
| GPU 24 | nocash | old GPUs run at about 60% of the new speed | 1.0 to 3.0 times as slow, by primitive |
| GPU 34 | nocash | new-GPU masked copy figures | +0.2455 cycle a pixel from 64 wide |
| GPU 50 | dev | GPUSTAT.25 reads 0 at about 11 words queued | 9 counted, as nocash says: word 10 written (one unit) |
| GPU 51 | nocash | a quad leaves its last vertex in the FIFO | all its words but one vertex's (one unit) |
| GPU 56 | dev | 0000h texels cached 0.04 cycle a pixel faster on v2 | 0.019 (one unit) |
| SPU 6 | all | Rep types write eight halfwords | 4, 2 and 1 locations, differing by board group |
| SPU 11 | all | STATX bit 9 DMA read, bit 8 DMA write | bit 9 write, bit 8 read |
| SPU 28 | nocash | Key On copies start address to repeat address | it does not, as dev says |
| SPU 33 | all | writes to 1DBCh seem to have no effect on sound | on some units a write stopped voice 1's capture: one SCPH-7501 here, an SCPH-5501 and an SCPH-9002 on a re-run |
| SPU 41 | dev | polling bit 7 after CHCR goes idle keeps every byte | a 32-halfword block lost most of itself at 6 of 8 phases: bit 7 had not fallen yet (one unit) |
| SPU 42 | dev | exponential decrease stops at F001h; the Phase bit seems to have no effect | Phase 0 goes to 0; Phase 1 stops at a level set by the rate (one unit) |
| CD 20 | nocash, stable | Read after Pause resumes at the most recent sector | one before, as dev says, in 62 of 77 runs; the most recent one in 15 runs on three consoles, all started by hand |
| CD 27 | nocash | ReadTOC takes about 1 second | about 1 s only near the start of the disc; up to 9.0 s from the outer edge |
| CD 29 | all | GetlocL fails during a seek | always during a SeekP. During a SeekL it fails once a read has delivered a sector; after a Stop and Init it can be answered, by where the head stood at the Stop |
| CD 39 | all | SCEx strings only in the lead-in | on some discs also with the head at 00:02:00, on others not; never at 00:03:00 |
| CD 42 | all | RAM 060h increments at about 16 Hz | 839 to 1,008 a second |
| Ports: /ACK | all | /ACK at least 2 us wide | a Sony card and a PocketStation are narrower |
| Ports: COM0 | all | the COM_DELAY read formula | it mispredicts the first access (fit on three values) |
| Ports: BU codes | nocash | a write to protected sectors 16-55 returns FEh | FDh, on one PocketStation; the dev text has FDh too |

SIO_STAT's timer (bits 11 and up) was in this table until 2026-12-25 and was our mistake: it does count down at the CPU's clock, from half the BAUD value, and our reading had missed whole rounds of it.

CD 18 (the half-set interrupt flag) was in this table until 2026-12-25. It happens, on three early consoles here, but in a few events only. They are too few to give a rate against psx-spx's 1%.

Re-run on six other consoles with these prebuilt tests (2026-11-15: SCPH-1000, SCPH-1001 with the new GPU, two SCPH-5501s, SCPH-7001, PAL SCPH-9002):
- Held: CPU-14, CPU-18, CPU-37, GPU 9, GPU 24, GPU 34, GPU 50, GPU 51, GPU 56, SPU 6, SPU 11, SPU 28, SPU 41, SPU 42, CD 18 and COM0. psx-spx dev now says so where it did not ([#244](https://github.com/psx-spx/psx-spx.github.io/pull/244), [#245](https://github.com/psx-spx/psx-spx.github.io/pull/245)). Dev's GPU 9 text was rewritten on 2026-11-12 and already agreed.
- Held on more units than ours: SPU 33 ([issue 2](https://github.com/AngryEmpathPS1/ps1-console-tests/issues/2)).
- Differed: GPU 2, where 64-word blocks did lose halfwords ([issue 1](https://github.com/AngryEmpathPS1/ps1-console-tests/issues/1); dev fixed in [#246](https://github.com/psx-spx/psx-spx.github.io/pull/246)). The reason was where in the frame the upload landed, not the consoles: `gpu-dma-map` maps it, and 32-word blocks lose too (findings GPU 2).
- Not re-run there: CD 20, CD 29, CD 39 and CD 42, which need a game disc, and /ACK, BU codes and SIO_STAT, which need a PocketStation or a loopback plug.
