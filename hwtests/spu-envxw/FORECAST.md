# spu-envxw - forecast, written before a console runs it (spu-fuzz, 2026-12-24)

This core (v0.377.547 as the 7001; core-predict.txt):
- W: a written ENVX reads back the old level (3FFFh) when the read falls in the first 220 + 24 N cycles of a sample, and 2000h shows up to 678 cycles later (voice 20).
- F: a linear fall of 8 a step stays at FFFCh for a whole step (8 samples at shift 14, 64 at shift 17), then 0.

Shapes:
- W-now: every row "2000 / 0": the write reaches the read latch. Fix: the write sets envxPrev too.
- W-old: the core's rows (a few cycles of the anchor apart). The latch is the envelope's alone and the core is right.
- F-clamp: ...4 then 0 at the step (beetle, psx-spx's MAX). F-one: FFFCh for ONE sample, then 0 (what a release does here, spu-envring S 20). F-step: the core's.
