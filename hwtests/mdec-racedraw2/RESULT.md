# mdec-racedraw2, the result (2026-12-26, SCPH-7001, 9001, 1001, one run each)

## The rows, of 2,048 (every number of the first five lines frozen in 43f940c36c)
| form | 7001 | 9001 | 1001 |
|---|---|---|---|
| **the one rule, "asread", start 10, next chunk 45** | **1,943** | **1,943** | **1,952** |
| "behindtail", 41 | 1,879 | 1,879 | 1,891 |
| the simulator's old bug planted | 1,670 | 1,670 | 1,669 |
| land_mdrace in the core | 1,127 | 1,127 | 1,127 |
| no race | 508 | 508 | 508 |
| asread with the full-block rule (below), after the run | 1,959 | 1,959 | 1,968 |
None of the rows asread misses is right by behindtail (7001).

## The ladder of empty tails (experiments/mdec1/race/ladder.js), DMA0's blocks 2 to 4 behind the first, 7001
| empty places behind the last level | 0 | 5 | 10 | 15 | 20 | 25 | 30 | 20, 30, 49 (16 halfwords) | 40 |
|---|---|---|---|---|---|---|---|---|---|
| console | 780 1824 2834 | 544 1552 2592 | 536 1544 2568 | the same | the same | the same | the same | 1560 3592 5656 | 1560 3608 5661 |
- **5 to 49 empty places: no difference.** DMA0's next block goes when the block that used the chunk up is FINISHED, empty tail and all. Against behindtail a constant 19 to 43 early: the first block's own reading (it is seen up to a loop's turn late), so not
  "within 25" as forecast.
- **0: 240 cycles later.** A step, and a known one: a block whose last level stands at place 63 ends there, unread end code and all; the code goes as padding in front of the NEXT block (src's land_mdecrle), so the chunk is used up only when that one starts.
  My printouts did not have it (behindtail 563, console 780). With it (DS_FULL=1): 819, the same constant below it.

## Against the forecast
Held: 92% or more (94.9 to 95.3); asread nearer for the rows; no slope against behindtail; N 2. Held only as a shape: the times. Not foreseen: tail 0.
**OPEN, two readings side by side:** the rows want the next chunk's words 45 behind the reading of the end code, DMA0's counter says its block goes only behind the tail. Both cannot be the same event; what the rows see before DMA0's block is not known. In
numbers: 64 rows of 2,048 on the 7001.
What is left with the full-block rule: 89 rows, single ones by run, and the first places of three runs that begin with dense blocks (R10, R26, R30).
