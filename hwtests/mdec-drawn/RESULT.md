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
**The mono rows left, over five runs a console (15; r2 to r5 are repeats):** only ever the last row (words 78 and 79 of 80) of the fifth block of an 8 bpp command of five blocks, never another mono row; behind even counts too.
Eight of the nine such commands do it, 69 times in 135: one in 15 runs of 15, one in 2, one never. How often goes with the command more than with the console. A spread and not a rule: the test prints a hash of the row, so neither which of the two
words nor what stands there is known, nor whether the MDEC or the CPU's read makes it. KNOWN-OPEN, console behaviour. A test that prints the words, and takes them at set times, comes before any model.
