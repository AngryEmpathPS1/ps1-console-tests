# hwtests/ram-st-rd1 - forecast, frozen 2026-12-19 before any console run (zero-reach)

The core's rows: `emu-forecast.txt`, the `next` core (stack 60aa444538, base v0.377.512) as SCPH-7001. v0.377.510 prints the same 784
rows. Read each row's MINIMUM over its 8 phases: that is the cell with no refresh inside it. The phase sweep moves cells by +4 to +6 at
2 of 8 phases, the refresh as the core has it.

The core, store minus N (no store), at the refresh-free phase; sb = sh = sw and target A = target B in every cell:
```
cold (C)   g=0 1 2 3 4 5 6           warm (W)   g=0 1 2 3 4 5 6
  w0:      3   5 5 5 5 5 5             w0:      2   1 0 0 0 0 0
  w1:      5   5 5 5 5 5 5             w1:      2   1 0 0 0 0 0
  w2:      0   0 3 5 5 5 5             w2:      2   1 0 0 0 0 0
  w3:      0   3 5 5 5 5 5             w3:      2   1 0 0 0 0 7
```
dma-coldstart part 13's consoles (sh to A, cold) were at least 10-12 over the core's best phase at w0 g0, w2 g2 and w3 g1 (83 / 92 / 90
against <= 71 / 80 / 80). Part 13 printed one phase a trial, set by the trial sequence. Here every cell is printed at eight.

What each candidate predicts, by the store-minus-N minimum:
- **(a) A RAM write the read waits out:** +10-12 over the core at small g, the SAME in the warm arm, and sb = sh = sw. It would also
  have shown in hwtests/ram-store-io's warm `S 1 0`, which the core fits, so this candidate starts unlikely.
- **(b) The write and the next line's fill share the DRAM:** extra only in the cold arm, only where a line fill falls between the store
  and the read (w2 g2 / w3 g1, then on through the cells whose read sits in the next line); warm the same as the core. Its size may
  depend on the width (a byte or halfword store is a read-modify-write nowhere on the PS1 bus, so it should not).
- **(c) A page miss:** extra that moves with the target (A against B, another DRAM page and 64-byte block).
- **None of these:** all cells at the core's minimum. Then part 13's three cells were refresh placements the core's phase cannot
  reach, and the refresh model itself is the question.

How it is read: the consoles' row minima against the table above, cell by cell, per arm, width and target. Then a candidate is built only
for what survives, and `tools/discriminate.js --console` judges it.
