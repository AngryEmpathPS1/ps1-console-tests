# hwtests/mdec-phgate3 - the emulator's rows, made before the console run (2026-12-20, zero-reach)

`emu-forecast.txt` (v0.377.515, SCPH-7001): no tail anywhere (n4 64 words at D1, n8 128 at D2). `emu-forecast-PH.txt`
(experiments/zr/_mkphantom2.js, PSX_CB_MDECPHANTOM=1): the tail everywhere (n4 40, n8 104). Neither depends on the prep.

CONSOLES (7001, 7502 identical; console-logs/2026-12-20-SCPH-{7001,7502}-mdec-phgate3-r1):
- n4 p0 (words 0-3 of the input RAM): the TAIL (40 words at T 2631) after no prep, n1 p0, n2 p0, n4 p0, n4 p0 twice and n8 p0;
  NO tail (64) after n4 p4, n4 p28 and the raw 32-word FE00FE00h command - the preps that leave FE00 in words 4-7.
  So the MDEC reset sends the input RAM's pointer back to word 0 (n4 p0 twice = once), and what decides the tail is the stale
  word(s) right behind the command: FE00 none, table words or sparse blocks the tail.
- n8 p0: NO tail after any prep (128 words at T 4723), although mdec-first2's n8 p0 right after the tables and mdec-padbs's n8 p0
  and p8 have it. Open: mdec-phantom counts 2 phantoms behind an 8-word command, 3 behind 4-7 words - perhaps 2 are too few to
  raise the 32-word request, and those programs leave something else behind word 8.
