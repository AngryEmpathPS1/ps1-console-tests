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

## Part 4 read (four consoles alike): pre 0 - n 0 escapes (S 54 = N), n >= 1 waits to d 133-141 / D 197; pre 1 - S flat (d 124,
D 188-193) at every n. The core: pre 0 flat 124 (n 0 too), pre 1 124 + n. Traced (scratch/spufz/itrace5.js), the core at pre 1
gives the block the bus when the ALU line's fill ends, and the delay-slot line's fill waits 85 cycles behind it. The console's flat
S says that fill went first: the block began only when the fills stopped, before the cached read.

## Part 5 (frozen 2026-12-18 before its runs; this build runs part 5 alone, emu-forecast-p5.txt): fills back to back or with a gap
The core at pre 1: S grows with n at every m (124 / 128 / 140 at n 0 / 4 / 16), m -1 included.
- Fill run (the console keeps the bus across back-to-back fills): at pre 1, S is flat in n at m -1, and grows with n from some m
  (the gap of m + 2 cached instructions that lets the block in).
- Fixed start delay (the block can't start until store + T): S is flat in n wherever C2's fill ends before T, whatever m is.

## Part 5 read (four consoles; the 3335 the cleanest): pre 1 - m -1 flat (124 / 124 / 124), m 0 nearly flat (126 / 126 / 131), m >= 1
the core's 124 + n shape (125 / 129 / 141). Pre 0 - m -1: n 0 escapes (54), n 4 / 16 flat 133; m 0-3 flat 131-134; m >= 4 grows
(131 / 135 / 147). The core: pre 0 m -1 / m 0 flat 120 / 122, m >= 1 grows; pre 1 grows at every m. So a fill asked within ~2 cycles
of the last one goes ahead of a block already due (pre 1), as cd-dma3fill found for DMA3 (STATUS "cd-dma3fill on the SCPH-7001").
And the pre 0 block (behind the three SPU stores) comes due later in absolute time.

## Part 6 (frozen 2026-12-18 before its runs; this build runs part 6 alone, emu-forecast-p6.txt): the due time with no fill in the way
All warm; a sled of n nops, then the read. The core: pre 0 S = N up to n 2, flat 114-118 from n 4; pre 1 S = N at n 0 only, flat
108-111 from n 2. Where the console's step falls says how late the pre 0 block is due behind its SPU stores.

## Part 6 read (four consoles): all warm, the console's step falls where the core's does (pre 0 between n 2 and 4, pre 1 at n 0 to
2). The due time is right; the cold rows' differences are the order of fills against the block.

## Round 10: the committed build (PARTS 3Fh, all six parts in one exe), four consoles (console-logs/2026-12-18-SCPH-*-dmacoldstart)
A core run scores only against logs from the same exe: with the layout of this build part 6's warm rows sit ~15 cycles from round 9's
(F 0/84 against round 9's logs, 77/84 against this round's). Scored with experiments/spuwgap/dcscore.js (the console median of four
consoles x passes, within 3 cycles), next feec0a1822: 317/492 rows. The 9001 (port 3335) reads 5-8 cycles under the other three in
most cold S rows; the 7001, 7501-u2 and 1001 agree. Candidates (knob cores, STATUS "DMA4's first block and the fills after its
start"): experiments/_mkdmaff.js (a due block waits through back-to-back fills, loads / stores let it in) 330/492;
experiments/_mkdmaff2.js SPUFFC (the CHCR store's block comes due after the run-into fill) 321/492, C / c rows 16.3 / 10.1 -> 2.3 /
2.5 mean cycles off, the pre 0 n 0 escape (900012-37's case) matched.
