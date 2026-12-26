# mdec-racedraw, frozen 2026-12-26 before any console ran it (the MDEC session)

Printouts: PREDICTED-base (v0.377.555 + land_mdoutcount: no race), -mdrace (+ land_mdrace as it is in the core), -mdrace-ideal (the same rule worked out outside, experiments/mdec1/race/drawsim.js: also where the next block lies across two chunks,
which the core's form skips), -onerule-place and -onerule-arrival (ONERULE.md for DMA0). The simulator against the core: every row alike but those skipped ones. Rows of 1,792 alike with onerule-place: onerule-arrival 1,276, mdrace-ideal 1,200,
mdrace 1,007, base 397. Scorer: drawcmp.js.

**What parts the forms**
| | mdrace-ideal | one rule |
|---|---|---|
| T, dense: DMA0's second and third block, cycles behind the first | 32, 520 (the core's) | 311, 823 |
| a block that lies across two chunks | written through | ~40 cycles of pause in the middle of it |
| q_scale 1, 2 | by place (-place) or by arrival (-arrival) | the same question |

**Found while writing this, against the one rule as I gave it to main:** it lets the FIFO run empty at 4 cycles a coefficient, so DMA0's blocks go ~300 cycles later than the core's all through a dense command. hwtests/mdec-time2 has DMA0's END on ten
logs: dense, one macroblock, 2,186 on the consoles, 2,173 in the core; the slow drain gives about 2,400. So the decoder does take a chunk in one gulp, and the late first place (39-42 for 9-12) needs another reason. The nearest: the first block is
still being written when its reading starts, 30 cycles before its end; a block that ends sooner (mid, short) is done by then. In that reading nothing pauses inside a block.

| forecast | how sure |
|---|---|
| T: DMA0's times the core's within 60 cycles, not the one rule's | 85% |
| R, count 2: base (all forms print it) | 95% |
| R, q_scale 0, odd: mdrace-ideal nearer than the one rule | 70% |
| R, q_scale above 0: by place | 60% (the reader's mdec-qbias rows, flat blocks only) |
| no form gets everything: a rest at the first places and where a chunk ends | 70% |
| 4 bpp as 8 bpp | 85% |
