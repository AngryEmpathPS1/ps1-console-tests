# hwtests/dma-coldstart - forecast (frozen 2026-12-18 before any console run; spu-fuzz)

The core (next stack fe78ebddea + land_spuoddstart; emu-forecast.txt, table by experiments/spuwgap/dcstab.js): S - N 127-142 in every
(d, k) row. The block takes the bus 5 cycles after the start store, a fill or the Timer 2 read behind it waits for all of it. The end
column is 36 everywhere.

Candidates, each with its shape:
- THE CORE: S - N ~ the block's length (~130) at every d and k, k = 0 too (the read 3 cycles after the jr comes after the start + 5).
- FILLS HOLD IT (r3 900012-37: the console's 59 against 130 with one cold line behind the start): with k >= 1 and the first fill
  issued before the block's start (small d), the block waits behind the fills. S - N then falls below ~130 by about what the fills
  and the time after them overlap. If it takes the bus at the first free cycle after the last fill, the read behind (3 cycles on)
  still waits, so S - N stays ~130 and only N grows: indistinguishable from the core. If it needs a quiet gap, S - N ~ 0 in those
  rows. At large d (the block started before any fill), S - N ~ 130 as in the core.
- A LATER START COLD, NOT TIED TO FILLS: S - N falls at k = 0 too (no fill at all), by however much later the start is.
900012-37 says the console's S - N in row (d 0, k 1) is far below 130. If it is ~130 here, the fuzz case's hold is in its own
shape (MADR / BCR / mode stores in the window), not in fills.

## Round 1 read (7001, 7501-u2, 9001, 1001): S - N 123-140 in every row, the core's. Cold fills do not hold the block.

## Part 2 (frozen 2026-12-18 before its runs): the fuzz case's own stores in the window

SPUCNT mode 0, the transfer address, SPUCNT DMA write, D4_CHCR, then 32 cached nops and the reads. Eight places p across the sample,
from a settled mode 0 or DMA write. (Adding it moved part 1's code: emu-forecast.txt is re-run, part 1 rows within a few cycles of
round 1's.)
- THE CORE: S - N ~125 at every p, both prev: the mode is the store's, the block 5 after CHCR.
- THE MODE TAKEN AT THE SAMPLE'S UPDATE (SPUSTAT's mode bits follow SPUCNT once a sample, SPU_STAT_PHASE): the request waits for
  the next update after the DMA-write store. S - N ~0 at the p whose update lies more than ~40 cycles past the stores, ~125 where
  it comes within, so a step in p. If only a mode CHANGE waits (2 -> 0 -> 2 inside one sample), prev 1 differs from prev 0.
- r3 900012-37 (S - N ~0 with one cold line, ~20 cycles) says the console holds it at least at the fuzz run's own phase.

## Part 2 read (7001, 7501-u2, 9001, 1001): S - N 122-134 at every p, both prev - the core's. The mode store's timing holds nothing.

## Both parts at SPU delay 200931E1h too (frozen 2026-12-18 before its runs; rows w / m)

r3's consoles booted with 200931E1h (their SETUP line; the fuzz host leaves it), this test had set 220931E1h: bit 29, DMA timing
select, differs. The core at 200931E1h: S - N 58-75 in every w and m row (a shorter block, still in the read's way).
- If the consoles read the core's here too, the delay register is not what holds 900012-37's block either.
- If w / m read S - N ~0 (or a step in d, k or p) where W / M read ~125, the hold is the normal DMA timing's, and the fuzz case's
  59 is that.

## Round 3 read (four consoles): the w / m rows are the core's at 200931E1h too. The delay register holds nothing.

## Part 3 (frozen 2026-12-18 before its runs): r3 900012-37's own words, flushed as the fuzz host flushes

The case's 19 words in RAM at the fuzz layout, a Timer 2 read before them and one on its own cold line after (reached by a j, as
the wrapper's at 800167A4h). The first core build had the closing read on the ALU ops' line and read ~59 with the DMA: the block
held nothing. The closing read's own line is what the core's block holds (DMA_FILL_HANDBACK). The core now (emu-forecast.txt):
- cold at 200931E1h (c 0): 130-136, its fuzz run's 130; without the CHCR store (c 1) 59-63; no ALU (c 4) 130.
- cold at 220931E1h (C 0): 194-198; C 1 59-63. Warm (2 / 3): 25 / 25.
The console's fuzz run read 59 for this case. If c 0 reads ~59-63 here, the block does not hold a line fill issued this soon after
its start on the consoles: the hold the core gives a fill behind a DMA4 block (dma-handback3, a block already running) does not
apply to the block's first moments, or to a fill that misses after a jump. If c 0 reads ~130, the fuzz run's 59 is something this
replica lacks.

## Part 3 read (four consoles alike): the core's - c 0 131 (core 130-136), C 0 195-200, c 1 / C 1 59-63, warm 25-26.
The replica does not hold the block on the consoles either, so the fuzz run's 59 comes from something it lacked.

## Variants 6 / 7 (frozen 2026-12-18 before their runs): behind the host's 4 KB sound RAM DMA write

The fuzz host runs spuDma(1000h, 1024 words) before each cold run: the DMA, its busy bit, SPUSTAT bit 10, idle(4000), mode 0.
The core: c 6 130, C 6 194 (as 0); 7 59. If c 6 reads ~59 on the consoles, the SPU after a 4 KB write holds a new DMA4 write's
request past idle(4000) (its FIFO still writing out, or a state the next mode change keeps). That is the fuzz case's 59.

## Variants 6 / 7 read (four consoles): c 6 138-144, the core's. The host's 4 KB rewrite holds nothing.
In the fuzz host itself (modelscore try, 900012-37's seed, the DMA op + ALU line + K nops): the console 59 at K 0 (core 130), but
143 / 164 / 182 ... at K 8 / 16 / 24 (core 145 / 163 / 181). The block does run there; only the closing read at K 0 escapes it.
That read is the wrapper's at 800167A4h, a line the wrapper ran before the case: cached.

## Variants 8 / 9 (frozen 2026-12-18 before their runs): the closing read's line cached
The core: c 8 124 / C 8 188 (it still waits), c 9 54. If the consoles read c 8 ~54-60, their block, due while the ALU line's fill
has the bus, starts later than the cached read just behind the fill. The core starts it within a few cycles of the fill's end.

## Variants 8 / 9 read (four consoles alike): c 8 54, C 8 54-59 - the same as without the start (c 9 54). The core: 124 / 188.
The block holds a cold fill of the closing read's line (c 0 131-146) but not the cached read itself. Part 1's start store sits in
cached code and holds a cached read behind 1-4 cold fills, so the difference is in what comes before the start here: it is the last
word of a cold line, and the SPUCNT mode store (c020h) is two fills before it.

## Part 4 (frozen 2026-12-18 before its runs): n cached nops ahead of the closing read; pre 1 = the mode set long before
The core (emu-forecast.txt): S 124 at every n with pre 0, 124 + n with pre 1 (at 200931E1h); N 54 + n / 51 + n.
Candidate shapes:
- (a) A start delay that is fixed in time: S - N 0 up to some n*, then S flat at the block's end. A recent mode store sets n* if
  pre 1 holds at n 0 and pre 0 does not.
- (b) The block waits for a bus gap: S - N > 0 already at n 1.
- (c) The block waits for the I-cache fills to stop (the CPU's fill run), not for time: as (a), but n* does not move with pre.
