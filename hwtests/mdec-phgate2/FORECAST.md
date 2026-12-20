# hwtests/mdec-phgate2 - the emulator's rows, made before the console run (2026-12-20, zero-reach)

`emu-forecast.txt` (v0.377.515, SCPH-7001): no tail in any section. `emu-forecast-PH.txt` (experiments/zr/_mkphantom2.js,
PSX_CB_MDECPHANTOM=1): the tail (+~770 at n4, +~770 at n8) in every section. Both cores are stateless here: neither can print a
section-dependent tail.

CONSOLES (7001, 7502, identical to a few cycles; console-logs/2026-12-20-SCPH-{7001,7502}-mdec-phgate2-r1):
- n4 p0 bs 8: the tail in S1 (3198), GONE in S3 (2499) after eight FE00-padded polled runs, BACK in S5 after the tables are
  reloaded, still there in S7 after eight raw n4 p0 bs 32 runs.
- n8 p0 bs 8: no tail in any section (4534-4540), though mdec-first2's n8 p0 right after the tables and mdec-padbs's n8 p0 have it.
- bs 32: the same in every section (n4 2430<2485, n8 4470<4530) - the tail never touches bs 32.
So the tail is state the earlier decodes leave in the MDEC (the input FIFO's stale words or pointer); STATUS's 2026-12-11 "not
padding, state or address" is overturned for state.
