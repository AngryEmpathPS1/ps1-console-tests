# mdec-oddcol, frozen 2026-12-26 before any console ran it (the MDEC session)

From hwtests/mdec-oddmono/RESULT.md: the decoder starts each command at buffer 0, the output stage counts on from the reset (N mono blocks).

**Certain by that test, so a check of the test itself:** N 0 and R print src's picture (but the low halves of words 16 and 40 of a block, CPU reads); N 1 prints
mdec-oddmono's E N 1, but for what its first block (Cr, the old buffer) and the race's rows owe to what ran before.

**The question: the chroma's quadrant for N 2 .. 7** (shift s: quadrant q takes the chroma of quadrant q + s, round 4)

| N | count of 2 | count of 4 | count of 6 | blocks late? (all three) |
|---|---|---|---|---|
| 2 | 0: src's picture | **2** | **2** | no |
| 3 | 1 | 3 | 3 | yes |
| 4 | 0 | **0: src's picture** | 4 or more: something new | no |
| 5 | 1 | 1 | new | yes |
| 6 | 0 | 2 | **0: src's picture** | no |
| 7 | 1 | 3 | 1 | yes |

N 2, 4 and 6 decide alone: which of them are src's picture. I lean to 6: the output stage deals a macroblock out as six blocks, and one counter then serves both the buffers and the
quadrants. Against it: at N 1 the first two places still acted as Cr and Cb, which a plain count of 6 begun one late would not give. So about 50 : 35 : 15 for 6, 4, 2.
**T:** both macroblocks late and shifted alike; the second's Cr is the first's Y4. **R:** src's picture (the reset clears the count, not the buffers).
