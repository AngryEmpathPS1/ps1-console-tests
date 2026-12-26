# gpu-mdec-cpu: clock-map's forecast for land_twochan (2026-12-26, before any console ran it)
Both on v0.377.555 + land_mdoutcount + land_mddrain (scratch/_cores/two_mdd), as the SCPH-7001: PREDICTED-twochan0-7001.txt without the lander (PSX_CB_TWO 0), -twochan1- with it. They part only where M 5 or M 6 runs beside the upload (up 1).
| row, mean of the four starts | without | with | the console |
|---|---|---|---|
| L 6 up 1, K 1,200 | 4,093 | 3,607 | nearer 3,607: under 3,700: 80% |
| L 6 up 1, K 600 / K 200 | 2,017 / 736 | 1,845 / 617 | nearer the lander's: 75% |
| L 5 up 1, K 1,200 | 3,706 | 3,610 | under 3,650: 75% |
| R 6 up 1, the longest gap | 84 | 70 to 75 | 70 to 90, does not decide; a refresh or an MDEC-out block more in it |
| the words DMA1 moved | 226 (K 1,200) | the same | the same: 70% |
| DMA0's words at L 6 up 1, K 1,200 | 128 | 96 | does not decide: the loop ends sooner |
**What would refute the lander:** L 6 up 1, K 1,200 at 4,000 or more on the 7001 or 9001: then the CPU does stand while the MDEC's blocks go beside an upload. Between 3,700 and 4,000: the CPU stands for something else there (a turnover, DMA1's gap), and the lander is not the whole rule.
The SCPH-1001 like the others in the L rows: 65%.

## RESULT (2026-12-26, one run each on the SCPH-1001, 7001 and 9001; 7001 = 9001 to the digit)
Means of the four starts, beside the upload:
| row | 1001 | 7001 | 9001 | core without | core with land_twochan |
|---|---|---|---|---|---|
| L0 up1 K200 | 618 | 622 | 622 | 615 | 615 |
| L0 up1 K600 | 1821 | 1823 | 1823 | 1818 | 1818 |
| L0 up1 K1200 | 3610 | 3619 | 3619 | 3611 | 3611 |
| R0 up1 | 4634 | 4245 | 4245 | 4240 | 4240 |
| R0 up1 gap | 43 | 40 | 40 | 41 | 41 |
| L5 up1 K200 | 609 | 612 | 612 | 652 | 620 |
| L5 up1 K600 | 1816 | 1817 | 1817 | 1905 | 1815 |
| L5 up1 K1200 | 3619 | 3612 | 3612 | 3706 | 3610 |
| R5 up1 | 4651 | 4244 | 4244 | 4317 | 4297 |
| R5 up1 gap | 45 | 46 | 46 | 67 | 63 |
| L6 up1 K200 | 619 | 612 | 612 | 736 | 617 |
| L6 up1 K600 | 1814 | 1821 | 1821 | 2017 | 1845 |
| L6 up1 K1200 | 3615 | 3620 | 3620 | 4093 | 3607 |
| R6 up1 | 4696 | 4306 | 4306 | 4684 | 4654 |
| R6 up1 gap | 52 | 50 | 50 | 84 | 73 |

**The claim holds on all three, on data nobody had seen:** L 6 up 1, K 1,200 3,615 to 3,620 (forecast: under 3,700), the lander 3,607, without it 4,093. DMA0 moved 96 words there as with the lander (128 without). The 1001 like the others in the L rows, as forecast.
**The longest gap: my forecast missed** (70 to 90): 44 to 54 on the consoles, 70 to 75 with the lander. With a read in every turn (R 6 up 1) the 7001 needs 4,306, the core 4,654 with the lander, 4,684 without: a waiting read of the CPU's gets in between two channels' blocks on the console, here it waits through both. Not the lander's claim, and not mended by it: OPEN.
