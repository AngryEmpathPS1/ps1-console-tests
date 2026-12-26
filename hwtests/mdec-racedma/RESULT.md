# mdec-racedma, the result (2026-12-26, SCPH-7001, 9001, 1001, one run each, four goes a case)

**One clock, for every kind of block: a place of the buffer is written every 4 cycles, with a level or without, from 10 to 12 cycles behind the start of the reading; so a block is written in 256 cycles.** The reading as the DMA chapter's reader had it: 64
cycles a row, a pair of places every 2 cycles, columns 0 and 1 first. A place of the output shows, coefficient by coefficient, the block before where the writing has not come yet and the block after where it has.

| | words or rows right by it | without the race |
|---|---|---|
| mono, places 1 to 6 (what the clock was fitted on; experiments/mdec1/race/joint.js) | 144 of 144 rows, all three consoles alike | 0 |
| colour, 24 and 15 bpp, mid and short, both macroblocks; dense, the second (NOTHING fitted; colour.js, committed before it ran) | 1,600 of 1,600 words, each console | 3 |
| dense colour, the FIRST macroblock | 149 of 320 words | 0 |
The colour script first read DMA1's words in the wrong order (its control, N 0, said so: 1/8 right); that was put right, the clock was not touched.

**The first dense macroblock** is the only place the clock misses, and the only one whose four goes differ. Reading 1's other half says so: the writing also waits for the block's words, and at a command's start DMA0 has not brought them.
**Solved the same day from these logs (main's question: later by k DMA0 blocks?), experiments/mdec1/race/first.js:** ONE place of it is late, the first (Cr): its writing starts at 39 to 42 instead of 9 to 12; every other place keeps the clock, 0 of 512 bytes
off. The first block of 64 levels takes all 32 words of DMA0's first block, the next block's come with DMA0's second: k = 1, 30 cycles. The first place of dense MONO has the same 39 to 42; mid blocks (two to a DMA0 block) are not late.
**The second printing** (3 of 12 goes at 24 bpp, 4 of 12 at 15) is the same with that start at 47 to 50, 8 cycles more: found by its hash alone, so not fitted. What the 8 are is not known; the DRAM refresh in DMA0's block would be one.

## Against the forecast
| forecast | |
|---|---|
| N 0 as v0.377.555; later rows go over; every place alike; place 7 all old; short sooner than dense; chroma goes over too | held |
| speed 3.5 to 4.5 a level | held: 4 |
| start 85 | WRONG: 10 to 12. With it 18, 24 and 30 of 48 rows |
| 2.4 cycles for a place without a level | WRONG: 4, like the others |
| the four goes alike | held but for dense colour, two printings each |

**What it explains:** M59's "own coefficients at 0 .. 16r-3": row r is read from 64 r on, when (64 r - 11) / 4 = 16 r - 3 places are written. The 75 to 95 cycles and the 2 to 2.75 a place were fitted on blocks whose start nobody knew.
Two sizes of start fit (10 and 12, steps of 2): the data do not part them. Not tested: 4 bpp here, a count of 2 or 3 before, other DMA block sizes.
