# cd-dma3grid2: forecast, frozen before the console run (2026-12-18, spu-fuzz)

Exe: experiments/spuwgap/cd-dma3grid2-d9fcd226.exe. The core's run: emu-forecast-next.txt (next feec0a1822, as the SCPH-7001).

## What the core says

- **The GTE command between changes nothing.** X reads as C and Y as G, in every CHCR and BCR column.
- **BCR's upper half changes nothing**, chopped or not.
- **Unchopped:** C, G, X and Y wait the whole transfer (about 790) from N0; T beats at N0-N3.
- **1 / 1 chopped:** T beats at N0-N3 (6-8), then about 35. C reads about 30 at N0-N3 and about 65 from N4. G and Y read about 37
  throughout. X reads like C, one N earlier (about 69 from N3).
- **8 / 16 chopped:** T beats at N0-N3, then about 200. Every probe reads about 200 to 215 from N0.

## Shapes from round 1 and the ladder

- **Round 1 (cd-dma3grid, 7001 x3):** unchopped, a GP0 store beats at N0-N1 and the CD read waits at every N. So G and Y should beat
  at N0-N1 here; the core says they don't.
- **H-GTE:** the ladder's stat beat needs the GTE op. If so, X beats in the unchopped columns where C waits.
- **H-BCR:** the ladder's beat needs BCR's upper half. If so, C beats in the B10020 rows. Neither or both can hold; if neither, the
  ladder's beat lies in the host's end code, and this grid can't see it.
- **The CD session's pattern 2 (chopped):** the console waits at the next CHCR poll, not at the CD read. So the console's C and X in
  the chopped rows should read lower t than the core's, and a higher end.

## The read

SCPH-7001 x3 (console-logs/2026-12-18-SCPH-7001-cddma3grid2-r1..r3).
- **H-GTE and H-BCR both fail.** X never beats where C waits, and B10020 reads as B20 in every row. So the ladder's stat-read beat
  (r3 900012-309 op 2) is neither, or it is the race below.
- **A rare beat at N0.** Run 3 alone has three such rows: C unchopped, X 1 / 1 and X 8 / 16 read t 15 at N0, where runs 1-2 read about
  790 / 41 / 209. A read right behind the CHCR store sometimes beats the take, a draw run to run. Not to be modelled from one run
  (console rule 3); a spread round is owed.
- **The store window holds in every column, every run.** G beats at N0-N1 (t 6 / 8) and Y at N0 only, since the GTE op takes slot 1:
  unchopped, 1 / 1 and 8 / 16 alike. The core never lets it beat (round 1 gives a RAM store one slot). This is the round's model
  change: 2 cells per GP0 row, 1 per Y row, in all six columns.
- **1 / 1 chopped reads: the console is slower than the core, not faster** (the CD session's pattern 2 expected the opposite).
  - C reads 41-52 at N0-N3 against the core's 25-36, and 72 from N4 against 62-77.
  - Fixed spikes in all runs: C at N6 is 141-146, X at N5 212-221, G at N6 109; the core reads 62 / 64 / 68 there.
  - T from N4 is a flat 37 on the console, 31-38 in the core.
- **8 / 16 chopped:** loads match within about 10, apart from the store window.
