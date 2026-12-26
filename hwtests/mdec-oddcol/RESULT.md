# mdec-oddcol, the result (2026-12-26, SCPH-7001, 9001, 1001, one run each)

The frozen forecast's column "a count of 4" is right for all eight N on all three consoles; 2 fails at N 2, 3, 6, 7 and 6 fails at N 4 to 7 (I had leaned to 6). The checks N 0, R and N 1 hold.
T: both macroblocks late and shifted alike, as forecast. So a macroblock moves the count by 4 (its Y blocks), not by 6: by 6 the second would have a shift of 3.
Read with experiments/mdec1/oddcolread.js; the consoles differ only in where a race row changes (Y3's place: row 1 or 2, by run).

**The rule: one 2-bit counter of blocks put out.** Reset clears it; every mono block, and every Y block of a macroblock, adds one; a command does not touch it.
- Its low bit is the buffer the output stage reads (Cr is taken from that buffer, Cb from the other). The decoder writes from buffer 0 with every command, each block to the other buffer, Cr and Cb too.
- All of it is the quadrant of the chroma a Y block is given.
**The race** (seen, its clock not measured): behind an odd count a buffer is written while it is read. Y2's place shows its block in rows 0-1, the block two on from row 3; Y3's: row 0, then from row 2 or 3; between them
one or two rows of both. T: the chroma too changes part way (macroblock 2's Cr place: 25 at first, 31 later). Mono blocks of 64 levels fed by the CPU show no race; mdec-qbias's two-halfword blocks do.
Not tested: 15 bpp, input or output by DMA.
