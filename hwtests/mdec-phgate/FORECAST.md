# hwtests/mdec-phgate - forecast, frozen 2026-12-20 before any console run (zero-reach)

`emu-forecast.txt`: v0.377.515 as SCPH-7001. No cell has the tail: bs 8 ends with bs 32 (n4 ~2490 / 2413, n8 ~4540 / 4453) by every
method, with and without the DICR writes. `emu-forecast-PH.txt`: the same with experiments/zr/_mkphantom2.js (PSX_CB_MDECPHANTOM=1):
every bs 8 cell +~768, every method, both DICR settings.

What the programs so far predict (the consoles: padbs / first2 / dma1x B / edge4 have the tail, edge2 / dma1x A do not):
- **(a) The DICR writes remove it:** Dy no tail, Dn the tail (edge4 writes DICR too and has it at n8 - so, if (a), only at n4).
- **(b) The end method decides it:** r / c (polled) no tail, d (delay + one read) the tail, in both D settings.
- **(c) n4 against n8:** n4 none, n8 the tail (edge2 is n4 only; but padbs / first2 / dma1x B have it at n4).
- **(d) Neither (all cells the tail, or none):** the run order / what ran before decides it (edge2 runs m8 n4 first after the tables).
