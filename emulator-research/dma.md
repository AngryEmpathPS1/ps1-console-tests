# DMA and the MDEC

Two chapters in one, because films need both. The first part is about the seven DMA channels: who gets the bus and for how long, what the CPU can do meanwhile, and the registers. The second is about the MDEC, the decoder for films: every step from the input's halfwords to the pixels, its time, its buffers, and the ways it hangs. Everything here was measured on real consoles with test programs. What DMA2 does at the GPU is in [the graphics chapter](gpu.md), what DMA4 does at the SPU in [the sound chapter](spu.md).

Each finding names its tests (`hwtests/<name>`; those that start with `dma_` are from [ps1-tests](https://github.com/JaCzekanski/ps1-tests) by Jakub Czekański) and its logs (`consoles/<model>/<session>/<name>-...txt`). Findings with a D are about DMA, those with an M about the MDEC. D40 to D43 were 40 to 43 on the CPU page of 2026-11-19, M41 to M47 were 41 to 47 on the graphics page; higher numbers are new. A line that starts with "Corrected" or "Extended" says what changed against the old page. A line "Left out" names public logs of the same test that a finding does not use, and why; its evidence line doesn't count them.

`dma.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `node check.js dma` opens the logs again and checks every number. Small programs in the folder `dma/` hold the rules as code: `mdec.js` and `color.js` (findings M45 and M44), `textrules.js` (the same, programmed again from the page's sentences to see whether they are enough), `decoded.js` (every decoded byte against them), `variants.js` (what goes wrong without each step), `glitch.js` (M51), `oddbuf.js`, `drawn.js`, `racedma.js`, `chunks.js` and `parity.js` (M59), `tailcache.js` (M53), `bus.js` (D42 and D44), `dma01.js` and `tie.js` (their readers), `fuzzmdec.js` (the random pictures) and `lost1000.js` (the SCPH-1000's lost words).

**Who checked what.** An AI wrote this chapter from the logs and the tests' sources. Two other AIs that had never seen it then each took a half and worked every finding out again from the logs. All counts of logs and units were right. They found a real fault in 17 of the 34 findings (D42, D43, D44, D52, M41, M43, M44, M45, M49, M50, M51, M52, M53, M58, M59, M61, M63), mostly in what a number is called, in its conditions, or in a sentence that reached too far. Of one (D43) little is left, and the decoder's rule lacked two steps (M45). All that is changed here, and each of the two then checked the changes to its own findings. That gave corrections to D40, D41, D42, D43, D44, D52, M41, M42, M44, M45, M51, M53 and M59. M59 changed once more after that: a test made to check the reader's rule disproved it. The rule that stands there now has been programmed three times: by those who made the test, by the author, and by one of the two readers from the page's words alone, all with the same counts. That reader also found the race's clock, and the author has run it again; its begin and its pace for places without a level come from later tests, `mdec-drawn` and `mdec-racedma`. That part a second AI has read too: it typed a decoder from M44, M45, M59 and M60 alone and got every printed word of `mdec-racedma`, the hashes of its later goes, and the rows of `mdec-drawn`. What M59 says about the words that come too late, `mdec-racedraw` and `mdec-racedraw2` is the author's count alone. A third reader, new to the page, then took what nobody had read since, and worked D40, D41, D42, D43, D44, D52, M41, M42, M53 (as it then stood), M51's mono part, M44 and M45, and M59's table of the short blocks out again. That gave corrections to M44, M45, M49 and M60. M53 was put into other words after that, to be one rule with the CPU chapter's. The third reader read those too and found two more faults: rows that decide nothing, and rows whose code wasn't cached. **The first four rest on that reader's text and on the author, and so do the last changes to M53. The third reader did not look at M59's rule for the late blocks, its race and its clock, nor at the counts of D42 and D44 that a program makes row by row. No human has checked the chapter.** `check.js` checks every number by machine, but it can't judge a sentence.

## What an emulator should do

1. **Give the bus out block by block:** among the channels that ask just then, lowest number in DPCR first, and at equal numbers the one served longest ago. DMA2 and DMA4 don't ask right behind their own block. (D42)
2. **Charge a block of DMA0, 1, 2 or 6 its words plus 7 cycles,** 8 when the same channel goes on alone, 10 or 11 for DMA2; 10 more when a refresh falls in, 4 for a new 1 KB row. DMA3 and DMA4 hold the bus as long as their device's bus takes. (D44, D45, D47, D55)
3. **Let the CPU run from its cache during a DMA.** Its next read waits for the block's end, on-chip registers included, and gets in between two blocks. (D40, D44)
4. **Take MADR and BCR when the transfer begins,** a few cycles behind the CHCR store. A start with the channel's enable off waits for DPCR. (D50, D52)
5. **DICR:** the flag needs the channel's enable only; I_STAT follows the rise of bit 31. (D51)
6. **DMA6** needs CHCR bits 24 and 28 and ignores the others. (D49)
7. **Chopping:** the words, the CPU window and 6 to 7 cycles for each piece. (D48)
8. **Compute the picture exactly.** The rules are short, and all 1,024 random pictures agree on eight units: values in halves made odd, each product rounded down by itself, two different passes that lose their upper bits, one rounding for the colour. (M44, M45)
9. **512 cycles a block,** whatever is in it, and about half a macroblock of work ahead when nobody reads. (M41, M55)
10. **32 words of input buffer that no reset clears.** A short command decodes the old words behind its own. (M47)
11. **Lose what doesn't fit:** DMA0 blocks whose size doesn't divide 32 hang the decoder, a DMA1 block over 32 words reads too early. (M58, M61)
12. **Ignore writes for 7 cycles behind a reset,** a word that arrives less than 4 behind a table's last word, and everything for some 260 behind a command of padding only. (M49, M53, M56)
13. **A decode command has 15 bits of length.** (M42)
14. **Don't end a command that has one or two blocks too many;** hang the next picture as the consoles do. (M52)
15. **Keep output that nobody took,** in front of the next picture. (M62) Keep two block buffers: each decode command writes from the first one on, the output reads on by its own 2-bit count of mono and Y blocks put out, which only a reset clears. A colour command goes on at the place of the macroblock where the last one ended; a reset puts it back to Cr. When a place reads the other buffer than its own block went to, the block after overwrites it during the reading, 4 cycles a coefficient, in the order they come. (M59)
16. **DMA0 can't bring the first command word.** (M63)


## Contents

- **What an emulator should do**
- **Conventions**
- **DMA: who gets the bus**
  - D42: The priorities work. At equal priority the channel served longest ago goes first
  - D44: A block holds the bus for its words plus 6 to 8 cycles, and the CPU gets in between two
  - D45: The refresh lengthens a block by 10 cycles
  - D47: Crossing a 1 KB row of RAM costs 4 or 5 cycles
  - D40: An OTC doesn't stop the CPU, only its next read over the bus
  - D41: What the CPU does during an upload changes the upload's time
  - D43: SCPH-1000 and 1001: beside an upload the CPU's loads are 3% faster, its stores 5% slower
  - D48: Chopping: each piece costs its words, its CPU window and 6 to 7 cycles more
  - D55: DMA3 finishes beside a running MDEC
- **DMA: the registers**
  - D49: DMA6 has three writable bits in CHCR and starts only with bits 24 and 28
  - D52: MADR and BCR stored just behind the start are still taken
  - D50: A channel whose enable is off waits, and starts when it is switched on
  - D51: DICR, step by step
- **The MDEC: from code to pixel**
  - M45: From halfwords to coefficients to 64 samples
  - M44: YCbCr to RGB, exactly
  - M46: A zero in the quantiser table
  - M51: At 24 bpp a CPU read gets half a word of the next block
- **The MDEC: time, buffers and ends**
  - M41: A block takes 512 cycles, whatever is in it
  - M50: In 8-bit mono a block comes in two halves
  - M55: How far the decoder runs ahead
  - M47: The input buffer keeps old words, and a short command decodes them
  - M59: An odd number of mono blocks upsets the next command
  - M58: DMA0 blocks: words beyond 32 in the input buffer are lost
  - M61: DMA1 blocks: more than 32 words are read before they exist
  - M42: A command counts its words in 15 bits
  - M63: The command word has to come from the CPU
  - M49: The seven cycles behind a reset
  - M43: After the reset the MDEC is ready
  - M53: Behind a table the MDEC loses what reaches it in the next 3 cycles
  - M56: Behind a command of padding only, the MDEC is deaf for about 260 cycles
  - M57: Which block the status names
  - M52: Blocks behind the last macroblock
  - M62: Output that nobody took stays in front
  - M60: DMA1 puts the blocks in place by its own count
- **Open**
- **What cost us the most time**
- **Against other emulators**

## Conventions

- **Cycles** are CPU cycles (33.8688 MHz), read with Timer 2 on the system clock, interrupts off. Two such reads with nothing between them are 4 apart.
- **Words** have 32 bits, halfwords 16. "In blocks of 32" always means DMA blocks in words; an MDEC **block** is 8x8 samples, a **macroblock** 16x16 pixels from six blocks.
- **A no-op or ALU instruction "cached"** costs one cycle, and touches no bus.
- **Nocash's text** is his psx-spx as it came with no$psx 2.3. **The dev text** is the version kept by the psx-spx project on GitHub, branch `master`, looked at on 2026-12-25; it is being rewritten just now, partly from measurements on other consoles (it names the models 1000, 1001, 5501, 7001 and 9002). Its branch `stable` has the older text for nearly all that is said here.
- **MDEC status** is a read of 1F801824h. DMA blocks "2 of 24" are two blocks of 24 words.
- **Units:** SCPH-1000, 1001, 5000, 5501, 7001, 7501, 7502 (PAL), 9001 and 101. "#2" is a second unit of a model.
- **Many logs, one measurement.** On most tests here every console prints the same numbers. "11 units, 38 logs" then says that the units agree, not that a rule was found 38 times.
- "Sure" gives the number of units and logs. An evidence line lists logs as `model ×count`.


## DMA: who gets the bus

### D42. The priorities work. At equal priority the channel served longest ago goes first

**When several channels want the bus, the one with the lowest priority number in DPCR gets it, block by block. At equal numbers it's the channel whose last block is longest ago.** The rule for equal numbers rests on two units, one SCPH-7001 and one SCPH-9001. Its part about a third channel in between was measured from one starting state only.

**Only the channels that ask at that moment count. DMA2 and DMA4 don't ask right behind their own block,** so a channel that waits gets in after each of their blocks, even with a worse number. DMA0 asks again at once and keeps its turn.

The tests arm two channels with DPCR's enables off and release both with one DPCR store, so both really wait:

| Test | Channels | Setting | Served first as the rule says, each log |
|---|---|---|---|
| `dma-tie24p` | DMA2 to the GPU, DMA4 to the SPU | different numbers | 96 of 96 |
| `dma-tie24p` | the same | equal (0, 3 or 7) | 144 of 144 |
| `dma-tie6` | two of DMA0, 1 and 2, all pairs | different | 12 of 12 |
| `dma-tie6` | the same | equal | 6 of 6 |
| `dma-tie6` | the same, waiting behind an OTC | different | 24 of 24 |
| `dma-tie6` | the same, waiting behind an OTC | equal | 12 of 12 |

"Served last" was set by a transfer of one of the two channels before each try. Which of the two CHCRs was stored first makes no difference. In the last row the OTC (DMA6) was served after both of them: the order of the two is remembered through it. All four logs of `dma-tie6` are the same, and each run begins from the same state, so they count as one run on two units.

The choice is made anew before every block:

- **DMA2 with four blocks and the better number, DMA4 with one** (`dma-tie24p`, 16 rows a log): DMA4's block comes second, not fifth, in every row. It starts 23 cycles behind DMA2's first one. DMA2's last block starts 214 - 223 behind it, and 81 - 90 when DMA4 doesn't ask.
- **How long DMA2 doesn't ask: about 4 cycles.** That comes from the logs of `dma-tie24`, not from the tests above: the same two channels, started by two CHCR stores, DMA2 first and with the better number. With 0 to 3 no-ops between the stores DMA4's block comes second (32 of 32 cells of all logs), with 4 to 12 it comes third (72 of 72): from there on the second store comes when DMA2's first block already has the bus. We take it that the store waits for the block to end. DMA4 then asks for the first time just when DMA2 asks again, and DMA2 wins. When DMA2's number is equal or worse, DMA4's block is second from 2 no-ops on (176 of 176).
- **DMA0 with four blocks and the better number, DMA1 with one** (`mdec-dma01`): DMA1 waits for all four.

As a program (`dma/bus.js`), this rule and finding D44's times give every row of the three tests: which channel goes first in 54 of 54 rows of `dma-tie6`, and when the last block of each channel starts, to within one refresh (10 cycles), in 240 of 240 rows of `dma-tie24p`, each log. DMA4's second block isn't in that (80 rows have one): it waits for the SPU, some 1,100 cycles. It also gives 49 of 49 rows of `mdec-dma01`, there on a third unit too, an SCPH-1001. That test doesn't say who was served last, so for equal numbers it's a weaker test.
Corrected 2026-12-25: the old page (finding 42 of the CPU chapter's first edition) said that the priorities had no visible effect. **That is wrong.** Its test, `concurrent-dma`, starts DMA2 and DMA4 together. DMA4 then waits for the SPU nearly all the time, so the two almost never wanted the bus at once, and a priority had nothing to decide.
Not tested: three channels at equal priority, and DMA3 and DMA5 in this place.
Sure: 3 units, 18 logs.
Noticed by: films with sound, where DMA0, DMA1, DMA3 and DMA4 run side by side.
psx-spx: nocash's text says that at equal priority the channel number decides, DMA6 first. The measured rule contradicts it. The dev text (2026-12-25) has the measured rule, from other consoles, says that most transfers drop their request between blocks, and adds a read-only register, 1F8010F8h, that shows the order.
Evidence: dma-tie24p (7001 ×2, 9001 ×2); dma-tie24 (7001 ×2, 9001 ×2); dma-tie6 (7001 ×2, 9001 ×2); mdec-dma01 (1001 ×2, 7001 ×2, 9001 ×2).

### D44. A block holds the bus for its words plus 6 to 8 cycles, and the CPU gets in between two

**One block of W words follows the last after W + 7 cycles; after W + 8 when the same channel goes on and no other one waits. Between two blocks one access of the CPU gets through, with one exception below.** That holds for DMA0, DMA1 and DMA6 with a device that is ready. DMA2 is a little slower, DMA3 and DMA4 far slower (below). Three units.

Everything is timed by one read of Timer 2, issued K cached no-ops behind the store that starts the channels. As a program:

- Without DMA the read returns K + 16.
- The first block's end lets a held read return W + 23. (It is W + 24 when the MDEC's request, not a channel, is switched on by the store.) Each further block's end follows W + 7 or W + 8 later, as above.
- A read is held until a block's end E if K is between E - W - 21 and E - 16. That is W + 6 places. At the one place before them it still gets in ahead of the block.
- **The exception: DMA6 and two other channels wait, and all three have different numbers** (measured with DMA6 at 0 and the others at 2 and 5)**.** Then the first two blocks run together as one block of W1 + W2 + 5 words, and the CPU waits for both. With the two others at equal numbers the CPU gets in as always. Why is open.

So for one block of 32 words the read comes back at 55 for every K from 2 to 39, for 8 words at 31. This program gives 49 of the 49 rows of each `mdec-dma01` log exactly: block sizes 8, 16 and 32, one channel or both, all priorities, three ways to start. DMA1 gets one block only in this test. Of `dma-tie6`, where two blocks of 32 words wait alone or behind an OTC of 16 or 256 words, it gives 30 of 30 rows, and with the exception the other 24 of 24: two units, two logs each.

DMA2 (`gpu-dma-hold`, an upload with a read at each of 48 places): a 4-word block comes every 14 cycles and a 16-word block every 26, which is W + 10. A read is held at 11 and 23 of these places, one place more than W + 6. (In `dma-tie24p` its 16-word blocks follow each other after 27.) Reads of Timer 2, CHCR2, DPCR, I_STAT and GPUSTAT are held alike: the DMA holds every read off the chip's own registers too, not only those of RAM.

DMA4 and DMA3 hold the bus for all the time that their device's bus needs. In `dma-tie24p` a 16-word block of DMA4 keeps DMA2 waiting for 137 cycles, with 1F801014h at 220931E1h. For DMA3 see finding D55.
Extended 2026-12-25: new.
Sure: 8 units, 28 logs.
Noticed by: loops that poll CHCR or a timer beside a DMA, and films, where two channels alternate.
psx-spx: nocash's text gives 1 clock a word and 110h clocks for 100h words. The dev text (2026-12-25) has 33 clocks "or a little more" for 32 words. Both say that the CPU gets the bus between blocks.
Evidence: mdec-dma01 (1001 ×2, 7001 ×2, 9001 ×2); dma-tie6 (7001 ×2, 9001 ×2); dma-tie24p (7001 ×2, 9001 ×2); gpu-dma-hold (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1).

### D45. The refresh lengthens a block by 10 cycles

**A DRAM refresh that falls due inside a DMA block makes the block 10 cycles longer.** The CPU's own reads lose at most 6 ([finding 22 of the CPU chapter](cpu.md)).

| Transfer | Without a refresh | With one |
|---|---|---|
| DMA0, one block of 32 words, read back at (`mdec-dma01`) | 55 | 65 |
| DMA2, 64 words in one burst (`gpu-dma-rowburst`) | 90 | 100 |
| DMA2, one block of 16 (`gpu-dma-refresh`) | 43 | 53 |

When the refresh comes just before the block, the block waits for the rest of it: in `mdec-dma01` the read is then 6, 5, 4, 3, 2 or 1 cycles late, one less for each cycle. A refresh just where a burst steps into a new row (finding D47) costs 10 together with the step.
Extended 2026-12-25: new.
Sure: 8 units, 27 logs.
Noticed by: long transfers: 10 cycles in 256 are 4%.
psx-spx: nocash's text speaks of "some further minimal overload due to refresh cycles". No number in either text.
Evidence: mdec-dma01 (1001 ×2, 7001 ×2, 9001 ×2); gpu-dma-rowburst (1000 ×1, 1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); gpu-dma-refresh (1000 ×1, 1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### D47. Crossing a 1 KB row of RAM costs 4 or 5 cycles

**Inside a burst, a step over a 1,024-byte boundary of main RAM costs 4 cycles when the DMA reads RAM, 5 when DMA6 writes it. Between two blocks it costs nothing.** `gpu-dma-rowburst` moves 64 words and crosses such a boundary after O words.

| Transfer of 64 words | Nothing crossed | Crossed after 8 words | after 16 | after 56 |
|---|---|---|---|---|
| DMA2 to the GPU, one burst | 90 | 94 | 94 | 94 |
| DMA6 (OTC) | 90 | 95 | 95 | 95 |
| DMA2, four blocks of 16 | 120 - 121 | 124 | 120 - 121 | 124 - 125 |

The numbers run from a timer read before the CHCR store to the one behind the first CHCR read that shows the end, at the best place against the refresh.
Extended 2026-12-25: new.
Sure: 7 units, 10 logs. The logs differ in a few rows, never in these.
Noticed by: long bursts, by 4 cycles in 256.
psx-spx: nocash's text gives about 17 clocks for 16 words "due to required row address loading". With rows of 256 words it is far less.
Evidence: gpu-dma-rowburst (1000 ×1, 1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### D40. An OTC doesn't stop the CPU, only its next read over the bus

**While DMA6 clears an ordering table, the CPU goes on with code from its cache. Its first read over the bus waits for the end, N + 16 cycles behind the start for N words, plus refreshes and rows (findings D45 and D47).** Was 40 on the CPU page.

| Words | A CHCR read right behind the start: answer at, reads | The same behind 64 cached ALU instructions: answer at, reads |
|---|---|---|
| 1 | 17, busy | 75, done |
| 2 | 18, busy | 75, done |
| 16 | 32, busy | 75, done |
| 256 | 283 - 287, busy | 291 - 301, done |
| 1,024 | 1,100 - 1,110, busy | 1,099 - 1,114, done |

Times are cycles from a Timer 2 read before the CHCR store to one behind the CHCR read. Without a DMA they are 12 and 75. The 64 instructions cost nothing extra: they ran during the transfer. A store doesn't stop the CPU at once; it goes into the write queue. A read right behind the start comes back only after the last word's time and still says "busy".
One exception, on two units (`dma-otc-ioread2`): when MADR, BCR and CHCR are stored back to back, a Timer 2 read 0 or 1 no-ops behind CHCR gets through before the transfer, at 12 cycles; from 2 no-ops on it waits.
Sure: 11 units, 54 logs.
Noticed by: a program that starts an OTC and polls CHCR: the first poll takes the whole time and may still read busy.
psx-spx: nocash's text says that the CPU is stopped during DMA, and that running it from the cache isn't supported. That is wrong. The dev text (2026-12-25) has the measured behaviour, and the exception.
Evidence: dma-rates (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×11, 7502 ×1, 9001 ×7, 9001 #2 ×1, 101 ×1); dma-otc-ioread2 (7502 ×1, 101 ×1).
Left out: dma-rates 5501 ×1 (the console didn't answer, the log holds no result).

### D41. What the CPU does during an upload changes the upload's time

**RAM stores make a DMA2 upload in blocks of 16 words 9 to 10% slower, reads of an SPU register a third slower; reads of RAM or of on-chip registers cost it 1 to 3%. In turn the CPU's own loads take 2.7 times as long.** Was 41 on the CPU page.

A 128x128 upload, 8,192 words. The CPU repeats one kind of work and looks at CHCR between (`dma-arb`):

| The CPU's work | Upload done after, cycles | Against polling, median |
|---|---|---|
| polling Timer 2 and CHCR only | 14,007 - 14,179 | |
| ALU instructions | 13,990 - 14,413 | 53 |
| a RAM store in every turn of a 4-cycle loop | 15,282 - 15,398 | 1,247 |
| a RAM store every 37 cycles | 14,247 - 14,960 | 215 |
| a RAM load in every turn | 14,097 - 14,301 | 150 |
| a RAM load every 37 cycles | 14,302 - 14,590 | 349 |
| a read of DPCR in every turn | 14,183 - 14,383 | 219 |
| uncached code | 14,175 - 14,341 | 187 |
| a read of SPUSTAT in every turn | 18,857 - 19,285 | 4,809 |

The end lies within one turn of the CPU's loop before the time given. A turn is up to some 1,500 cycles long, so differences of a few hundred may be the loop's. The last row fits an access that is always finished before the next block starts: a read of a slow region then holds the DMA up by its whole length.

The other way round (`dma-contention`): a step of two RAM loads and a store takes 22.27 cycles alone and 60.01 - 60.44 during the upload. (For the SCPH-1000 and 1001 see finding D43.)
Corrected 2026-12-25: the old page had stores and loads only. Why a store costs the upload more than a load does is open.
Sure: 11 units, 98 logs.
Noticed by: games that change the source of an upload while it runs. Whether the DMA or the CPU gets there first is a race that these numbers decide.
psx-spx: says that the CPU runs again between blocks, in both texts. No numbers on what it costs.
Evidence: dma-arb (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×5, 9001 #2 ×2, 101 ×1); dma-contention (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### D43. SCPH-1000 and 1001: beside an upload the CPU's loads are 3% faster, its stores 5% slower

**Corrected 2026-12-25: the old page (43 of the CPU chapter's first edition) had a step of two loads and a store at 52.5 cycles on an SCPH-1001 against 60, and the upload 9% longer. Both were the test's doing. A small difference is real: during an upload the CPU's loads are about 3% faster on the two older models, and its stores about 5% slower.** One SCPH-1000 (one run) and one SCPH-1001.

`dma-arb` repeats a turn of one kind of access and looks at CHCR behind each. Cycles a turn during the upload:

| A turn of | SCPH-1000 and 1001 | The others |
|---|---|---|
| 32 loads | 943 - 944 | 966 - 974 |
| 48 reads of DPCR | 1,324 - 1,347 | 1,371 - 1,387 |
| 12 steps of uncached code | 1,429 - 1,449 | 1,474 - 1,496 |
| 64 stores | 961 - 983 | 911 - 927 |
| 64 ALU instructions | 358 - 365 | 358 - 365 |

Without a DMA a load costs 9.72 cycles on the two and 9.72 on the others. Why they differ beside a DMA is open.

**What was wrong.** `dma-contention` repeats 64 steps of two loads and a store and looks at CHCR only between two such turns, about every 3,850 cycles. It then divides the time by the steps:

| | SCPH-1000 and 1001 | The others |
|---|---|---|
| turns | 5 | 4 |
| the time for all of them | 16,811 - 16,828 | 15,365 - 15,474 |
| the same less a turn with the bus free (1,425) | 15,386 - 15,403 | |
| a step with the bus free | 22.27 | 22.27 |

On the two older models the upload ended just behind the fourth look, so a fifth turn ran, with the bus free, and was counted in.
Sure: 11 units, 98 logs.
Noticed by: nothing known.
psx-spx: nothing on this in either text.
Evidence: dma-contention (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); dma-arb (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×5, 9001 #2 ×2, 101 ×1).

### D48. Chopping: each piece costs its words, its CPU window and 6 to 7 cycles more

**A SyncMode 0 transfer with CHCR bit 8 set moves 1 << N words, leaves the bus for 1 << M cycles before the next piece, and needs 6 or 7 cycles on top for each piece.** Pieces of 32 words and more need up to 15 on top, since the refreshes and rows then fall inside them.

ps1-tests' `dma/chopping` sends 2,048 words to the GPU with every pair of windows. Cycles for the whole transfer, and per piece beyond words and window:

| Words in a piece | CPU window | Whole transfer | Extra per piece |
|---|---|---|---|
| no chopping | | 2,190 - 2,224 | |
| 1 | 1 | 16,669 - 16,695 | 6.1 |
| 1 | 16 | 47,655 - 47,676 | 6.3 |
| 4 | 4 | 7,298 - 7,324 | 6.3 |
| 4 | 64 | 37,949 - 37,996 | 6.1 |
| 16 | 16 | 4,988 - 4,999 | 7.0 |
| 16 | 128 | 19,228 - 19,253 | 6.4 |
| 128 | 1 | 2,295 - 2,326 | 15.3 |
| 128 | 128 | 4,141 - 4,206 | 4.9 |

The test's timer has 16 bits and counts one overflow only (as 65,535). Three pairs take longer than two overflows and print too little: 1 word with 64 or 128 cycles, 2 words with 128. They are no measurements. The last column counts a CPU window for every piece. Behind the last piece there is none: with few pieces and a long window that makes the extra look too small (128 words with 128 cycles: 8 more).
Extended 2026-12-25: new.
Sure: 11 units, 71 logs.
Noticed by: a program that chops a long CD transfer to keep the CPU running.
psx-spx: nocash's text has the windows, not the extra cycles. The dev text (2026-12-25) has "about 6 to 7 cycles per chunk", from other consoles.
Evidence: dma_chopping (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×11, 5501 #2 ×3, 7001 ×6, 7501 ×14, 7502 ×6, 9001 ×10, 9001 #2 ×2, 101 ×6).

### D55. DMA3 finishes beside a running MDEC

**A CD transfer of 512 words by DMA3 ends in its usual time while DMA0 and DMA1 feed and empty the MDEC, whichever starts first, and the MDEC's transfers finish too.** One log each of three units. It was said that this hangs a console.

`mdec-cddma` runs DMA3 with SyncMode 0, no chopping, in three tries a row. Cycles from the first start to the end:

| DMA3 | SCPH-7001 and 7501 | SCPH-7502 |
|---|---|---|
| alone | 12,592 - 12,675 | 35,048 - 35,128 |
| started behind the MDEC's channels | 12,714 - 12,805 | 35,172 - 35,251 |
| started before them | 12,719 - 12,749 | 35,186 - 35,221 |
| the picture's end in the second row | 35,446 - 35,621 | 57,982 - 58,059 |

On the SCPH-7502 the CD's bus was set slower; the test doesn't print that register. There the picture ends later by as much as DMA3 does: without chopping DMA3 keeps the bus to its end, and DMA0 and DMA1 stand still. Started in the middle of a picture DMA3 finishes as well. None of these rows is stuck.
Extended 2026-12-25: new.
Sure: 3 units, 3 logs.
Noticed by: film players, which mostly read the sector with the CPU because of that belief.
psx-spx: nothing on this in either text.
Evidence: mdec-cddma (7001 ×1, 7501 #2 ×1, 7502 ×1).

## DMA: the registers

### D49. DMA6 has three writable bits in CHCR and starts only with bits 24 and 28

**D6_CHCR stores bits 24, 28 and 30 only. Bit 1 always reads 1, all others 0. The transfer needs bits 24 and 28 both; direction, step, SyncMode and chopping are ignored.** BCR = 0 means 65,536 words. Afterwards CHCR reads 00000002h, and MADR and BCR still hold what was written.

ps1-tests' `dma/otc-test` checks each of these as a pass or fail. All pass on all consoles, among them:

- wrong direction, wrong step, SyncMode 1, 2 and 3: the table is written as always;
- bit 28 without 24, or 24 without 28: nothing starts;
- 65,536 words with BCR 0.
MADR and BCR after the end are from `dma-otc-latch`.
Extended 2026-12-25: new here.
Sure: 11 units, 48 logs.
Noticed by: nothing known; ps1-tests checks it.
psx-spx: the three bits are in both texts. That both 24 and 28 are needed is in the dev text only (2026-12-25).
Evidence: dma_otc-test (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); dma-otc-latch (1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×2).

### D52. MADR and BCR stored just behind the start are still taken

**The registers are read when the transfer begins, not when CHCR is written. A MADR or BCR store with up to three no-ops between it and an OTC's CHCR store still changes that OTC.** Written later, it only changes the registers.

`dma-otc-latch` starts an OTC of 54 words, runs K cached no-ops and stores one register, K from 0 to 12:

| Stored K no-ops behind the start | Taken by the running start | Not taken |
|---|---|---|
| MADR | K = 0 to 3 | K = 6 to 12 |
| BCR | K = 0 to 3 | K = 4 to 12 |

All logs and all three passes agree. MADR at K = 4 and 5 is left out of the table: K = 4 isn't taken and K = 5 is. In the test's program these two cases, and no others, share cache lines with the loop that runs between the warm-up and the real start. So their code came from RAM, and they say nothing about the DMA.

A whole second start (K no-ops, then MADR, BCR and CHCR) isn't lost:

- K = 4 or more: both tables are written.
- K = 2 or 3: the first start takes the second's MADR, but keeps its own length.
- K = 0 or 1: it takes both, and the first table isn't written at all.

DMA2 does the same (`gpu-dma-two`, three units with one log each, all alike): a one-block transfer is started, then come K no-ops, a store to GP1, and MADR, BCR and CHCR for a second one. At K = 0 and 1 the first start sends the second block's words, and the second start goes on from where it ended; from K = 2 on both blocks are sent. That is for code from the cache. With the cache flushed both are sent at every K.
Extended 2026-12-25: new.
Sure: 7 units, 14 logs; six units ran `dma-otc-latch`.
Noticed by: programs that start two short transfers without waiting for the first.
psx-spx: nothing on this in nocash's text. The dev text (2026-12-25) says that a DMA6 takes a few cycles to start, and that MADR and BCR written between two blocks are used from the next block on.
Evidence: dma-otc-latch (1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×2); gpu-dma-two (7001 ×1, 9001 ×1, 101 ×1).

### D50. A channel whose enable is off waits, and starts when it is switched on

**With a channel's enable bit in DPCR off, a start in CHCR does nothing; the channel stays busy. When DPCR switches the enable on, the transfer begins.**

ps1-tests' `dma/dpcr` reads sound RAM by DMA4: with the enable on, at priority 5, it completes; with it off it times out, at priority 5 and at 0.
That it isn't forgotten is shown by the tests of findings D42 and D44 on three units: they store the CHCRs of DMA0, 1, 2 or 4 with the enables off, and one DPCR store then starts them all.
Extended 2026-12-25: new here.
Sure: 11 units, 51 logs.
Noticed by: a program that relies on the enables the BIOS leaves.
psx-spx: nocash's text names the bit "Master Enable" and no more. The dev text (2026-12-25) says what stands here.
Evidence: dma_dpcr (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); mdec-dma01 (1001 ×2, 7001 ×2, 9001 ×2); dma-tie24p (7001 ×2, 9001 ×2); dma-tie6 (7001 ×2, 9001 ×2).

### D51. DICR, step by step

**A finished transfer sets its flag (bit 24 + n) only when bit 16 + n is on. Bit 23 decides about bit 31 only. I_STAT bit 3 is set when bit 31 goes from 0 to 1, so a second completion while bit 31 is up gives no new interrupt.** One log each of seven units, all the same.

`dma-dicr-ack` runs a DMA6 and a DMA2 and reads DICR and I_STAT bit 3 after each step:

| Step | DICR | I_STAT bit 3 |
|---|---|---|
| bits 18, 22 and 23 on, DMA6 done | C0C40000h | set |
| I_STAT acknowledged, DMA2 done | C4C40000h | **not set again** |
| 1 written to bit 30 | 84C40000h | |
| 1 written to bit 26 as well | 00C40000h | |
| bit 23 off, DMA6 done | 40440000h: the flag is set, bit 31 isn't | not set |
| bit 23 switched on, flag still there | C0C40000h | set |
| bit 22 off, DMA6 done | 00840000h: no flag | not set |
| 00FF7FFFh written | 00FF003Fh | not set |
| 00008000h written | 80008000h | set |

So bits 0 to 5 can be written and read back, bits 6 to 14 read 0, and flags are cleared by writing 1, each for itself. A write with 0 in the flag bits leaves the flags.
Extended 2026-12-25: new.
Sure: 7 units, 7 logs.
Noticed by: an interrupt handler that serves one channel and leaves another's flag standing: it gets no further interrupt until bit 31 has been down.
psx-spx: both texts say the same.
Evidence: dma-dicr-ack (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).

## The MDEC: from code to pixel

The next four findings are one decoder, written so that it can be programmed from them. `dma/mdec.js` and `dma/color.js` are such a program, and `dma/decoded.js` holds it against every decoded byte in the logs. The tables, the zigzag order and the names of the commands are psx-spx's. All arithmetic is on whole numbers; "down" means towards minus infinity.

### M45. From halfwords to coefficients to 64 samples

**The IDCT and the dequantiser, exactly: this rule gives every byte that the tests in the table below decoded, and with finding M44 every one of the 1,024 random pictures of `fuzz-mdec`, on eight units.** One exception: some reads by the CPU lose words (finding M51).

*Halfwords to coefficients.* Counted in halves, so that nothing is lost:

```
skip FE00h until a halfword isn't FE00h             ; padding in front of a block
q = bits 10-15, level = signed bits 0-9, k = 0      ; the block's first halfword
  value[0] = level * 2 * qt[0]                      ; q = 0: level * 4
for each further halfword n:
  if n = FE00h: it ends the block
  k = k + 1 + (bits 10-15 of n)
  if k > 63: the block has ended before n, and n is the NEXT block's first halfword
  level = signed bits 0-9 of n
  value[k] = level * q * qt[k] / 4, rounded down    ; q = 0: level * 4
  if k = 63: the block ends here                    ; changes no picture in any test
every value: limit to -800h..+7FFh
             then, if q isn't 0: an even value that isn't 0 goes one step towards 0
place value[k] at zigzag position k                 ; q = 0: at position k itself
```

*Coefficients to samples.* `c` is value times 8, `st` the scale table as sent. Two passes, not alike:

```
pass 1: t[x+y*8] = (sum over z=0..7 of ((c[y+z*8] * (st[x+z*8] / 8)) / 400h)) / 10h
        then: low 13 bits of t, read as signed
pass 2: s[x+y*8] =  sum over z=0..7 of ((t[y+z*8] * (st[x+z*8] / 10h)) / 80h)
        then: low 17 bits of s, read as signed
sample  = (s + 80h) / 100h, limited to -128..127
```

Every division rounds down, each one separately. Mono output:

```
8 bpp         : sample + 128
8 bpp, signed : low 8 bits of the sample
4 bpp         : (sample + 128 + 8) / 10h, at most Fh           ; the first pixel in the low 4 bits
4 bpp, signed : low 4 bits of: (sample + 8) / 10h, at most 7
```

What each step rests on, by what goes wrong without it on one SCPH-7001 log a test (`dma/variants.js` counts it):

- Without the step to odd values, 356 bytes of `mdec-idct2` and 553 of `mdec-scale` are wrong.
- Rounding the coefficient towards zero instead of down: 153 and 366.
- 13 bits of the table in the second pass too, instead of 12: 5 and 6.
- The rows and columns of the first pass changed over: 168 and 314.
- Without the limit of -800h to +7FFh: 720 bytes of `mdec-phgate17` and 885 of `mdec-phgate18`, and none in the tests with ordinary blocks.
- Without the 13 bits behind the first pass: 16 bytes of `mdec-phgate15`, and 503 of `fuzz-mdec`'s 1,024 pictures right.
- Without the 17 bits behind the second: 95 bytes of `mdec-phgate15`, 501 pictures right. With 9 bits behind the rounding instead (this page had that until a reader tried it) only 5 bytes of `mdec-phgate15` are wrong, but only 809 pictures are right.


**What the rule was made from, and what not.** Most of it was found with `mdec-idct`, `mdec-idct2` and `mdec-scale` and with blocks from games that aren't public. It was then tried on the other tests as it stood: no wrong byte in `mdec-mono-out` and `mdec-scale2`, nor in any block of `mdec-qbias` and `mdec-round` that comes behind an even number of blocks (finding M59; on the SCPH-1000 its count is one off). The halfword that becomes the next block's first came from `mdec-phgate17`. `mdec-phgate6` came after that and changed nothing.

`fuzz-mdec` is the test the rule was not made from, with one exception: **the two widths, 13 and 17 bits, and the exact place of the limit were chosen on its 505 mono pictures.** Its other 519 pictures, those in colour, were not used for these three, and all of them are right. (One line of finding M44, signed output at 24 bpp, was written down only when a reader tried the colour pictures. The first guess fitted.) As this page stood at first, without the two widths, with the 9 bits and without the lines for signed output at 24 and 4 bpp, 368 of all pictures were right. It makes tables, levels and depths from random numbers, wild ones in every second picture, sends each by DMA0, takes it by DMA1 and prints a hash of all its words. 19 logs of eight units, each right in 1,024 of 1,024. `dma/fuzzmdec.js` makes the pictures again. An older log of an SCPH-5501 prints only 16 pictures, and 16 of them are right.

| Test | Bytes | Wrong | Units |
|---|---|---|---|
| mdec-idct | 362,944 | 0 | 11 |
| mdec-idct2 | 58,368 | 0 | 10 |
| mdec-scale | 313,344 | 0 | 10 |
| mdec-mono-out | 63,936 | 0 | 11 |
| mdec-scale2 | 374,400 | 0 | 10 |
| mdec-phgate15 (extreme blocks) | 1,464 | 0 | 3 |
| mdec-phgate17 (extreme blocks) | 3,072 | 0 | 3 |
| mdec-phgate6 (4 and 8 bits, 15 and 24) | 1,344 | 0 | 2 |


`mdec-idct` holds one more thing: its section RING decodes old blocks from the buffer. The blocks themselves aren't in the table.
Corrected 2026-12-25: the old page had byte-identical blocks on every console, but not the arithmetic, and thought that the first pass only cuts. Both passes cut every product.
Sure: 12 units, 186 logs.
Noticed by: a picture that is off by one here and there; heavily compressed films, whose blocks overflow.
psx-spx: nocash's text has "(sum+0fffh)/2000h ... or so?" and says that the results aren't perfect. The dev text (2026-12-25) has the same arithmetic as above, found on other consoles without us: values in halves that are odd, a table cut to 13 and then 12 bits, and a separate cut of each product. It also has the 13 and the 17 bits. At q = 0 it limits to -7FFh where we have -800h; no picture in our logs tells. It lets a run past 63 end the block, and doesn't say that the halfword then starts the next one.
Evidence: mdec-idct (1000 ×2, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); mdec-idct2 (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×6, 7502 ×1, 9001 ×2, 101 ×1); mdec-scale (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×2, 101 ×1); mdec-mono-out (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); mdec-scale2 (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×2, 7502 ×1, 9001 ×2, 101 ×1); mdec-phgate15 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-phgate17 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-phgate6 (7001 ×1, 7502 ×1); fuzz-mdec (1000 ×1, 1001 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-mdec 5501 ×6 (older builds of the test, in which every second picture is another, and in one log all the mono pictures too).

### M44. YCbCr to RGB, exactly

**With the three samples in -128..127, the colour stage gives the console's red, green and blue in every one of the 974,848 cells of a sweep (all logs together but one SCPH-1000's, which broke off), by one sum a colour, a wrap to 17 bits and one rounding. All 519 random colour pictures of `fuzz-mdec` come out right too.**

```
R = 100h*Y + 359*Cr
G = 100h*Y + (-88*Cb with its low 5 bits cleared) - 183*Cr
B = 100h*Y + 454*Cb
each: low 17 bits, read as signed; then limited to -8000h..+7FFFh
24 bpp: (value + 8000h + 80h) / 100h, at most FFh
15 bpp: (value + 8000h + 400h) / 800h, at most 1Fh
24 bpp signed: (value + 80h) / 100h, at most +127, low 8 bits
15 bpp signed: (value + 400h) / 800h, at most +15, low 5 bits
```


- **Round once.** Rounding to 8 bits as at 24 bpp and then again to 5 gets 1,374 of the 28,672 cells wrong at 15 bpp (one SCPH-7001 log), and some of the signed pixels. Cutting the sum to 8 bits and only then rounding, (v + 4) / 8, is the same as the line above: 0 wrong.
- **The cleared bits matter.** Without them 371 of 36,864 green cells are wrong. The old page cleared low bits of the Cr product as well. That changes nothing: all 65,536 pairs of Cb and Cr give the same at three values of Y.
- **A colour that leaves the range wraps before it saturates.** A sum beyond ±256 comes out at the other end.
- The 15 bpp word is red in bits 0 to 4, green in 5 to 9, blue in 10 to 14. The command's bit 25 sets bit 15 of every pixel, and does nothing at 24 or 8 bits.

The rule was made from this sweep (`mdec-color`), in which both chroma values are other than zero only at Y = 0. Tests it wasn't made from:

- `fuzz-mdec` (see finding M45): 519 of 519 colour pictures right in each of 19 logs. 142 of them are signed at 24 bpp and 112 signed at 15. No other test here has signed output at 24 bpp; the line for it was missing on this page until a reader tried these pictures. It is the first guess, by the pattern of the lines beside it, and it fitted all of them.
- `mdec-rgb2` loads tables of its own and sets both: 0 of 2,352 bytes wrong.
- `mdec-phgate18` decodes extreme blocks that leave the range: 0 of 2,352 bytes wrong at 15 and 24 bpp, and 0 of 936 for signed 15 bpp. The line for signed output was chosen on this test.
- `mdec-step24` is a real picture: 0 of 111,296 bytes wrong, without the halfwords of finding M51.

**The one SCPH-1000 decodes as all others do: `fuzz-mdec`, which moves everything by DMA, is right in 1,024 of 1,024 pictures. But two tests in which the CPU moves the words don't fit (one log each).**

- `mdec-color`: its decoder stops in each of the first three sweeps, 32 macroblocks before the end, and the test then skips the rest. In those three sweeps 5,208 of 5,952 cells are wrong. They come right, but for 55 green ones, if one input word of every 32 never reached the decoder (place 26, counted from 0). That is also just what 32 of 1,024 macroblocks need. Here the CPU sends the input.
- `mdec-step24`: 248 of 3,008 bytes are wrong, all from word 480 of 768 on. No single lost word explains these. With DMA1 the same picture is right (finding M51).

`mdec-rgb2` and `mdec-phgate18` didn't run on it. In `mdec-color` its decoder gave 992 macroblocks of each sweep; the last 32 values are the test's own FFFFFFFFh. See "Open".
Extended 2026-12-25: the signed output, the SCPH-1000's misses, and tests with both chroma values and with extreme values. The factors and masks were on the old page ("44").
Sure: 12 units, 92 logs.
Noticed by: skin tones that are off by one; bright red or blue at the edge of the range.
psx-spx: nocash's text calls the resolution unknown. The dev text (2026-12-25) has the same factors, the same wrap and the same single rounding for 24 bpp, from other consoles. For 15 bpp it rounds the 8-bit colour again, tried on grey; the first point above speaks against that.
Evidence: mdec-color (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); mdec-rgb2 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); mdec-phgate18 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-step24 (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); mdec-bit15-1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); fuzz-mdec (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-mdec 5501 ×6 (older builds of the test, in which every second picture is another, and in one log all the mono pictures too); fuzz-mdec 5501 ×1 (an older build that prints 16 pictures only, all right (finding M45)); the low halves of words 16 and 40 of every quadrant in mdec-step24, which finding M51 explains.

### M46. A zero in the quantiser table

**With the table's entry at 0 the coefficient is gone: with q_scale 1 and entry 5 set to 0, a level of 100 at position 5 changes nothing in the block.** With the entry at its usual 19 the same block has a pattern. The rule of finding M45 gives both, byte for byte.
Bytes wrong with the zero: 0 of 3,392; with 19: 0 of 3,392; the DC alone: 0 of 3,392.
Sure: 11 units, 53 logs.
Noticed by: nothing we know of; an emulator that treats 0 as "no table" fails here.
psx-spx: its formula gives the same.
Evidence: mdec-idct (1000 ×2, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### M51. At 24 bpp a CPU read gets half a word of the next block

**Read by the CPU, two words of every 8x8 block at 24 bpp hold a halfword of the block behind it: the low halves of words 16 and 40 (counted from 0) are those of the same words of the next block, if that one is decoded already.** The other 46 words and the upper halves are right. Through DMA1 every word is right.

In `mdec-glitch24` the input goes in by DMA0 and the CPU reads the four macroblocks at seven speeds. 27 halfwords of the picture can tell the two blocks apart (the others are alike in both):

- Reading as fast as it goes: 24 of them are the next block's. The other 3 are word 16 of a macroblock's last block.
- With 64 to 65,536 cycles before each read: 0 are the block's own.
- DMA1 in blocks of 16 or 32 words: 0 are the next block's.

A wait of up to 1,792 cycles just before word 16 of the last block doesn't change that word when the reads before it were fast (`mdec-glitch24c`). So it isn't enough that the next block is ready when the word is read. What decides is open.
In `mdec-glitch24b`, with 8 to 64 cycles before each read, 0 are the block's own.
Words that are neither the block's own nor the next block's, or differ anywhere else: 0.

**The one SCPH-1000 loses more when the CPU reads** (one log each of two tests, 16 days apart). There 536 - 539 and 536 - 538 of the 768 words differ from a very slow read (600,000 cycles between two words). DMA1's picture differs from it in 130 words in the first test and 130 in the second, and there DMA1 is right: the slow read has just as many wrong words. On the other units the CPU's reads in these tests are wrong only in the halfwords above.

**In mono the CPU loses words too.** `mdec-idct` reads 496 words, blocks that repeat every six. In 13 logs the words from 300 on come four early: four were lost. From 328 on they come eight early (13 logs), and twelve early from 388 (6 logs) or 404 (7) on. At these places some words are mixed from two.
Sure: 11 units, 78 logs.
Noticed by: programs that read 24 bpp pictures without DMA. Films use DMA1.
psx-spx: nocash's text has nothing on this. The dev text says that some words can be wrong when the CPU reads slowly at 24 bpp, and that DMA1 with 32 words doesn't have it.
Evidence: mdec-glitch24 (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); mdec-glitch24b (1000 ×1, 1001 ×1, 5501 #2 ×1, 9001 ×1); mdec-glitch24c (1001 ×1, 5501 #2 ×1, 9001 ×1); mdec-idct (1000 ×2, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).


## The MDEC: time, buffers and ends

### M41. A block takes 512 cycles, whatever is in it

**The MDEC decodes one 8x8 block in 512 cycles: 3,072 a colour macroblock, at 15 and at 24 bpp, and 512 a block in mono.** Neither the number of coefficients nor the depth changes that.

`mdec-time2` ran on five units twice, and all ten logs are the same to the cycle. DMA0 feeds and DMA1 takes, both in blocks of 32 words. The cycles are Timer 2's, from the command to the first look at DMA1's CHCR that shows it done (a step of 20 to 30). A macroblock's own share is the difference between a picture of 24 and one of 240 (dense: 160):

| Each block holds | Macroblock, 15 bpp | 24 bpp | Mono block, 8 bpp |
|---|---|---|---|
| 16 halfwords | 3,071.9 | 3,072.0 | 512.0 |
| 64 halfwords | 3,072.3 | 3,072.1 | 511.7 |

Of the rows with the shortest blocks (a DC and the end code) or the smallest pictures, those with more than one DMA0 block of 18, 24 or 30 words hung (finding M58).

`mdec-time` did it with 320 macroblocks of DC-only blocks in one command: 983,544 - 983,584 cycles in all at 15 bpp, 983,528 - 983,544 at 24, and 164,312 - 164,344 for 320 mono blocks, sparse or dense.

**Start and end.** In `mdec-time2` the first 32 words of a picture stand in RAM 1,934 - 2,039 cycles behind the command at 15 bpp, 1,758 - 1,866 at 24. A picture of N macroblocks ends about 3,072 x N + 420 behind its command.
Extended 2026-12-25: the difference between two sizes, which takes start and end out of the number. The old page's 3,073 and 513 have them in.
One of the 38 logs, an SCPH-5501's, has no number for the DC-only mono run: there DMA1 never finished, and the MDEC had taken no word and didn't ask for any. That test writes the enables straight behind the reset, so they were probably lost (finding M49).
Kept 2026-12-25: the old page named that log too.
Sure: 11 units, 48 logs.
Noticed by: films that run too fast or skip, when the decoder's time is left out or a block's length counts its coefficients.
psx-spx: nocash's text calls the time unknown. The dev text (2026-12-25) has the same 512, and about 1,950 cycles to the first 32 words at 15 bpp.
Evidence: mdec-time (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); mdec-time2 (1001 ×2, 5501 #2 ×2, 7501 ×2, 7502 ×2, 101 ×2).
Left out: mdec-time 5501 ×1 (the console didn't answer, the log holds no result).

### M50. In 8-bit mono a block comes in two halves

**A mono block at 8 bpp comes out as two halves of 8 words, 256 cycles apart; at 4 bpp its 8 words come at once.** The next block follows 512 cycles after the last.

Read by the CPU, with the command padded to 32 words, times from the command word, in the row with three short blocks:

- 8 bpp: the first word at 690 cycles, the ninth at 942, the second block's first at 1,194.
- 4 bpp: 943 - 953, then 1,459 - 1,469 for the second block.

The reading loop takes about 26 cycles a word, so the times are that coarse.
Sure: 5 units, 10 logs.
Noticed by: programs that wait for the first pixels of a mono block.
psx-spx: nothing on the halves; the dev text (2026-12-25) has the 512 cycles.
Evidence: mdec-mono-dma (1001 ×1, 7001 ×4, 7501 #2 ×2, 7502 ×2, 9001 ×1).

### M55. How far the decoder runs ahead

**With nobody taking the output the decoder works on for about half a colour macroblock and then waits.** It shows when a picture is taken in slices: a pause of 3,000 cycles after every macroblock saves about 1,500 cycles of the next one at 24 bpp and 1,770 at 15 bpp, not all 3,072. A longer pause saves no more.

`mdec-time2` sends 30 macroblocks in one command. DMA1 takes them in slices, with DMA1 off between two slices:

- **One macroblock a slice, 3,000 cycles between:** from the second slice on, a slice takes 1,549 - 1,589 cycles at 24 bpp and 1,290 - 1,326 at 15.
- **Two slices of 15 macroblocks:** the second takes 44,563 - 44,589 cycles at 24 bpp for every pause from 3,000 to 50,000, and 44,299 - 44,316 at 15. Without the pause 15 macroblocks take 46,080.
Sure: 5 units, 10 logs. All ten logs are the same.
Noticed by: players that take a film in columns and upload each one before they start DMA1 again.
psx-spx: nocash's text has nothing on it. The dev text (2026-12-25) says that longer pauses than about 1,500 cycles a macroblock at 15 bpp and 1,250 at 24 add to the total one for one. Ours are 1,770 and 1,500.
Evidence: mdec-time2 (1001 ×2, 5501 #2 ×2, 7501 ×2, 7502 ×2, 101 ×2).

### M47. The input buffer keeps old words, and a short command decodes them

**The MDEC takes its input through a buffer of 32 words. When a command's words are used up in the middle of it, the decoder reads on through what is left there, to the buffer's end, and puts out every whole block it finds.** What is left there is older commands' words, or, by the same rule, the command's own from 32 words before if it is longer than that (no test here shows that case). So a command whose length isn't a multiple of 32 words has blocks behind its own that nobody sent. Pad with FE00h to a multiple of 32 and they are gone.

`mdec-phgate6` shows the words themselves. It fills the buffer with 32 blocks of one word each, all different, resets the MDEC, and sends a command of one word:

- 8 and 4 bpp: 32 blocks come out, the new one and then old blocks 2 to 32, each with its right value.
- 15 and 24 bpp: five macroblocks. The last two blocks are a Cr and a Cb, and nothing comes of them. (When finished Y blocks of an unfinished macroblock are there, they do come out: finding M57.)
- A command of 3 words and then, without a reset, one of a single word: the second starts at the buffer's first word again. Behind its block come the first command's words 2 and 3, then the old ones.

All 1,344 bytes printed are what this rule and finding M45 give. In `mdec-phgate8` the buffer holds between 4 and 32 blocks and FE00h behind them: the number of words that come out is right in 42 of 42 cases.

- **A reset keeps the words** and sends the buffer back to its first word.
- **Table commands leave them alone:** in `mdec-phgate11` a table sent between filling and decoding changes nothing about the number of blocks.

`mdec-mono-out` pads the same one-block command to 32 words in one row and not in another. Padded, exactly 16 words come out in every log.
Extended 2026-12-25: the old page had the extra blocks, but not where they come from.
Sure: 12 units, 45 logs. The logs of each `mdec-phgate` test are the same on its two or three units.
Noticed by: programs that decode a few blocks without padding: too many words come out, and what they hold depends on the picture before.
psx-spx: nocash's text says that dummy halfwords have to fill up the data, not what happens without. The dev text (2026-12-25) has the same rule, from other consoles.
Evidence: mdec-phgate6 (7001 ×1, 7502 ×1); mdec-phgate8 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-phgate11 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-mono-out (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### M59. An odd number of mono blocks upsets the next command

**The MDEC has two block buffers and one count of the blocks it has put out. When the mono blocks put out since the last reset add up to an odd number, every place of the next command starts out from the block before it, and colour is a block late too. If the decoder writes another block meanwhile, that one takes over within the place (the race below).** A second odd command puts it right again, and so does a reset. Six tests say so, on three units, an SCPH-7001, a 9001 and a 1001, one run each. The third and the sixth are ones the rule had never seen, and in the last three DMA moves every word of the late command. 

```
write:  every decode command starts at buffer 0; each block, Cr and Cb too, goes to the other buffer than the last
count:  2 bits; up by 1 for each mono block and each Y block put out; not for Cr and Cb, not by a new command
mono:   each block is read from the buffer of the count's low bit
colour: Cr from the buffer of the count's low bit, Cb from the other; each Y from the low bit's buffer at its turn,
        with the chroma of the quarter that the whole count names (0 to 3, as Y1 to Y4)
place:  a colour command goes on at the place of the macroblock (Cr, Cb, Y1 to Y4) where the last one ended,
        and still writes from buffer 0
reset:  clears the count and the place (the next colour command starts at Cr), not the buffers
```

So behind an odd count the first place shows what the other buffer last held, an old block even from before a reset. A macroblock moves the count by 4, at 15 bpp too, so the fault stays until a reset or another odd mono command. Behind 2 mono blocks nothing is late, but each quarter has the chroma of the quarter two on.

`mdec-oddmono` sends blocks of 64 chosen levels behind 0 to 4 mono blocks, `mdec-oddcol` a macroblock at 24 bpp behind 0 to 7. As a program (`dma/oddbuf.js`) the rule gives, in all six logs together:

| | Bytes | Wrong |
|---|---|---|
| mono at 8 and 4 bpp, late | 4,224 | 0 |
| mono, not late | 8,256 and 5,760 | 0 and 4 |
| a macroblock behind an even count | 6,768 and 11,280 | 0 and 0 |

The first number is `mdec-oddmono`, the second `mdec-oddcol`. The one wrong word is the last of a command on the SCPH-1001; the other two consoles have it right.

**What the rule was made from, and what not.** All bytes of `mdec-oddmono` are what it was made from. The count's size comes from `mdec-oddcol`: the forecast, written down before a console ran it, named 2, 4 and 6 and leaned to 6; 4 is right behind all eight counts. Unseen by the rule in `mdec-oddcol` were the lateness behind 3, 5 and 7 mono blocks, the second macroblock, and the reset. The three units print the same but for the race below and the one word, so count them as one measurement.

If each late place showed its own block, 4,089 of the first line's bytes would be wrong. Without the count's second bit 4,248 bytes of the last line would be. Words 16 and 40 of a quarter are left out in their low halves (finding M51).

**The unseen test.** `mdec-drawn` holds 24 runs of 4 to 7 commands drawn by a seed: 1 to 5 mono blocks at 8 or 4 bpp, or 1 or 2 macroblocks at 24 or 15 bpp, no reset inside a run. It prints a hash of each row of each block. The forecast by this rule was written down before a console ran it. With the rule as it stands above (`dma/drawn.js`), all three logs together:

| | Rows | Right |
|---|---|---|
| mono, late | 2,856 | 2,850 |
| mono, not late | 4,248 | 4,239 |
| macroblocks at a count of 0 | 1,920, of these 864 at 15 bpp | 1,920, 864 |
| macroblocks at a count of 2 | 960, of these 288 at 15 bpp | 960, 288 |
| a late macroblock alone, Y1 and Y4 | 432 | 432 |

If each place showed its own block, 0 of the late mono rows would be right; if each quarter had its own chroma, 0 at a count of 2. The other late macroblock rows have the race, described below: of all 2,592 late ones 1,316 show the block before, 954 fit with the later block for Y, Cr or Cb, and 322 with neither.

The 15 mono rows that aren't right are all the same row: the last of the fifth block, in 8 bpp commands of five blocks. Each log has 9 such commands and 4 - 6 wrong rows, not the same ones from log to log, behind even counts too. The one wrong word above is the last of such a command as well. Why is open.

**Behind extra blocks.** The last section of `mdec-drawn` sends a macroblock with 0, 1 or 2 blocks too many and 192 words of FE00h (finding M52), then a second macroblock without a reset. That one goes on at the place where the first ended. The line "place" of the rule was read off these rows, so they are no unseen test of it; the forecast had them otherwise for one extra block:

- One extra block, a Cr: the second command's first block is taken for a Cb, but written to buffer 0. The count is even, and yet everything is out of step: Cr is the extra block, Cb the first macroblock's Y4, and Y1 to Y4 begin with the second command's blocks 1 to 4 where 2 to 5 were sent for them. 36 of 96 rows show that, 45 the later Y block, 15 neither. The sixth block is a new Cr, and the MDEC waits, busy, for a Cb.
- Two extra blocks, a Cr and a Cb (behind a reset, which put the place back from Cb to Cr; the cut commands of finding M57 show the same): the second command's first four blocks come out as Y1 to Y4 with that chroma, 96 of 96 rows.

**A race comes on top.** Whenever a place reads the other buffer than its own block went to (behind an odd count, or out of step behind one extra block), the decoder writes the next block into that buffer meanwhile. The place then begins with the block before and goes over to the block two further on, which is the one after the place's own. The buffers hold coefficients `c[p]` (finding M45), and the picture is made when a place is read. Times count from the begin of the place's reading:

```
reading: row r of the 8x8 block (0 to 7) begins at 64 * r and takes its 64 coefficients in pairs, 2 cycles a pair:
         p = 0 and 1, 8 and 9, ... 56 and 57, then 2 and 3, 10 and 11, ... 62 and 63
writing: the block after goes into the same buffer in the order its values come, 4 cycles a place, with a level or without:
         k = 0 to 63 is p itself if that block's q_scale is 0, else the k-th place of the zigzag order.
         It begins at 10, or when the words are there (below). Begun at B, the k-th place is the later block's
         in every pair whose reading begins at B + 4 + 4 * k or later, else the old one's
```

Cr and Cb do the same as Y. The writer is never more than one block ahead: while a place is read, one block is written.

`mdec-racedma` shows this with no CPU in it: behind one mono block, DMA0 feeds and DMA1 takes 8 mono blocks at 8 bpp or 2 macroblocks at 24 and 15 bpp (of the short ones 4, the first 2 printed), of dense blocks (63 values), middling (31) and short ones (7). Each command ran four times; the words are those of the first go. The begin at 10 was fitted on the mono places 2 to 7; 9, 11 and 12 do as well, 8 and 13 don't. Pace and order come from the tests before it. **The colour rows were not used for any of that.** With our program (`dma/racedma.js`), all three logs together:

| Behind one mono block | Words | Wrong | Wrong without a race |
|---|---|---|---|
| mono, places 2 to 7 (fitted) | 864 | 0 | 864 |
| mono, places 1 and 8 | 288 | 30 | 138 |
| colour, all but the next line (unseen) | 4,800 | 0 | 4,794 |
| the first macroblock of a dense command | 960 | 534 | 960 |

Begun at 8, 216 mono words are wrong, at 13 198; read one column after the other, 144. Behind no block all 6,912 words are right without a race.

**The words can come too late.** The words come from DMA0 in blocks of 32:

```
use:    a halfword is used when its level is written, the end code right behind the last level, the empty rest of the block after that
next:   the next 32 words are there 45 cycles behind the use of the last halfword of the 32 before
full:   a block whose last level stands at place 63 ends without its end code; that is used in front of the next block
```

That explains the wrong words of the table. A dense block takes 64 halfwords, all of DMA0's first block. Its end code is used at 252, the next words are there at 297, and the reading of the first place began at 256, when the block was written. So the writing begins at 41 instead of 10, in the first place of a dense command only: Cr in colour, the first block in mono. With that 0 and 0 words are wrong in the last line and the second. The later goes print only a hash. Of the 36 goes of dense commands 29 have the hash this gives. The other 7, all in colour, have the one for a begin 8 cycles later; that is open.

**Drawn commands.** `mdec-racedraw` (28 runs) and `mdec-racedraw2` (32 runs) draw the kind of each block, dense to a DC alone, and the q_scale, 0 to 2, at all four depths, behind 1, 2 or 3 mono blocks. They print a hash of each row. As a program (`dma/chunks.js`), all three logs together; 8 rows a log show a block from before the test and can't be judged:

| | `mdec-racedraw` | `mdec-racedraw2` |
|---|---|---|
| Rows | 5,352 | 6,120 |
| right by all of the above | 5,178 | 5,889 |
| without the "full" line | 5,178 | 5,841 |
| written in the order of p at every q_scale | 3,716 | 4,158 |
| without a race | 1,335 | 1,524 |

The numbers 10 and 45 were chosen on `mdec-racedraw` and written down before a console ran `mdec-racedraw2`; so there the row without the "full" line is an unseen test. The "full" line was added after it. The rows that are still wrong are open.

**DMA0's own counter tells another time.** Both tests also watch how many blocks DMA0 has left, for commands of blocks that are all alike, in a loop of some 20 cycles. For dense blocks it fits: the second to fifth block go 297 - 307, 595 - 605, 1,077 - 1,097 and 1,589 - 1,599 cycles behind the first, by the rule 297, 594, 1,075 and 1,587. But two blocks of 32 halfwords with 5 to 30 empty places at their end let the next one go after 536 - 546 cycles, whatever the number, where the rule has 547 for 5 empty places and 447 for 30. So DMA0's block goes when the MDEC block that used the words up is finished, empty places and all. With no empty place it takes 780, the step of the "full" line. The rows want the words earlier than that: with DMA0's time only 5,673 rows of `mdec-racedraw2` are right. How both can be is open.

**When the CPU moves the words** the race is less regular, since the words come later and the output isn't always taken. Rows of late macroblocks in `mdec-oddcol`, all logs:

| Place | Rows | The block before | The later block | Neither |
|---|---|---|---|---|
| Y1 | 120 | 120 | 0 | 0 |
| Y2 | 120 | 30 | 75 | 15 |
| Y3 | 120 | 15 | 83 | 22 |
| Y4 | 120 | 99 | 18 | 3 |

In every log Y2 changes at row 2 and Y3 in row 1 or 2, by run (rows from 0). "Neither" are the one or two rows in which it changes. Y4 is overwritten only where a second macroblock follows in the same command. In that second macroblock all four places race, and Cr does too: its first row is the block before's (12 of 12 rows seen), from the third on it is the later block's (63 of 72; in the others the Y block is changing). The mono blocks of `mdec-oddmono`, 64 levels each and fed by the CPU, show no race.

The clock's order and pace were found on these rows by a second reader; we ran it again (`dma/oddbuf.js`). It fits here if the reading stands still now and then, we think because the output is full. In Y3's place that is 34 cycles into row 1. With it, all eight rows of that place come out right in 3 of 3 and 15 of 15 late macroblocks of the two tests, with one free number a run: how many places were written when the reading went on, 41 to 55. Read one column after the other, 0 in `mdec-oddcol` do. Of the rows in which the second macroblock's places change, 8 of 9 with a settled Cr fit, each with a stop and a start of its own.

**Short blocks lose the race almost at once.** `mdec-qbias` and `mdec-round` decode single blocks of one or two coefficients at 8 bpp and read all that comes, the old blocks of finding M47 included. Those are short as well, and lie in the input buffer already. We counted the blocks since the last reset and compared the next one with finding M45:

| Blocks so far | Next block right | Next block wrong |
|---|---|---|
| even | 324 and 409 | 0 and 0 |
| odd | 0 and 0 | 72 and 183 |

The first number is `mdec-qbias`, the second `mdec-round`. All logs but the SCPH-1000's are in the table. In 72 and 183 of the wrong ones the block's own first row stood in the first two words behind it.

The rule gives that row, and no more: rows 1 to 3 of the same place belong to the later block already, but for the higher coefficients. We can judge that where the later block is flat and the block before has a coefficient at place `p` = 14 or higher (`c[p]` as in finding M45). With row r made from the later block's coefficients at `p` < 16r - 2 and the block before's at the rest, no byte is wrong:

| The later block | Blocks | Bytes | Wrong by this mixture | By the buffers without a race | In row 0 of these |
|---|---|---|---|---|---|
| flat 80h, `mdec-round` | 105 | 3,360 | 0 | 1,960 | 0 |
| flat 80h, `mdec-qbias` | 2 | 64 | 0 | 24 | 0 |
| flat FFh, `mdec-qbias` | 26 | 832 | 0 | 624 | 0 |

A flat 80h is a block of zeros, so nothing is free there. FFh only says that the DC is large: **in the last line we picked the DC, level 507 at q_scale 0, because it fits.** No other level does. The border fits at 16r - 2 and at 16r - 3 alike; at 16r - 4 and at 16r - 1 280 and 280 bytes of the first line are wrong. Rows 4 to 7 of this place aren't printed. **This mixture is the race as these short blocks run it, not a rule for others:** on the late mono blocks at 8 bpp of `mdec-oddmono` that a later block follows it gives 1,953 wrong bytes of 2,304, the buffers alone none. The clock above gives the lines of `mdec-round` too, with no number left to choose, if the later block is written in zigzag order: 0 bytes wrong, in the order of `p` 280. In `mdec-qbias` it is the other way round: 0 and 0 bytes wrong in the order of `p`, 16 and 208 in zigzag order. By the rule that depends on the later block's q_scale. That block is a leftover in the input buffer here, and we don't know its q_scale. **So the order is a fit, one yes or no for each of the two tests, and no proof.**

`mdec-idct` shows whole blocks, in its section RING: a command with its own block and some old ones, and a second command behind it without a reset. When the first gave an odd number of blocks (27 logs), rows 1 to 4 of the second's output were the later block's in 22, so these need the race too; with an even number it came out right in 26 of 26. The other five, all from one SCPH-7501, had a buffer full of leftovers. There rows 1 to 3 differ and rows 4 and 5 fit (27 of 27 logs), as that mixture has it when the block before is a real picture. We don't know those old words, so we can't compute the rows.

**The one SCPH-1000** (one log a test) hands the CPU one whole block fewer for each command: 31 from the first one, where many other logs have 32. By the blocks that came out, 5 of its 11 blocks in `mdec-qbias` and 8 of 16 in `mdec-round` don't follow the rule. If each command really made one block more than the CPU got, 0 and 0 don't. Finding M44 shows a loss of the same kind on it, one word of every 32.
Sure: 11 units, 146 logs.
Noticed by: programs that decode single 8x8 pictures, one command each: every second one is garbled. Whole macroblocks never make the count odd.
Corrected 2026-12-25: this page first gave rows 2 to 8 to the block after, then, for all blocks, the mixture above. `mdec-oddmono` was made to check that, and it failed.
It also had places without a level written faster, a guess from the short blocks; `mdec-racedma` disproved that.
Not covered by these tests: a mono command behind a colour command that ended inside a macroblock.
psx-spx: nocash's text has nothing on it. The dev text (2026-12-25) has the first row from the block before, the other seven from the block after, and the whole block before the last in the last place, from other consoles. That is this rule with the race lost at once, and with nothing left to write behind the last block.
Evidence: mdec-oddmono (1001 ×1, 7001 ×1, 9001 ×1); mdec-oddcol (1001 ×1, 7001 ×1, 9001 ×1); mdec-drawn (1001 ×1, 7001 ×1, 9001 ×1); mdec-racedma (1001 ×1, 7001 ×1, 9001 ×1); mdec-racedraw (1001 ×1, 7001 ×1, 9001 ×1); mdec-racedraw2 (1001 ×1, 7001 ×1, 9001 ×1); mdec-qbias (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); mdec-round (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); mdec-idct (1000 ×2, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).
Left out: mdec-qbias 5501 ×1 (a list of the CPU's registers after the test stopped, not its output); mdec-round 5501 ×1 (the same).

### M58. DMA0 blocks: words beyond 32 in the input buffer are lost

**The MDEC asks DMA0 for words from the moment its 32-word buffer is empty until it is full, and doesn't look whether a whole block still fits. What doesn't fit is lost, and the command then waits for ever for those words.** So when DMA0 sends two blocks or more, their size must divide 32: 1, 2, 4, 8, 16 or 32. A single block may have any size up to 32: 6, 8 and 24 words work.

It shows in the number of words that the status says are still to come (bits 0 to 15, plus one) when DMA0 has sent everything:

| DMA0 blocks | Words lost, by the rule | Words still missing |
|---|---|---|
| 2 of 18 | 4 | 4 |
| 2 of 24 | 16 | 16 |
| 6 of 24 | 48 | 48 |
| 8 of 30 | 112 | 112 |
| 1 of 40 | 8 | 8 |
| 1 of 64 | 32 | 32 |

(The third row: the first two blocks lose 16 words. Only when all 32 are used does the MDEC ask again, so it's 16 words for every pair.) In all of them DMA0's CHCR says that it has finished. Blocks of 8, 16 and 32 words decode the same picture in the same time: 74,153 - 74,194 cycles.
Sure: 8 units, 20 logs.
Noticed by: programs that choose the DMA0 block size so that it divides the picture's length. They hang on a console and run in an emulator with an endless buffer.
psx-spx: nocash's text gives 32 words as the largest block. The dev text (2026-12-25) has the 32-word buffer, and that a 33rd word written while the output is blocked is lost.
Evidence: mdec-time2 (1001 ×2, 5501 #2 ×2, 7501 ×2, 7502 ×2, 101 ×2); mdec-mono-dma (1001 ×1, 7001 ×4, 7501 #2 ×2, 7502 ×2, 9001 ×1).

### M61. DMA1 blocks: more than 32 words are read before they exist

**DMA1's request means that 32 words are ready, or the command's last ones. With a block of 48 or 64 words DMA1 doesn't wait inside the block; it finishes too early and its data are wrong.** Blocks of 4 to 32 words take the same time.

A picture of 24 macroblocks takes 74,200 - 74,231 cycles with blocks of 4 to 32 words. With 48 it is "done" after 49,567 - 49,574, with 64 after 37,264 - 37,265, at both depths. So 48 words take as long as 32 should, and 64 as well: one DMA1 block goes for every 32 words that the decoder makes, 512 cycles at 24 bpp and 768 at 15, whatever the block's size.
The end is no better guarded: in `mdec-rules` (two units) one 15 bpp macroblock, 128 words, was asked for in six blocks of 24. DMA1 finished with 144 words written.
Sure: 7 units, 17 logs.
Noticed by: programs with larger DMA1 blocks: a picture that ends early, with rubbish in it.
psx-spx: nocash's text says "max 20h" for the MDEC. The dev text (2026-12-25) says that with more than 20h words the transfer completes with wrong words.
Evidence: mdec-time2 (1001 ×2, 5501 #2 ×2, 7501 ×2, 7502 ×2, 101 ×2); mdec-rules (7001 ×4, 9001 ×3).

### M42. A command counts its words in 15 bits

**Only the low 15 bits of the word count work. With bit 15 set, the MDEC asks for as many words as those bits say (F000h: 7000h words, 8000h: none), then stops asking and stays busy for ever. DMA0 and DMA1 hang.** The longest command that was seen to finish has 7800h words.

`mdec-time` sends 61,440 (F000h) words for 320 dense macroblocks. After 28,672 (7000h) of them the data-in request goes away. The status then reads A6007FFFh at 15 bpp and A4007FFFh at 24 (the count minus one, in 15 bits), and DMA0 has 400h blocks of 20h words left, in every log.
`mdec-time2` decodes 160 macroblocks from 30,720 (7800h) words without trouble. Between the two only 8000h itself was tried, in `mdec-rules` on two units, with the enables off: the status shows 7FFFh at once. Eight words written by the CPU all the same are counted down, and nothing comes out.
Corrected 2026-12-25: the old page gave 10,240 words as the longest command that finished.
Sure: 11 units, 55 logs.
Noticed by: a program that sends a long film picture, or several, as one command.
psx-spx: gives the command 16 bits for the number of words, in both texts. That more than 7FFFh can't be used isn't there.
Evidence: mdec-time (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); mdec-time2 (1001 ×2, 5501 #2 ×2, 7501 ×2, 7502 ×2, 101 ×2); mdec-rules (7001 ×4, 9001 ×3).
Left out: mdec-time 5501 ×1 (the console didn't answer, the log holds no result).

### M63. The command word has to come from the CPU

**DMA0 doesn't start on an idle MDEC: the data-in request comes up only when a command is waiting for words. A stream whose first word is the command itself hangs before its first word.** Five units.
In `mdec-mono-dma` DMA0 sits busy with its whole block left, and the MDEC's status reads 80040000h; the same stream runs when the CPU writes the command.
Sure: 5 units, 10 logs.
Noticed by: a player that puts the command in front of the data and sends both by DMA.
psx-spx: both texts say that usually only the command word is written to the register and the parameters come by DMA0. That agrees. Whether a second command may stand in the stream behind the first isn't there, and nobody here tried it.
Evidence: mdec-mono-dma (1001 ×1, 7001 ×4, 7501 #2 ×2, 7502 ×2, 9001 ×1).

### M49. The seven cycles behind a reset

**A write to either MDEC register less than 7 cycles behind the reset is lost; from 7 on it is taken.** That holds for a write of the enables and for a command, from an idle MDEC as well as from one in the middle of a command. A status read in that time can be wrong: the word last on the bus, or rubbish.

- **By single cycles** (`mdec-reset2`: a store of 80000000h, N cached nops, the second store): enables and commands are lost up to N = 5 and 5 and kept from N = 6 and 6. A nop is a cycle, the second store one more.
- **From six idle and five busy states** (`mdec-reset4`, `mdec-reset7`: six tries a cell): at 6 cycles 0 and 0 of 6 tries got through in the best cell, at 7 cycles 6 and 6 of 6 in the worst. Busy means here: a table or a picture half sent, or output that nobody reads.
- **Reset and enables in one write** (E0000000h) leave the enables off.
- **What a read gives:** behind a store lost at N = 0 to 3 the console's bus still holds that store's word: 60000000h behind the enables, 40000001h behind a command. The one SCPH-1000 returns 00000000h there, and 00000001h behind a command at N = 0 and 1. At N = 4 and 5 the store is lost too, but the read behind it is right, 80040000h, on all. With no store in between, the read is right at N = 0 and 1 and wrong at some N from 2 to 4. On the SCPH-1000 and one SCPH-5501 it was wrong at N = 7 too, when the seven cycles are over.
Sure: 8 units, 35 logs.
Noticed by: players that write the reset and the enables one after the other. Whether the enables arrive depends on whether the code was cached: a hang that comes and goes.
psx-spx: nocash's text only says what the reset does. The dev text (2026-12-25) has the 7 cycles, from other consoles, and the advice of two reads.
Evidence: mdec-reset2 (1000 ×1, 1001 ×2, 5501 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); mdec-reset4 (1000 ×1, 1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); mdec-reset7 (1000 ×1, 1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### M43. After the reset the MDEC is ready

**Once those seven cycles are over, no time is needed: a 32-word table goes in by DMA0 in about 75 cycles, whether the enables were written a few or 4,096 cycles behind the reset.** The 75 cycles run from a timer read before the CHCR store to the timer read in front of the CHCR read that shows it done.

`mdec-reset` tries 14 waits in three orders of enables and command. Of its transfers 1,897 finished, 1,556 of them after exactly 75 cycles, all within 39 - 85.

35 didn't: the DMA was still busy after 2 ms and the status read back 60000000h. All of them are the very first row, no wait between the reset and the enables (N = 0), one in each of 35 logs. In the other 11 logs that row finished. It looks like finding M49's lost store. But every row runs twice and the second is printed, so its code came from the cache, and by the test's program 9 cycles lie between the two stores, where 7 are enough. The cause is open.
Corrected 2026-12-25: the old page called the reset instant. It takes seven cycles (finding M49).
Sure: 11 units, 46 logs.
Noticed by: an emulator that charges a reset hundreds of cycles.
psx-spx: gives no time for it, except for the 7 cycles in the dev text.
Evidence: mdec-reset (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×15, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### M53. Behind a table the MDEC loses what reaches it in the next 3 cycles

**A word that reaches the MDEC less than 4 cycles after the last word of a table is lost.** Count from the last word's arrival, not from its store: behind many stores in a row the table's last words still wait in the CPU's store queue, and a decode command stored up to seven no-ops later is lost, a few more where its code isn't in the cache. Quantiser and scale tables alike. (Three units, one log each a test, alike but for three rows of `mdec-phgate43`.)

`mdec-phgate38`, `-40` and `-41` send a table, then K no-ops, the word 3E000001h, a decode command, and one word of data. When the command is lost, the data word behind it is taken as the command (the status then ends in FE00h). Each row runs its code twice and prints the second pass, but other code of the test pushes some of it out of the cache in between. The addresses in the built programs show where: in 22 of the 82 rows of `mdec-phgate40`, 52 of the 182 of `mdec-phgate41`, none of `mdec-phgate38` (`dma/tailcache.js`).

- **The table's words far apart** (`mdec-phgate38`), so that the queue is empty: a command stored K no-ops behind arrives K + 1 cycles behind, but never sooner than 2. It is lost at K = 0, 1 and 2 and taken from 3 on, behind either table.
- **One no-op behind each of the table's stores** (G): with its code cached the largest K lost is 1 in `mdec-phgate41` and 2 in `mdec-phgate40`, where the first two stores have no no-op between them, so that one store waits in the queue to the end.
- **All 33 stores back to back** (`mdec-phgate40`, F): the queue is full. Lost at K = 0 to 6 and at 10, taken at 7 to 9 and from 11 on. The row K = 10 isn't cached.
- **Only the table's last 4, 8, 16, 24 or 32 words back to back** (`mdec-phgate41`, F, a colour table): with its code cached the largest K lost is 7. Over all rows it is 11, in a row that isn't cached.

With 12 no-ops or more no row shows the command lost. 52 rows of `mdec-phgate41` decide nothing: a command of padding only stands in front of their table, and they read 8204FFFFh at every K. Probably the MDEC, deaf behind the padding (finding M56), never saw the table or what follows.

The 4 cycles come from `mdec-phgate38`. For stores in a row the arrival has to be worked out with the store rules in [finding 53 of the CPU chapter](cpu.md). For the cached rows that is right in 50 of 50 (`mdec-phgate38`), 59 of 60 (`mdec-phgate40`) and 96 of 96 (`mdec-phgate41`). The one that doesn't fit is F at K = 7 in `mdec-phgate40`: taken, though by the rules the command arrives 3 cycles behind. The same K behind 8, 24 and 32 stores in a row is lost, as it should be. Why is open. `mdec-phgate43` moves 16 stores in a row against the refresh, to sixteen places: 25 of its 26 cases come out the same at every place, one (P 1, K 10) doesn't.

The busy bit fits. `mdec-tablebusy2` writes command and table with 33 stores, G no-ops behind each, then n no-ops and three other instructions, and one status read, which waits for the queued stores. The first n that reads idle:

- G = 0 or 1: n = 1, and at n = 0 the status is A004FFFFh, busy with no word missing.
- G = 2, 4 or 8: n = 0.

By the same store rules a command written after a status read that shows idle comes too late to be lost. No test here tries it.
Sure: 7 units, 22 logs.
Noticed by: a program that sends a command right behind a table without reading the status.
psx-spx: nothing on this in either text.
Evidence: mdec-tablebusy2 (1001 ×2, 5501 #2 ×2, 7501 ×2, 7502 ×2, 101 ×2); mdec-phgate38 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-phgate40 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-phgate41 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-phgate43 (7001 ×1, 7501 #2 ×1, 7502 ×1).

### M56. Behind a command of padding only, the MDEC is deaf for about 260 cycles

**When a decode command holds nothing but FE00h, words written in the next 240 cycles or so are lost: the next command and what follows it. Behind a command with a block nothing is lost, once the block's output has been read.** Three units, one log each, all alike.

`mdec-phgate46` and `mdec-phgate47` fill the input buffer with FE00h, send a command with 1, 2 or 4 words of FE00FE00h, wait d cycles, and write a new command and its first word:

| d | New command | Word behind it |
|---|---|---|
| 0 to 240 | lost | lost |
| 256 | lost | taken, as a command |
| 272 and more | taken | taken |

The length of the command makes no difference. That fits finding M47: the decoder reads the buffer to its end, 64 halfwords of FE00h here, at about 4 cycles each.
In `mdec-phgate48` the command holds one mono block. Its 16 words are read, and a new command written at once is taken at every d from 0 to 4,096.
Sure: 3 units, 9 logs.
Noticed by: a program that sends an empty command and then a real one without looking at the busy bit.
psx-spx: nocash's text has nothing on it. The dev text (2026-12-25) says that each padding halfword costs 4.7 cycles, and that a command written before the busy bit is off can be lost.
Evidence: mdec-phgate46 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-phgate47 (7001 ×1, 7501 #2 ×1, 7502 ×1); mdec-phgate48 (7001 ×1, 7501 #2 ×1, 7502 ×1).

### M57. Which block the status names

**Bits 16 to 18 of the status name the block the decoder is working on or waiting for, not the one waiting to be read: 4 is Cr, 5 Cb, 0 to 3 Y1 to Y4.** Two units.

`mdec-rules` ends a 15 bpp command (32 words, no old blocks behind it) 10 coefficients into its block k, and reads all output away:

| The data end in | Output words | Status | Field |
|---|---|---|---|
| Cr | 0 | 8604FFFFh | 4 (Cr) |
| Cb | 0 | A605FFFFh, busy | 5 (Cb) |
| Y1 | 0 | A600FFFFh, busy | 0 (Y1) |
| Y2 | 32 | 8601FFFFh | 1 (Y2) |
| Y3 | 64 | 8602FFFFh | 2 (Y3) |
| Y4 | 96 | 8603FFFFh | 3 (Y4) |


The unfinished block is dropped. In mono the field is always 4. The busy bit stays on only when the data end in Cb or Y1, so "not busy" doesn't mean that the picture was whole.
Sure: 2 units, 7 logs.
Noticed by: code that finds out from the status where a decode stopped.
psx-spx: nocash's text says that the bits name the output block while output is waiting, and has 4 = Cr, 5 = Cb. The dev text (2026-12-25) says what stands here.
Evidence: mdec-rules (7001 ×4, 9001 ×3).

### M52. Blocks behind the last macroblock

**When a picture's data hold one or two blocks more than its macroblocks, the command doesn't end: the MDEC stays busy, and the next picture hangs. Four to seven extra blocks hang the next picture too; three don't.** 96 or more words of FE00h behind the extra blocks end the command, but the next picture then comes out shifted.

`mdec-tail` sends 8 macroblocks and K more blocks (a DC each) at 24 and 15 bpp, takes 8 macroblocks by DMA1, and starts a second picture without a reset. Eight tries a case, the same in all logs:

| K | 2,000 cycles after DMA1's end | Second picture |
|---|---|---|
| 0 | idle | finishes |
| 1 | busy, waiting at Cb | hangs |
| 2 | busy, waiting at Y1 | hangs |
| 3 | busy at Y2, output waiting | finishes |
| 4 to 7 | busy at Y2, output waiting | hangs |


`mdec-pad` puts FE00h behind one or two extra blocks: with 64 words more the picture still hangs, with 96 (the next length tried, in 14 of the 17 logs) and up to 6,400 it ends idle. The second picture then finishes with 123 words wrong for one extra block and 204 for two; without an extra block none is. The DC of the extra block makes no difference. `mdec-pad2` finds the same step between 64 and 96 words for pictures of 2, 4, 8 and 16 macroblocks.

A converter makes such blocks when it takes the end-of-picture code (1FFh) for a block's DC.
Sure: 7 units, 37 logs.
Noticed by: films that hang a console at always the same picture and run in an emulator.
psx-spx: nocash's text has nothing on it. The dev text (2026-12-25) says that a command that ends inside a macroblock can stay busy.
Evidence: mdec-tail (1000 ×1, 1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); mdec-pad (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×5, 101 ×1); mdec-pad2 (1000 ×1, 1001 ×2, 5501 #2 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### M62. Output that nobody took stays in front

**A new command doesn't clear the output buffer. Words the last DMA1 left behind come out first, and push the next picture back.**

`mdec-leftover` decodes two macroblocks at 15 bpp and lets DMA1 take 224 of the 256 words. The CPU then still finds 32 words. Without that read, a macroblock sent next begins with those old words: its transfer finishes normally, its first four words are the old ones, and only 68 of 128 words are right.
Sure: 11 units, 37 logs.
Noticed by: a player that asks for fewer words than a picture has: every later picture is shifted.
psx-spx: nothing on this in either text; both say that a reset aborts the command.
Evidence: mdec-leftover (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### M60. DMA1 puts the blocks in place by its own count

**DMA1 sorts the 8x8 blocks of a macroblock into rows while it writes. It counts its own words for that, not the decoder's: words the CPU took before are simply missing, and everything behind them moves up.** The second half rests on one log each of two units.

At 15 bpp a macroblock of 128 words goes to RAM like this, in groups of four words, counted in the order the decoder makes them: 0 to 3, 32 to 35, 4 to 7, 36 to 39, and so on; Y3 and Y4 follow in the same way from word 64 on. In `mdec-rules2`, with one word read by the CPU before DMA1 starts, it is 1 to 4, 33 to 36, 5 to 8, ...

At 24 bpp the groups have six words, 0 to 5, 48 to 53, 6 to 11, and so on. `mdec-rules2` doesn't print that; the 1,024 pictures of `fuzz-mdec` (finding M45) come out right with it.
Read by the CPU, a macroblock comes as Y1, Y2, Y3 and Y4, one whole 8x8 block after the other.
Sure: 9 units, 21 logs.
Noticed by: programs that look at the first word before they start DMA1.
psx-spx: both texts say that DMA1 does the sorting. The dev text (2026-12-25) adds that MADR points to the right place when a transfer goes on.
Evidence: mdec-rules2 (7001 ×1, 9001 ×1); fuzz-mdec (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-mdec 5501 ×6 (older builds of the test, in which every second picture is another, and in one log all the mono pictures too); fuzz-mdec 5501 ×1 (an older build that prints 16 pictures only, all right (finding M45)).

## Open

**DMA**

- **Three channels waiting at equal priority,** and DMA3, DMA5 and DMA6 against each other (finding D42). `dma-tie6` with DMA6 at the others' number, and one with DMA3, would tell.
- **Why the first two blocks run together** when three channels with three different numbers wait (finding D44), and which of the three is second there. We have it with DMA6 first only.
- **MADR stored 4 or 5 no-ops behind an OTC's start** (finding D52). The test ran these two cases from uncached code. The same with the code moved by 2,048 bytes would tell.
- **What the CPU's accesses cost a DMA, one by one** (finding D41). We have sums over an upload. The order in which a waiting store, a waiting read and a DMA's next block get the bus was measured by several tests, but we have no rule that gives all their rows, so it isn't a finding.
- **Why the CPU's loads and stores beside an upload differ a little on the SCPH-1000 and 1001** (finding D43).
- **DMA3's word time on the SCPH-7502** (finding D55): the test should print 1F801018h.
- **SyncMode 3, DMA5, and a slice transfer with chopping on.** Nothing here tried them. The dev text says that the first and the last lock a console up.

**The MDEC**

- **The enables right behind the reset in `mdec-reset`** (finding M43). In 35 of 46 logs the first row didn't start its DMA. By the test's program the enables come 9 cycles behind the reset, 2 later than finding M49 asks for.
- **The SCPH-1000's lost words.** Our one unit decodes right: all pictures of `fuzz-mdec`, which come and go by DMA. When the CPU moves the words, some are lost (findings M44, M51, M59). `mdec-color` looks as if one input word of every 32 were lost, `mdec-qbias` and `mdec-round` as if one block of each command were. That can be this unit or the model. Another SCPH-1000 would tell.
- **How many words the CPU loses in mono, and when** (finding M51).
- **What decides the wrong words of finding M51.** The dev text has it for slow reading only; ours come at every speed.
- **The coefficient's smallest value at q_scale 0,** -800h or -7FFh (finding M45). No picture of any test tells. A block with level -512 at q_scale 0 and little else would.
- **What the MDEC does in the 4 cycles behind a table** (finding M53), and whether a command written right after a status read that shows idle is always taken. In one row of `mdec-phgate40` (F, K = 7) a command is taken that by the rules comes too early.
- **When DMA0's next words reach the decoder** (finding M59). The picture's rows want them 45 cycles behind the end code, DMA0's counter says that the block goes only when the MDEC block is finished. Some rows of the drawn commands fit neither, and 7 of 24 goes of dense colour commands come 8 cycles later than the rest. With the CPU moving the words the reading must stand still somewhere, and we don't know what decides where.
- **The last row of the fifth block** in a five-block command at 8 bpp that the CPU reads: sometimes wrong, and not always the same ones (finding M59). The same commands read by DMA1, or at another pace, would tell whether it is the reading.
- **`mdec-rgb1` on one SCPH-9001.** It decodes 14 small pictures at 24 bpp. The test counted 7 time-outs there, and most of the pictures came out wrong; on an SCPH-7001 and an SCPH-7502 all are right. The CPU reads there too. One run.
- **The tables behind a reset and a power-off.** Two tests on one SCPH-7001 say that both tables survive a reset, and the dev text says so too. The `mdec-phgate` tests load them once, reset, and decode right, on an SCPH-7001, 7501 and 7502. On one SCPH-7001 they outlived the power too: `mdec-ptab` decodes without loading a table, and after each of three times without power 72 of its 72 rows were as right behind `mdec-pad`, which had loaded tables of its own. By our notes the power was off for 15 seconds, 2 minutes and about 6 minutes; the logs don't say (one folder is named after the 15 minutes that were planned). But the console hung on our rig all the while, whose serial lines may feed the board a little. We haven't measured that. So a console alone may forget sooner, and what the tables hold after a real cold start is open. The same program from a disc, on a console that hangs on nothing but the mains and a television, would tell.
- **A command as the second one of a DMA0 stream** (finding M63).


### Tests this page does not use

12 more tests of DMA and the MDEC have no public log yet and aren't cited. Most of the others that aren't named here are steps on the way to a test that is, or time a DMA6 against single stores and reads (`dma-otc-...`), for which we have no rule.

## What cost us the most time

**Priorities that did nothing.** `concurrent-dma` started an upload and a sound transfer together, in four priority settings, and the finishing times hardly moved. We wrote that the priority fields have no visible effect, and put it online. But the sound channel spends nearly all its time waiting for the SPU, so the two almost never asked together, and the test couldn't show a priority at all. Only tests that arm the channels with the enables off and release them with one store (`mdec-dma01`, `dma-tie24p`, `dma-tie6`) made them ask in the same cycle (finding D42).

**A difference between consoles that the test made.** The old page said that an SCPH-1001 treats the CPU's loads during an upload in another way, and an SCPH-1000 seemed to confirm it. The test looked only every 3,850 cycles whether the upload was over. On these two it ended just behind a look, on the others just before. When a reader saw that, we first wrote that the consoles don't differ at all. That was wrong too: another test, with shorter turns, shows 3 to 5% (finding D43). A test's own step belongs beside its numbers.

**An MDEC that hung now and then.** The same program ran one day and hung the next, or ran after a change that had nothing to do with it. We looked at the decoder, the padding, the DMA. The cause was the store in front: the enables came fewer than 7 cycles behind the reset and were lost, or not, by whether the code was in the cache. `mdec-reset2` moved the store cycle by cycle (finding M49).

**Pictures that are off by one.** Our decoder had most bytes right and the rest wrong by one, so it had to be a rounding. We tried 49 pairs of rounding modes for the two passes. The pair that won on one small test picture was worse on real film pictures. Two things were missing, and no choice of rounding could stand in for them: values are made odd before the first pass, and each single product is cut, not the sum. While the first was missing, every search for the second gave a false answer. With both in place the scale table's width in the second pass was left, and it showed at once. Then every test agreed, and the rule was still wrong: random pictures with wild tables showed that both passes also lose their upper bits (finding M45).

**The odd miss in a clean table.** Some rows of `mdec-qbias` and `mdec-round` were wrong by whole rows of pixels, while the same block alone was right. We carried them as exceptions to the dequantiser. They have nothing to do with it: the blocks before them add up to an odd number. Our rule for that left some rows over. A reader found a mixture of two blocks that fitted every byte we could judge, and we made it the rule. Then a test with blocks of our own choice disproved it: there each place simply shows the block before it. The logs before had only ever held very short blocks, and what they showed was a race that such short blocks lose (finding M59). A rule that fits every log is still only as wide as what the logs were fed.

**Blocks from nowhere.** A command of one block gave many. We took the extra ones for the decoder running over random memory. They are old input: `mdec-phgate6` filled the buffer with numbered blocks, and they came out in order (finding M47).

**DMA3 and films.** That a CD DMA beside the MDEC hangs a console was handed down, and players read each sector by the CPU because of it. `mdec-cddma` tried it in every order on three consoles. It finishes (finding D55).


## Against other emulators

What two emulators do differently from the consoles, read in their source, **by reading, not run**. Only points that stand in one place of the source and that software could notice.


### PCSX-Redux

**Commit bcf5b3ea403926dd17688ab152bd28d552cd4efc, `src/core/psxdma.cc`, `mdec.cc`, `mdec-decoder.cc` and `psxhw.cc`.** Its MDEC follows measurements on other consoles in much of this chapter: the coefficients, both passes and the colour sums (M45, M44), the input buffer that a reset keeps (M47), the block field (M57), DMA1's own count (M60). What differs:

| Where | What it does | Consoles |
|---|---|---|
| `MDEC::runDecoder` | the decoder takes no time; what paces a film is DMA1's length | finding M41: 512 cycles a block |
| `MDEC::write1` | loses enables in the reset's own write, but takes a store right behind it | finding M49: lost for 7 cycles |
| `MDEC::runDMA0` | inside a block, too, DMA0 waits until there is room | finding M58: words are lost |
| `MDEC::runDMA1` | inside a block DMA1 waits for the next word | finding M61: it reads on |
| `MDEC::startCommand` | counts the command's words in 16 bits | finding M42: 15 bits |
| `round5` in `mdec-decoder.cc` | at 15 bpp, rounds the colour to 8 bits as at 24 bpp and then again to 5, signed output too | finding M44: one rounding |
| `decodeBlock`, `MDEC::readCode` | a run that goes past coefficient 63 uses up its halfword | finding M45: that halfword starts the next block |
| `MDEC::popWord` | read by the CPU at 24 bpp, every word is the right one | finding M51: two words of each block aren't |
| `HW::dmaServed` | keeps the order of service for a read of 1F8010F8h, and lets nothing wait by it | finding D42: it decides who goes next |

### DuckStation

**Commit b09d761f37907686ed7598c05eefd361e4cc29f0, `src/core/dma.cpp` and `mdec.cpp`.** The MDEC rows are about its normal routines, not the old ones that the settings offer. What differs:

| Where | What it does | Consoles |
|---|---|---|
| `ShouldSetIRQFlag` | a finished transfer sets its DICR flag only when bit 23 is on too | finding D51: the channel's own enable is enough |
| `UnhaltTransfer`, the write of DPCR | goes through the channels from 0 to 6 (a comment there says that priorities are still to be done) | finding D42 |
| `TransferChannel` | a SyncMode 0 transfer happens at once and its time is added to the CPU | finding D40: the CPU runs on from its cache |
| the write of CHCR, chopping | delays the whole transfer by at most 500 cycles, then does it in one piece | finding D48 |
| `TICKS_PER_BLOCK` | 448 cycles a block | finding M41: 512 |
| `DATA_IN_FIFO_SIZE` | an input buffer of 1,024 bytes, emptied by a reset | findings M47 and M58: 32 words, kept |
| `WriteRegister` | takes the enables from the reset's own write, and a write right behind it | finding M49 |
| `DecodeRLE_New` | a positive coefficient comes out two halves too low when level \* q \* table / 4, rounded down, is odd, and as -1 half instead of 0 when level \* q \* table is 1 to 3 | finding M45 |
| `DecodeRLE_New` | a zero in the quantiser table works like q_scale 0 | finding M46: the coefficient is gone |
| `DecodeRLE_New` | at q_scale 0, too, places the values in zigzag order | finding M45: at position k itself |
| `DecodeRLE_New` | a run that goes past coefficient 63 uses up its halfword | finding M45: that halfword starts the next block |
| `IDCT_New` | adds up whole products with the full scale table and rounds once a pass | finding M45: each product is rounded down, and the passes take 13 and 12 bits of the table |
| `YUVToRGB_New` | rounds the colour before it takes its low 9 bits | finding M44: the wrap comes first |
| the 15 bpp output | rounds to 8 bits as at 24 bpp and then again to 5 | finding M44: one rounding |
| `CommandWord` | counts the command's words in 16 bits | finding M42: 15 bits |
| a command with blocks missing or too many | drops the unfinished macroblock and becomes idle | finding M52: stays busy and hangs the next picture |

