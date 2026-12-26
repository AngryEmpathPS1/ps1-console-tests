# mdec-oddmono, the result (2026-12-26, SCPH-7001 = 9001 = 1001, one run each, all 156 lines alike)

The frozen forecast FAILED where it was specific. It named the 26 lines that differ from src, and they do; none is what "rule", "off3" or "arr" print
(514 of 1,840 words off by "rule", 544 by src). The controls print src's, but for 12 bytes of a colour macroblock read by the CPU at 24 bpp (known: the low halves of
words 16 and 40 of each block are the next block's).

**What the consoles do (read off these logs, no forecast yet): two block buffers, used in turn.** The decoder starts each command at buffer 0; the output stage goes on
from where it was since the reset. Behind an odd count they are out of step: each place shows the block BEFORE, whole, and the first one what the other
buffer last held - across resets, too. experiments/mdec1/oddbuf.js: 0 mono words off on the three consoles, C N 1's first block (a colour block's old buffer) included.

**The colour macroblock behind one mono block (E N 1; experiments/mdec1/oddcol.js, row by row):** late the same way - Cr is the old buffer (Y4 of the
macroblock before), Cb is Cr's block, Y1 is Cb's, Y4 is Y3's. Each quadrant takes the chroma of the NEXT one (Q1 of Q2, Q2 of Q3, Q3 of Q4, Q4 of Q1). Y2 and Y3's places show the
block before for their first one or two rows, then a mixed one or two, then the block two on in the same buffer: it is written while it is read.

**M59's mixture is that last thing**: mdec-qbias's leftover blocks are two halfwords long and reach the buffer while it is read; a CPU-fed block of 64
levels does not. Not modelled yet: when a block's coefficients land against the rows.
OPEN: how far the chroma's count goes (N 1 can't tell a count of 2, 4 or 6), and the race's clock.
