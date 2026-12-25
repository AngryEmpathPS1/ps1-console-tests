# dma-tie24p - forecast, written before a console runs it (spu-fuzz, 2026-12-24)

What I knew when writing it: my own dma-tie24 results (hwtests/dma-tie24/RESULT.md), and one sentence from clock-map: DMA0 against DMA1 (hwtests/mdec-dma01) fits "at equal priorities the channel that went last loses",
where the last one was never set on purpose. I have not opened mdec-dma01's RESULT.md or its logs. This test set `last` before that sentence arrived.

core-predict.txt is v0.377.547 as the SCPH-7001: it holds the CPU until both are done, so both ends read 0 and only b (151) says anything. It is no forecast of the consoles.

**Forecast for the consoles** (E = where the channel's last block starts; about 4 for the one that goes first)
1. prio 2: DMA2 first in every one-block row, prio 4: DMA4 first in every one - whichever was armed first, whichever was last, at every al. Both are asking when the store lands, so DPCR alone decides.
2. Equal priorities (a 0/0, b 3/3, c 7/7): the channel served last goes SECOND: last 2 gives DMA4 first, last 4 gives DMA2 first; the arming order and the common value change nothing. The rival: a fixed order by the
   channel's number, the same for last 2 and last 4.
3. Four DMA2 blocks against one DMA4 block: with DMA2 above, DMA4 goes after DMA2's first block if a channel does not ask again at once (dma-tie24's point 4); last of all if DPCR holds at every block. At equal priorities
   DMA4 is first or second, never later.
4. One DMA2 block against two DMA4 blocks: DMA4's second block waits for the SPU, so DMA2 always gets in before it.
5. Never both at once: the second one's E is 23-27 behind DMA2's block, about 137 behind DMA4's.
