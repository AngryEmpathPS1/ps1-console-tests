# mdec-tail3, and what three forms of a DMA1 run's end print (frozen 2026-12-23, before any console run)

Three forms: **base** (src), **reqend** (land_mdecreqend), **third** (not built): the block field steps to 4 when Y4's stage ends; the last words are
out MDEC_RUN_END (45) later; bit 27 stays down until then, comes up for a few cycles, and DMA1 takes them. DMA1's end is where src has it.

Status top halves, last state with block 3 -> the state between -> after DMA1's end. K = blocks behind the picture.

| test | depth, K | base | reqend | third | consoles, kept logs |
|---|---|---|---|---|---|
| mdec-tail2 | 24, 0 | 2403 2c04 8404 | 2403 - 8404 | 2403 2404 8404 | 2403 - 8404 |
| mdec-tail2 | **24, 1** | 2403 2c04 a404 | 2403 - a404 | 2403 2404 a404 | **2403 2404 a404, 2 tries of 2, three consoles alike** |
| mdec-tail2 | 24, 2+ | 6403 6c04 e404 | 6403 - e404 | 6403 6404 e404 | 6403 - e404, 12 of 12 |
| mdec-tail2 | 15, 0 | 2603 2e04 8604 | 2603 - 8604 | 2603 2604 8604 | 2604 in 1 try of 2 |
| mdec-tail2 | 15, 1 | 2603 2e04 a604 | 2603 - a604 | 2603 2604 a604 | 2604 in 1 of 2 on the 1001, 0 of 2 on the 101 / 7001 |
| mdec-tail2 | 15, 2+ | 6603 6e04 e604 | 6603 - e604 | 6603 6604 e604 | 6604 in 7 / 8 / 8 of 12; 6e04 in 0 / 1 / 1 |
| mdec-edge D c15 (DMA1, bs 8) | 15, 0 | 2603 2e04 8604 | 2603 - 8604 | 2603 2604 8604 | 2604 (two skews) and 2e04 (two skews) |
| mdec-edge C (CPU reads) | 15 and 24, 0 | all alike: no DMA1 run | same | same | 2604 / 2404 to the last read |
| mdec-y12pad | 24, 0 | 2403 2c04 8404 | 2403 - 8404 | 2403 2404 8404 | 2404 for 46-82 cycles, 2c04 once, 8404 |
| mdec-y12pad2 | 24, 0 | as y12pad | as y12pad | as y12pad | 2404 for 46, 8404 |
| mdec-y12pad2 | 24, 6 / 12 / 18 / 24 | 6403 6c04 e404 | 6403 - e404 | 6403 6404 e404 | 6404 from 3489, e404 at 3535, all four; 6c04 once |

A "-" is no state between (at most one sample). No kept fine log has 1 block behind, or 15 bpp. mdec-edge has no 24 bpp DMA row and no K above 0.
mdec-edge's 8 bpp rows (504 samples of 6204 / 2204) are mono, where block 4 is all there is: they judge nothing here.

**24 bpp with one block behind, on its own line:** mdec-tail2's K 1 shows the state in both tries, its K 0 and K 2-7 in none of 14, yet y12pad2 shows it
for 46 cycles at K 0 and K 6-24. So I expect K 1 is not special and the 109-cycle poll stepped over the others: DMA1's own transfers hold the poll,
so its place against the end is not random, and 12 misses are not 12 draws. All three consoles print the same numbers: two draws in all.

## mdec-tail3's forecast (7001 and 1001)

- 24 bpp, K 0, 1, 2, 6: x404 (bit 27 down) for 46 +-12 cycles before the end, the same at every K. K 1 IS special if its window differs from K 2's
  and K 6's by more than 15.
- 15 bpp, every K: x604 (bit 27 down) for 45-100; mdec-tail2's counts say about 70. No finer guess.
- Bit 27 up with block 4 for under 10 cycles at the end, in some rows only.
- src prints 2c04 / 6c04 for 82 cycles at 24 bpp and 2e04 / 6e04 for 76 at 15 (PREDICTED.txt).
