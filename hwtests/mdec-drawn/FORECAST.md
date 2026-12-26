# mdec-drawn, frozen 2026-12-26 before any console ran it (the MDEC session)

PREDICTED-lander.txt: v0.377.554 + land_mdoutcount as gated (chain-7762f25df6). PREDICTED-base.txt: v0.377.554. They differ in 267 of the lines. Scorer: experiments/mdec1/drawnscore.js.

| rows | I expect | how sure |
|---|---|---|
| mono, any count | the lander's, every row | 90% |
| colour at a count of 0 or 2 | the lander's, every row (at 2 the chroma two quadrants on) | 24 bpp 90%, 15 bpp 80%: never measured |
| colour at 1 or 3, one macroblock, 24 bpp: Q1, Q4; Q2 rows 0-1; Q3 row 0 | the lander's | 85% |
| the same, Q2 from row 2 and Q3 from row 1 | NOT the lander's: the race, not modelled | 90% |
| colour at 1 or 3, 15 bpp or two macroblocks | the race takes other rows too; which, I do not know | - |
| P K 0 | the lander's but for the low halves of words 16 and 40 of a block (CPU reads) | 95% |
| P K 1, K 2 | near the lander's; K 1 a few words off (mdec-pad: 7) | 50% |

If mono rows fail, the rule is wrong for what the two tests did not hold: colour and mono mixed over several commands.
A new thing the runs can show: whether a 15 bpp macroblock moves the count by 4 as a 24 bpp one does (every command behind one says so).
