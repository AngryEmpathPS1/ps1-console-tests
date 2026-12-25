# dma-tie6: a tie remembers the pair through a third channel (2026-12-25; forecast frozen in 05e77ab34)

The 7001 and 9001, two runs each. All four logs print the same 54 W rows and 216 G rows, and the same quiet phase (237), so the lock phases 0 and 512 were ONE start: two
consoles, one start, not four draws. 50,616 priming transfers a run, 0 not finished; the state 3804001f in every row.

## The answer

At equal DPCR priority, behind an OTC of 16 or 256 words, **the channel of the pair that was served last goes second**, in all three pairs (0 1, 2 0, 2 1), 12 rows of 12:
| pair | last | first behind DMA6 | "afresh, the higher number" said |
|---|---|---|---|
| 0 1 | 0 / 1 | 1 / 0 | 1 / 1 |
| 2 0 | 2 / 0 | 0 / 2 | 2 / 2 |
| 2 1 | 2 / 1 | 1 / 2 | 2 / 2 |
The three rows that part them all say "remembers". "DMA1 first" is out too. One rule holds this, dma-tie24p, mdec-dma01 and the control: **of the channels waiting at the same priority, the one
served longest ago goes first.** Three waiting at one priority is not in it, nor is DMA3 as the third.

Controls: N 0 as known (the last one served loses, 6 of 6); priorities 2 5 and 5 2 the lower number's channel whatever was last, 36 of 36.

## The times (T, a waiting timer read; none 24 at K 8 in mdec-dma01)

| | N 16 | N 256 |
|---|---|---|
| the OTC's end | 39 | 289 (279 + one refresh's 10) |
| the first of the pair | 78 | 328 |
| the second | 117 | 367 |
- An OTC inside one 1 KB line holds the bus like any block: 39 for 16 words is mdec-dma01's 39 for a 16-word MDEC block.
- Each of the pair ends 39 behind the one before (3 + 36), also behind the OTC, whichever goes first.
- A read that waited through the OTC gets in before the pair: a register read costs the pair nothing, a RAM read 3 (81 for 78). As clock-map's rules had it.

Forecast: the winner 55% to 40% this way round; the controls and every time as clock-map's rules said. src: its W rows read "ab" throughout (blocks overlap, priorities ignored).
