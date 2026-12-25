# mdec-dma01: what the consoles do (2026-12-24; forecast frozen in 2faafb871)

The 7001, 9001 and 1001 (the old GPU's), lock phases 0 and 512: six logs. Every G and E row is the same in all six; the F rows differ only in where the
refresh falls. 52 of
the 207 lines were sealed when the rules below were written (0c5e58601) and opened afterwards (6fc7bb437): see "The lines read afterwards". Raw logs:
console-logs/2026-12-23-SCPH-*-mdec-dma01-*. This file compares with src: keep it out of the Fable round's folder.

## Measured (T at K 8; 24 with nothing started)

1. **A block has the bus for its words + 6 cycles**, from within 2 nops of the start store: a read issued in it goes at the end. 32 / 16 / 8 words: 55 / 39 / 31, DMA0, a
   table and DMA1 alike. src: 51 / 35 / 27 for DMA0, 54 / 46 / 38 for DMA1.
2. **The next block of the same channel comes words + 8 later** (DMA0, 16 words: 39, 63; 8 words: 31, 47, 63, 79). src: words. (DMA1's further blocks need 32 more words
   out, so its own spacing is not in these rows.)
3. **With the other channel waiting it is words + 7** (32 / 32: 55, 94; 8 / 8: 31, 46, 61, 76, 91). **The blocks never overlap.** src: both over at 54.
4. **The CPU gets in between any two blocks**, another channel's request standing or not: a read held by the first goes at its end. A register read there costs the
   second block nothing; a RAM read costs it 2 or 3 cycles.
5. **A refresh inside a block costs 10, in either channel**, at 31 (DMA0) or 32 (DMA1) phases of 256 for 32 words, 16 for 16, 8 for 8: one phase a word, always the full
   10. One due up to 6 cycles before the block costs its remainder, 6 to 1. src has just this for DMA0 (31 phases) and nothing for DMA1.
6. **DPCR's priorities are obeyed**: 0>1 DMA0 first, 1>0 DMA1 first, block by block: in 8 / 8 at 0>1 all four DMA0 blocks go before DMA1's one. src ignores them.
7. **At equal priorities the channel that went last loses.** Between tries: DMA1 first at 32 / 32 and 8 / 32, where DMA1 has one block and DMA0 ends the try; DMA0 first at
   8 / 8, 16 / 16 and 32 / 8, where DMA1 still has blocks to come after the window. Within a try: 8 / 8 goes 0 1 0 0 0 and 16 / 16 0 1 0 (by the spacing), not DMA0's blocks
   first as at 0>1. Alike by DPCR and by the MDEC's enables. Not swept with the last channel set on purpose.
8. **Released by the MDEC's enables both start**, one cycle later than by DPCR or CHCR. In src DMA1 alone does not start.
9. **The CPU is not held at the second channel's CHCR store.** The nops behind it run on (32 / 32: d + K constant), and the second block's end does not move with d for d 2 to
   36: 104, against 101 with both released at once. src holds the CPU there.
10. A RAM read just behind a DMA1 block (which writes RAM) is a cycle later than behind a DMA0 block: 65 against 64.

## The lines read afterwards (block sizes 16 / 16 and 8 / 32, and 8 / 8 in E)

The rules above, unchanged, give every block end in them: 16 / 16 at 0>1 39, 62, 85 (16 + 7 twice) and at 1>0 39, 62, 86 (16 + 7, then + 8 with DMA1 done); 8 / 32 at 0>1
31, 46, 61, 76, 115 (DMA0's four, then DMA1's 32 + 7) and at 1>0 55, 70, 86, 102, 118. The tie rule, an inference from two shapes then, fits the three new ones.

## The forecast

Right: 1 and 2 (the height), 5, 6, 7, 9 (no opinion given; the answer is yes), 11, 12. Wrong or partly:
- 1, 2: 31 and 32 phases, not 35-50; the pay is 31, not 32.
- 3: a table is NOT later than decode words. mdec-dmathru's 4 cycles between them belong to that test's code (the MDEC command stored right before CHCR), not to DMA0.
- 4: no dip in the middle or at the far end. mdec-reset22's 6 and 4.6 are not a property of the block.
- 8: a tie is not "the higher channel".
- 10: the first channel's blocks go first at 0>1; at a tie they mix.

Independent units: three consoles of three board generations, one program, two starts. Not covered: more than one DMA1 block in a row, DMA2 to 6 beside them, SyncMode 0.
