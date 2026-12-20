# hwtests/mdec-phgate4 - the emulator's rows, made before the console run (2026-12-20, zero-reach)

`emu-forecast.txt` (v0.377.515, SCPH-7001): no tail in any row (DMA0 reads only its block in the core, and the core has no tail).

CONSOLES (7001, 7502 identical; console-logs/2026-12-20-SCPH-{7001,7502}-mdec-phgate4-r1): the RAM behind DMA0's block changes
nothing - n4 p0 after a fresh table load has the tail (40 words at T 2633) whatever words 4-63 of the array hold, n8 p0 none (128 at
4701). DMA0 reads no word past its BCR; the tail is the MDEC's own past.

AND mdec-first2 again on the 7001 today (console-logs/2026-12-20-SCPH-7001-mdec-first2-r2, the same exe as 2026-12-11's): its first
four n8 rows have NO tail (4531-4557; 2026-12-11: 5241 in all), its c15 1 bs 8 none (3534; then 4857); its "last m8 n8", after the
two colour rows, the tail (5241). So the 2026-12-11 tails at n8 / c15 came from what an EARLIER PROGRAM left in the MDEC, past
mdec_reset and both table loads: input words 8 and up are kept by a reset and not written by the tables (n4's words 4-7 are).
