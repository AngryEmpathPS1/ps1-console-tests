# dma-tie24 - forecast, written before a console runs it (spu-fuzz, 2026-12-24)

core-predict.txt is v0.377.547 as the SCPH-7001 (32.8 s here). It is this core's present rules, printed; main keeps src as it is whatever the consoles say, until the bus rules' round has answered.

**What this core prints**
- Alone (A): one GPU block's interrupt at K 16, one SPU block's at 132 (o 18); a second store 5 or more nops behind an SPU block's start holds the CPU to the block's end (o 156).
- Together: the CPU is held at the second store until both are done (o = b = 152-166) in every row with DMA2 first and in those with DMA4 first and fewer than 5 nops, so both ends read K 0. DMA4 first with 5 nops
  or more: the SPU block, then DMA2 (19 for one block, 99-109 for four).
- DPCR's priorities and the RAM load change next to nothing.
- f (the first block's interrupt) equals the last block's: DICR bits 0-6 are not modelled here.

**What to read off the consoles**
1. **o and b.** o well under b: the CPU runs on behind its second store and every end is timed. o = b: the store holds it, and only b (the bus free) and the ends past it say anything.
2. **Who goes first on a tie** (d 0-4, both waiting): E2 + o against E4 + o. By DPCR (prio 2 and prio 4 swap them), by the channel's number (prio 2 = prio 4), or by the first store (first 2 and first 4 swap them).
   Under `=` the last two alone can decide.
3. **At what d the second channel can no longer go first:** the arbitration's moment, to a nop, in each order.
4. **Between blocks** (n2 2 / 4 beside n4 1): f2 and E4 say whether the SPU's block goes in between DMA2's.
5. **The total.** b - o or the later end, against the two alone added up: less = they overlap; more = a turn is paid.
6. **al 0 against al 1:** ~10 cycles later where the refresh falls inside.
7. **The load:** if it is let in between the two, b (its own completion, + 3) falls short of the later end.

f = the first block's end only if DICR bits 0-6 do what psx-spx says; the A rows show it (f2 of n 4 well under E2).
