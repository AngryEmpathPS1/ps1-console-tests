# mdec-dma01: DMA0 and DMA1 wanting the bus at once (frozen 2026-12-24, before any console run)

src's own printout is PREDICTED.txt (hwtests/run.js, the 5501's BIOS; its quiet phase 106). Times are DIFFERENCES from the "none" row of the same run
(src: T 24 at K 8), so a cycle more or less in the timer read is out of them. "Block read" = what a timer read issued inside the block pays.

| # | question, row | src | I expect of the consoles | why |
|---|---|---|---|---|
| 1 | block read, DMA1 alone, 32 words: F out C, K 8 | +30, one value at all 256 phases | +32; +42 at 35-50 phases in one run of phases | mdec-dmathru: 47 or 57 against 15 |
| 2 | the same, DMA0 with decode words: F in C | +27; +37 at 31 phases, a slope behind | +32; +42 at 35-50 | mdec-dmathru |
| 3 | the same, DMA0 with a table: F tab C | as row 2 | +36; +46 | mdec-dmathru; no reason known |
| 4 | a refresh that falls late in the block | the full 10 | less than 10 in the middle or at the far end | mdec-reset22's dip; weak |
| 5 | both at once, 32/32: G both P, T at K 8 | +30: THE TWO BLOCKS OVERLAP, both over by the time DMA1 alone is | the read waits for one block (~+32) or for both (~+68); never both blocks in the time of one | one bus |
| 6 | the end of the later channel, both at once | the same as DMA1 alone | 32 cycles or more later than the first channel's | the same |
| 7 | who goes first, priorities 0>1 and 1>0 | nothing changes | the lower number's channel: CHCR0 clears first at 0>1, CHCR1 first at 1>0 | psx-spx DPCR |
| 8 | equal priorities | nothing changes | DMA1 first (as if 1>0) | psx-spx: the higher channel at a tie |
| 9 | does the CPU's read get in between the two blocks | - | no opinion; a yes reads ~+32 at K 8 in row 5 and a second wait for later reads | unmeasured |
| 10 | 8/8 and 16/16: do the channels take turns block by block | overlap | the first channel's blocks all go first if its request stays up; else turns | weak |
| 11 | started by MDEC1's enables (M) | DMA1 alone does not start within 128 cycles; DMA0 does | both start, within ~10 cycles of P's rows | the request is the enable and the FIFO's state |
| 12 | S rows: the second CHCR store d nops behind the first | the store waits for the first block's end | the CPU not held at DMA1's store behind DMA0's; so ends that move with d only until the first block takes the bus | mdec-y12pad's 1185 |

Rows 1-3 and 5-7 I would bet on. src fails 1 (the refresh), 5, 6, 7 and 8 if they hold.
A block size of 8 or 16 for DMA1 may move one block and wait (src: a request needs 32 words out); then its CHCR1 never clears in the row, and that is no fault.

Judging: compare differences, not raw T; the refresh rows by their width and height, not by the phase number (it is the run's). Two lock phases a console.
Runs: the 7001, 9001 and 1001. FUZZ-3 decides which rows are sealed before anyone reads a console log of this test.
