# mdec-racedraw, the result (2026-12-26, SCPH-7001, 9001, 1001, one run each)

## DMA0's block times (T): the input is drawn off at the writer's pace
Dense command, 7001, cycles behind the first block: console 297 595 1077 1590 2136 2613; v0.377.555 32 520 1032 1544 2101 2568. **My frozen "one rule" printed 311 823 1335 because of a bug in drawsim.js** (the next chunk was asked for when its first
word was needed, not when the chunk before was used up): with that put right 296 592 1075 1587 2099 2611. The "contradiction with mdec-time2" in FORECAST.md was that bug. By kind, with the end code used up behind the block's empty tail: dense and mid
within 2 to 22 (now and then 20 to 60 more, the refresh by its look), short 2, drawn 6 to 61. The core: dense's second block 265 early, the third 75, then ~45; mid within 27.

## The rows (R), of 1,792
| form | 7001 | 9001 | 1001 | |
|---|---|---|---|---|
| no race | 445 | 445 | 445 | frozen |
| land_mdrace in the core | 1,030 | 1,030 | 1,034 | frozen |
| land_mdrace, ideal | 1,191 | 1,191 | 1,186 | frozen |
| one rule, by place | 1,023 | 1,023 | 1,024 | frozen |
| **one rule, by arrival** | 1,368 | 1,367 | 1,370 | frozen |
| one rule, by arrival, the bug put right | 1,673 | 1,664 | 1,683 | after the fact |
| the same, start 10, next chunk 45-46 behind | 1,725 | 1,717 | 1,739 | chosen on these rows |

- **A block is written in the order its coefficients come (zigzag at a q_scale above 0), 4 cycles each, runs and tail too.** Tried and worse: the tail by place (1,576), all empty places by place (1,508).
- q_scale 0 and 4 bpp as forecast: the clock holds.
- The rows want the end code used up as it is read; DMA0's times want it behind the tail (1,595 rows with that, start 11). TWO mechanisms (the hand-over inside the MDEC and DMA0's request or grant), not one number. OPEN.
- What is left at a q_scale above 0 is mostly row 1 alone. OPEN.

## Against the forecast
Held: count 2; 4 bpp as 8 bpp; no form gets everything. WRONG: DMA0's times the core's (I gave 85%); q_scale by place (60%); mdrace-ideal nearer than the one rule at q_scale 0 (70%; true of the frozen printouts, by the bug only).
The late first place of a dense command (39 to 42) is the next chunk's words, as ONERULE.md had it: its first words come ~40 behind the first block's end.
