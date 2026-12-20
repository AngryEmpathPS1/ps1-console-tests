# hwtests/mdec-powerup - the emulator's rows, made before the console runs (2026-12-20, zero-reach)

`emu-forecast.txt` (v0.377.515): no tail at any L (end ~421 + 512 L). `emu-forecast-PH.txt` (_mkphantom2, stateless): the tail at
every L. Candidate R' (_mkphram, power-on words FE00FE00h by assumption) would print the first file.

CONSOLE, SCPH-7001, each run the first program after a power cycle on the strip (main's ask; console-logs/2026-12-20-SCPH-7001-
mdec-powerup-r1 / r2):
- power-on 1: the tail for L 1-6 (L 1 1680, L 6 4259), L 7 a part of it (4535: ~+500), none from L 8 (4580 ... 16374).
- power-on 2: the tail for L 1-29, L 30 a part (16341), none at L 31 (16374).
So the RAM's power-on words DIFFER by boot (a draw, as the SPU phase), and the tail has a size: a part of it where few stale words are
left - the count of whole phantom blocks the stale words decode to, not only "a word not FE00FE00h", is what sets it.

POWER-ONS 3-6 (2026-12-20, main's yes: four more 7001 cycles, each off 5 s; the probe now dumps a 1-word command's phantoms, "D"):
identical - 31 phantom blocks, each flat, 83h 8Ch 95h 9Eh ... (+9 a block): the DC values 11, 48, 85 ... (+37) of the PREVIOUS run's
L-sweep blocks (words 0-30), and the same tail to L 29 / part at L 30 as power-on 2. So THE INPUT RAM KEEPS ITS WORDS THROUGH A
5-SECOND POWER-OFF: power-on 1 followed mdec-first2 (whose last decode wrote 8 blocks: tail to L 6, a part at L 7), power-on 2
followed power-on 1's sweep (words 0-30). Not a per-boot draw: the previous program's words. Power-on 7 after 10 MINUTES off (main's yes): the same 31 blocks - the words survive at least 10 minutes unpowered (not chased
longer; a first try at r7 failed at the runner's upload, nothing touched the MDEC, and the resubmission ran first).
D's rows are raw output words (the phantom blocks' pixels) by design.
