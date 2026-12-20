# hwtests/ram-st-rd5 - forecast, frozen 2026-12-20 before any console run (zero-reach)

The core: `emu-forecast.txt`, v0.377.515 (HEAD) as SCPH-7001. Read each cell's minimum over its 8 phases (no refresh inside), then the step
k-1 -> k: the cost of one more independent ALU op.

In the core, 136 of the 288 steps cost 0 or less (every one in `node experiments/zr/p13/rd5step.js emu-forecast.txt`):
- WARM, with a pending op: R (RAM store) k1-k2, S (SPU store) k1, L (SPUSTAT load) k2-k8, M (RAM load) - the op runs inside the pending
  op's wait. N warm: every step +1.
- COLD, every P: in each line, the words after the line's first that the fill has already brought (0 at the same places for N), and a
  few NEGATIVE steps: S C 2 k1 -3, L C 0 k2 -4, L C 1 k1 -2, L C 2 k4 -4, L C 3 k3 -4, M C 0 k2 -3, M C 1 k1 -1. An added op moves the
  next line's fill out from behind the pending load.

What the census predicts (experiments/zr/alu/NOTES.md 17: where the core's step was <= 0, behind a pending store or load with the added
op at a new cold line, the consoles read +1 or +2 in all 7 cases; warm exact):
- **(a) An instruction never comes free in a COLD stream behind a pending bus op:** the consoles' cold steps are >= +1 where the core's
  are 0 or negative with P in R S L M; N cold and every warm cell as the core.
- **(b) The negative steps are the core's alone:** the consoles' cold L / M / S steps never negative.
- **(c) Neither:** the consoles' steps equal the core's; then the census's 7 are another shape (the fuzz host's own epilogue lines).
