# hwtests/ram-st-rd3 - forecast, frozen 2026-12-19 before any console run (zero-reach)

The core: `emu-forecast.txt`, the `next` core (stack 5ba6aa29d2, base v0.377.514) as SCPH-7001; code buffer at 80014000 (I-cache index 0,
clear of the harness code). Each cell 128 trials, delays 0..127 cycles: every o mod 9 sampled (79 distinct o on N C 0 0).

`node experiments/zr/p13/rd3curve.js hwtests/ram-st-rd3/emu-forecast.txt 0 N CAB` - the cost above the cell minimum by o, union over the
arm's cells:
- N C (8-line stream): a window ~76 cycles wide, +4 with "6 5" at two neighbouring phases of every 9 (refresh-cold's 4 4 4 4 4 4 4 5 6).
- N A (3 lines after the read): the same, "6 5" every 9, the window's end ramping 3 2 1.
- N B (3 lines mid-stream): the same.
- N W: no hit.

ram-st-rd2 seemed to show the consoles' +5 / +6 and the core's in different arms; its 9-cycle delay step sampled only some phases of
the line, so that is not a finding. The question here: do the consoles show "6 5" at the same two phases of 9 in every arm, and the same
window widths and end ramps? If so the refresh against a cold stream is already the consoles' (refresh-cold, v0.377.78 / 233 / 234),
and ram-st-rd1's hit histograms differed only by sampling too.
