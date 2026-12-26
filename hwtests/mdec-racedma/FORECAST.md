# mdec-racedma, frozen 2026-12-26 before any console ran it (the MDEC session)

PREDICTED-base.txt: v0.377.555. PREDICTED-norace.txt: + land_mdoutcount (the rule of the buffers without the race). Scorer: experiments/mdec1/race/clock.js (checked on rows made by a known clock: dense blocks give it back,
start to 4 cycles and speed; mid and short ones trade a later start for a faster empty place, so they cannot fix both).

**Reading 1 of experiments/mdec1/race/DESIGN.md, with the DMA chapter's reader's numbers:** the block two on is written into the buffer from 85 cycles behind the start of a place's reading, 4 cycles a level, 2.4 a place without one; a row is
read in 64. Rows of each place 1 to 6 of the 8 mono blocks behind one block (o the block before, N the block after, m both):

| | rows 0 to 7 | by "no race" | by v0.377.555 |
|---|---|---|---|
| dense | o o m m m N N N | all o | its own block |
| mid | o m m m N N N N | all o | its own |
| short | o m N N N N N N | all o | its own |

| what I expect | how sure |
|---|---|
| N 0, all kinds and depths: v0.377.555's hash | 95% |
| N 1 mono: NOT "no race": later rows go over to the block after | 85% |
| dense: every place alike (the same letters in places 2 to 6) | 70%: DMA0's blocks and DMA1's could each shift one |
| dense: at least 40 of the 48 rows by ONE start and one speed, the speed 3.5 to 4.5 | 60% |
| short: gone over earlier than dense | 80% |
| place 7: all o (no block after it) | 85% |
| 24 and 15 bpp: Cr and Cb go over too | 70% |
| the four goes of a case print one hash | 60%: DMA against the refresh |

**What would sink reading 1:** dense rows that need another start for each place, or a start that depends on the kind by more than the 20 cycles the reader's own spread has (75 to 95). If every place is all o, the writer waits for the reader and the
CPU-fed rows were something else.
