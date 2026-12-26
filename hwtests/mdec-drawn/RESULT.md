# mdec-drawn, the result (2026-12-26, SCPH-7001, 9001, 1001, one run each; scorers experiments/mdec1/drawnscore.js, drawnp.js)

Forecast frozen in 1fdf4462df. Rows right, SCPH-1001 (the others within a few rows):

| rows | by the frozen lander | by v0.377.554 | forecast |
|---|---|---|---|
| mono behind an odd count | 949 of 952 | 0 | held |
| mono behind an even count | 1,413 of 1,416 | the same | held |
| colour at count 0 | 640 of 640 | 640 | held, 15 bpp too |
| colour at count 2 | 320 of 320 | 0 | held, 15 bpp too: 96 of 96 |
| colour at 1 or 3, one macroblock, 24 bpp, Q1 and Q4 | 96 of 96 | 0 | held |
| the same, Q2 and Q3 | 12 and 6 of 48 each: rows 0-1 and row 0 | 0 | held: the race |
| two macroblocks at 1 or 3 | the race in every quadrant | 0 | - |
| P K 1 | **0 of 192 words** | not compared | "near": FAILED |
| P K 2 | all but the CPU reads' halfwords | | held |

A 15 bpp macroblock moves the count by 4 as a 24 bpp one does: the commands behind them come out right.
**P K 1 (one extra block, padded) is the rule's own answer and the frozen lander's mistake:** the second command goes on at the macroblock's second place (Cb) but writes from buffer 0, so it is out of step without an odd count.
Consoles: Cr 26 (the extra block), Cb 25 (the old buffer 1), Y1 30, Y2 31 then 33, Y3 32 then 34, Y4 33 then 35. The lander took the place for the command's own count; corrected after this run.
**The mono rows left:** always the last row of the fifth block of a five-block 8 bpp command, which of them by run, behind even counts too. Not explained: KNOWN-OPEN, console behaviour or the CPU's read of the last words.
