# dma-tie24p on the SCPH-7001 and 9001, two runs each (2026-12-24, spu-fuzz) - A READING, not a rule. src is not to be changed for it before the bus rules' round has answered (main)

Logs: console-logs/2026-12-23-SCPH-7001-dmatie24p-r1, -r2, 2026-12-23-SCPH-9001-dmatie24p-r1, -r2. `node hwtests/dma-tie24p/read.js <logs>`. Both channels armed, let go by one DPCR store; both requests were up before it (the S row).
Of 272 rows, 91 read the same in all four logs: the rest differ in b (a refresh or two), in the SPU's second block, or in the last block of four. Who goes first never differs: not by console, run, armed order or place against the refresh.

**1. Different priorities: DPCR decides, always.** DMA2 above: DMA2 first in 192 of 192 rows. DMA4 above: DMA4 first in 192 of 192.

**2. Equal priorities: THE CHANNEL SERVED LAST GOES SECOND.** 576 of 576: a block of DMA2 alone before the trial gives DMA4 first (288), one of DMA4 alone gives DMA2 first (288). The same for 0/0, 3/3 and 7/7, and for
either arming order. A fixed order by the channel's number is out.
It explains dma-tie24's unruly near ties: there nothing set who was last, so the winner of one trial left the loser served last and won the next as well, and four DMA2 blocks left DMA2 last, so DMA4 won in either order.

**3. A channel does not ask again at once behind its own block.** Four DMA2 blocks with DMA2 ABOVE: DMA4's one block still goes second (E 27, DMA2's last at 218-227 against 85-94 alone).

**4. One after the other:** the second starts 23 behind DMA2's block (4 -> 27) and 137 behind DMA4's (4 -> 141). One DMA2 block goes in front of DMA4's second block, which waits for the SPU.

The forecast held in all five points (its point 3 by the "does not ask again at once" branch). Clock-map had told me "the channel that went last loses" fits DMA0 against DMA1 before I wrote it; the forecast says so.

NOT SHOWN: "last" was always one block, moved some thousands of cycles before the trial; whether a third channel in between changes it, and how long it is remembered, were not tried.
