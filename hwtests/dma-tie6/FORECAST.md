# dma-tie6: two channels waiting behind a third (frozen 2026-12-25, before any console run)

Built for clock-map's bus rules. src's printout is PREDICTED.txt; src lets the pair's blocks overlap and ignores DPCR's priorities, so its W rows all read "ab": it says nothing here.
"after DMA6" is all it measures. That DMA3 does the same is not shown by it.

## The question, W rows at equal priority behind an OTC (N 16, 256)

| pair | last | the tie remembers the pair | it starts afresh, higher number first (clock-map's default) | DMA1 first |
|---|---|---|---|---|
| 0 1 | 0 | b (1) | b (1) | b (1) |
| 0 1 | 1 | a (0) | b (1) | b (1) |
| 2 0 | 2 | b (0) | a (2) | - |
| 2 0 | 0 | a (2) | a (2) | - |
| 2 1 | 2 | b (1) | a (2) | b (1) |
| 2 1 | 1 | a (2) | a (2) | b (1) |

Three rows part the first two (0 1 last 1, 2 0 last 2, 2 1 last 2). Clock-map gives its default no better than even odds; I say 55% remembers, 40% afresh, 5% something else.
A fourth shape to watch for: the winner turns with something not in the table (the last channel served in the try BEFORE, DMA6 as "last" of a ring 6 -> 5 ... 0). A ring that goes on
downward from 6 gives the higher number too, so it cannot be told from "afresh" here.

## The controls

- N 0, equal priority: the channel served last loses, as mdec-dma01 and dma-tie24p: 0 1: last 0 b, last 1 a; 2 0: last 2 b, last 0 a; 2 1: last 2 b, last 1 a. If these fail, the priming
  does not do what it should and the rows above say nothing.
- Priorities 2 5 and 5 2: the lower number's channel, whatever was last: a>b a, b>a b, at every N.
- "primed <n> times, 0 not finished", the state 3804001f in every W row.

## The times (clock-map's rules; T from the start store's phase, a waiting register read)

- The OTC has the bus for N + 4, and 5 more for each 1 KB line it crosses (none here). The first of the pair starts 3 behind its end, 32 words take 36, the other starts 3 behind that:
  the pair's two block ends 39 apart, as mdec-dma01 has them.
- A register read that waited through the OTC goes at its end, a RAM read 1 later, both ahead of the pair; behind a RAM read the pair starts 3 later than otherwise.
- N 256 holds one refresh: up to 10 more, the same in every row of a run. Compare rows of one N within a run, not N 16 with N 256.

Runs: the 7001 and 9001, two starts each (lock phases 0 and 512).
