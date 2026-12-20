# hwtests/mdec-phgate5 - the emulator's rows, made before the console run (2026-12-20, zero-reach)

`emu-forecast.txt` (v0.377.515, SCPH-7001): no tail in any row.

CONSOLES (7001, 7502 identical; console-logs/2026-12-20-SCPH-{7001,7502}-mdec-phgate5-r1): the input RAM filled by a 32-word
command, then one raw decode. n4 p0 (stale words 4-31): F none; S, F8S, F16S, F24S, S8F the tail; S4F none. n8 p0 (stale 8-31): F,
S8F, S4F none; S, F8S, F16S, F24S the tail. With the tables loaded between ("T"): the same in every row.
So: the decoder reads on behind a raw command to word 31, past FE00FE00h padding (S at word 24 found from word 4), not wrapping to
word 0; any block there gives the tail; the table loads write nothing the decoder reads. experiments/zr/_mkphram.js (candidate R',
PSX_CB_MDECPHANTOM=2 on _mkphantom2) prints all 46 rows of phgate3 and phgate5 as the 7001 does.
