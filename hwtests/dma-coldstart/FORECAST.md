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

## Part 7 (frozen 2026-12-19 before its runs; this build runs part 7 alone): how long is a held block?
Main's ask after r3 900013-0: there land_dmaff holds the case's first block across the fill pair, and the held block then runs 13 cycles
shorter than the unheld one (181 -> 168), so the case reads 28 short of the console. Rows: G ch pre shape n pass A end. Shape 0 is the
host's fill pair, 1 one fill, 2 all warm, each into n warm nops and the host's busy poll on D4_CHCR, timed at the first clear read.
Two forecasts, the SCPH-7001 under the runner's start:
- **emu-forecast-p7.txt** (v0.377.504, no hold).
- **emu-forecast-p7-dmaff.txt** (v504 + experiments/land_dmaff.js).

They part only in shape 0:

| shape 0, S | n 0 | 2 | 4 | 8 | 16 |
|---|---|---|---|---|---|
| v504, pre 0 | 129 | 129 | 129 | 129 | 129 |
| land_dmaff, pre 0 | 133 | 133 | 133 | 133 | 133 |
| v504, pre 1 | 133 | 135 | 137 | 141 | 150 |
| land_dmaff, pre 1 | 130 | 130 | 130 | 130 | 130 |

N (no DMA) is 63 / 65 / 67 / 71 / 80 (pre 0) and 60-77 (pre 1) in both; shapes 1 and 2 are the same in both.
- v504's pre 1 S grows with n (S - N 73 throughout): the block runs from its due cycle, and the poll waits its whole length.
- land_dmaff's is flat at 130: the held block ends at a fixed point whatever the poll's lateness.

How to read the console:
- pre 1, S rising with n by about N's own step: the block is not held there (v504).
- Flat: it is held, and its end doesn't move with the poll (land_dmaff).
- Something else: the length itself is the finding. S - N per shape gives it, and shapes 1 / 2 against the cores check the instrument.
- Three runs on the 7001; a row that varies run to run is read only after the spread (CLAUDE.md rule 3).

## Part 8 (frozen 2026-12-19 before its runs; this build runs part 8 alone): which SPU stores before the start lengthen it?
Part 7's fill pair read 135-147 on the 7001 with the case's own SPU stores right before the DMA words, and 129-135 with them long
before. Both models read 133 / 129 flat either way. Here the case keeps part 7 pre 1's layout, and a warm sled ahead of it makes the
stores, then k nops. Variants:
- v 0: none.
- v 1: the address.
- v 2 / 3 / 4: SPUCNT c020h once, twice, four times.
- v 5: c000h then c020h.
- v 6: the case's three (c000h, the address, c020h).
Rows are H ch v k pass  A end. Forecasts: emu-forecast-p8.txt (v0.377.504) and emu-forecast-p8-dmaff.txt (+ land_dmaff).
- **Both cores:** S - N is the same in every variant and at every k: 73 (v504), 69 (land_dmaff; 68-70 at v 0). N grows with the
  sled's own words (74 at v 0 k 0 up to 103 at v 4 k 16).
- **What the console's 135-147 predicts:** S - N above 69 in the variants that hold the term, likely v 5 / v 6 (a transfer-mode
  change right before the start), and falling with k if it is a settling time. If S - N is flat but above 69 everywhere, the term
  isn't the stores. If it varies run to run, it's a draw: read it only over the three runs' spread.

## Part 9 (frozen 2026-12-19 before its runs; this build runs part 9 alone): the step's period
Part 8's S - N was 65 or 70-74, identical over three boots. Here part 8 v 0 k 0's layout starts at a measured distance dT after
SPUSTAT bit 11's turn: 18 coarse idle steps x 12 fine ones (f cached nops), dT 1196-2065, more than one SPU sample (768) and three
refresh periods (256). Rows are J ch d f  A end dT. Forecasts: emu-forecast-p9.txt (v0.377.504), emu-forecast-p9-dmaff.txt (+ land_dmaff).
- **Both cores are flat:** S - N 73 (v504, 171 of 216) / 70 (land_dmaff, 166 of 216), the rest scattered by a few cycles where N's
  own timing moves. Neither has a step tied to dT.
- **On the console,** the stepped rows' dT, folded mod 256 and mod 768, give the period:
  - one window per 256: the DRAM refresh, its width the block's span against the refresh;
  - one per 768: the SPU's sample;
  - neither: another clock (the CD's, the video's) or no clock.

## Part 10 (frozen 2026-12-19 before its runs; this build runs part 10 alone): does the code stream survive a DMA4 block?
r3 900013-0 under land_dmaff: the case's 12-word DMA4 write comes due while its code streams in, its first SPU store is the next line's
first word, land_dmaff fills that line first and the store runs at the block's end; v0.377.504 runs the block, then fetches the line
cold (the store 28 later), and the console's case time reads like v504. Here the case's DMA start, S lines of streaming nops (2, 4, 6),
d nops (0-11) after the CHCR store, and an SPU store at word w (0, 2) of the next line; cold, plus a warm reference.
Rows K ch S w warm d  A. Forecasts: emu-forecast-p10.txt (v0.377.504), emu-forecast-p10-dmaff.txt (+ land_dmaff).
- **The two cores part by 2-8 cycles** on every cold (S, w, d) pair: land_dmaff's S - N is 2 (15 pairs), 4 (14), 6 (21) or 8 (22) under
  v504's. Never the case's 28: that needs the case's own denser lines.
- **What would decide it:**
  - The console reads v504's S - N where they part: the stream does not survive the block; the line after it is cold whichever
    goes first (the r3 term).
  - It reads land_dmaff's: the fill-first stream is the console's, and 900013-0's 28 is elsewhere.
  - A split by d: a narrower window than either core has.

## Part 10's console result (2026-12-19, SCPH-7001 x3, the runs identical row for row)
The stream survives a DMA4 block. Over 72 cold (S, w, d) pairs the console sides with land_dmaff 46, v504 14, ties 12. Within 3 cycles:
land_dmaff 50, v504 15, rfheld (the held-block refresh rule) 38. The console's S - N spreads 0 to +8 over land_dmaff's flat 53/55,
deterministic by d (a phase, never below it). Its N rows run 1 to 5 over both cores (a cold-fetch term with no DMA in it). r3
900013-0's 28 cycles are therefore not "the line after the block comes cold".

## Part 11 (frozen 2026-12-19 before its runs; this build runs part 11 alone): part 10 with a DMA2 block (main's ask)
The same code with a 12-word GP0 block (zero words: GPU nops) on DMA2, beside the DMA4 one; S 2 and 4, d 0-11, w 0 and 2, two passes.
Rows K ch S w warm d  A, with ch N / S (DMA4) / G (DMA2). Both cores: G - N = 16 on 47 of 48 pairs (21 once); neither holds a DMA2
block for a fill or breaks the stream for one (emu-forecast-p11.txt v504, -p11-dmaff.txt land_dmaff).
- **What would decide it:**
  - G - N near 16: DMA2 also leaves the stream alone.
  - Near 16 + a cold fill (~20): the stream breaks for a DMA2 block (a CPU fetch rule wider than the SPU, main's question for
    clock-map's DMA tail and zero-reach's line-end cold leaves).
  - A d-dependent spread like part 10's S rows: the same phase term on any DMA.

## Part 12 (frozen 2026-12-19 before its runs; this build runs part 12 alone): a run of SPU stores after the block
r3 900013-0 issues SPU stores in a row right after its 12-word DMA4 block (D96, D90 x3, D58); part 10 issued one. The candidate: a
second and later store waits while the SPU still writes the block's words to sound RAM. Its shape: the cost grows with the stores'
count, behind a DMA4 write only. Here: part 10's layout at S 4, d 0-10 (step 2), w 0 / 2, with n SPU stores in a row (n 1, 2, 3, 4, 6;
1F801D96h, then 1F801D90h). Rows L ch n w d  A. Both cores: S - N flat in n (53-61, no growth): emu-forecast-p12.txt (v504),
-p12-dmaff.txt (land_dmaff).
- **What would decide it:**
  - The console's S - N grows with n: the stores wait behind the block's sound-RAM writes, which is the r3 term.
  - Flat in n: the 28 is somewhere else again.

## Part 13 (frozen 2026-12-19 before its runs; this build runs part 13 alone): the read behind a store in a cold line
zero-reach on part 10's N rows (no DMA in them): console minus core is +5 when the SPU store is a cold line's first word and +1 at
word 2, flat over d. mwl3 (2026-12-08) timed a store alone in nops (SPU: 0 at every word but +1 at word 1); part 10's store has the
closing T2 read right behind it. Here: four streaming nop lines, then a line whose word w (0-3) is the store, g nops (0-3), and the
T2 read (lhu, 1F801120h). Store: S (SPU, sh zero 1F801D96h), R (RAM, sh zero via s0), N (none: a nop). Rows M tgt w g  A, three
passes, no DMA. Forecast emu-forecast-p13.txt (v0.377.511 src):
```
      g=0 1  2  3                    g=0 1  2  3                    g=0 1  2  3
N w0: 64 72 72 72              R w0: 67 77 77 77              S w0: 64 72 72 72
N w1: 72 72 72 73              R w1: 77 77 77 78              S w1: 73 73 73 74
N w2: 72 72 73 81              R w2: 72 72 76 86              S w2: 75 72 73 81
N w3: 72 73 81 81              R w3: 72 76 86 86              S w3: 72 73 81 81
```
- **What would decide it:**
  - The console's S minus N: +4 at (w0, g0) and near 0 elsewhere means the read right behind an SPU store taken at a line's first word
    waits (zero-reach's term: an on-die read behind the store, by place).
  - +4 at w0 for every g: the store itself costs 4 at word 0 (a fill not done).
  - The R and N rows place the read's own cost in the stream.

## Parts 11-13: the console's answers (2026-12-19, SCPH-7001; every run pair identical row for row)
- **Part 11, DMA2 (x2):**
  - No cold fill after the block, so the code stream survives a DMA2 block too.
  - G - N = 11 (4 pairs), 15 (10), 16 (8), 19 (6), 20 (8), 21 (8), 25 (4); mean 18.0, fixed for each d. Both cores: a flat 16.
  - A phase spread on both sides of the cores' 16, which neither core has; part 10's S rows show the same (0 to +8).
- **Part 12, a run of SPU stores (x2):** S - N is 53-61 at n = 1, 2, 3, 4 and 6, flat in n as both cores have it. The stores do not
  wait behind the block's sound-RAM writes, so r3 900013-0's 28 is not this either.
- **Part 13, the read behind a store (x2, three passes each):**
  - The no-store rows read differently for the SAME code: N w0 g1 and N w1 g0 are word for word alike (nops, the read at word 2), and
    the console reads them 76 and 72, in every pass and on both boots; the core gives 72 for both. Every w0 trial with g >= 1 reads
    +4 over the same code at another w.
  - In r2 the S w0 / w1 rows change between passes (65 against 69, 76 against 72, 73 against 77).
  - So part 10's +4 at a line's first word is a draw that sets per trial (fixed by the trial sequence, in 4-cycle steps), not a rule
    of where the store sits.
  - Read moved onto the next cold line: console 86 / 85, the core 81. A read at a new line's second word or later costs ~5 more
    than the core has, store or no store; R rows run +4 to +16 over the core.

## Part 14 (frozen 2026-12-19 before its runs; this build runs part 14 alone): an SPU read after the DMA4 start
r3 900013-0 (exe offset 9824h, run at 80100810h) starts its 12-word DMA4 write at 858, then reads an SPU register (lhu s7, D9Ch(s1)
at 868) just before the D96h store. Part 10 had no SPU read, and parts 10-13 rejected the stream, a store run and the store's
place. The candidate: an SPU register read waits while the SPU still takes the block (its FIFO into sound RAM after the DMA's
burst). Its shape: a cost by where the read falls against the block, on SPU reads only (D9Ch, SPUSTAT), none with no DMA (ch N),
none on timer 1 or RAM reads. Here: CHCR (ch S) or a nop (ch N), S streaming lines (0, 4), d nops (0-60, step 4), ONE read, then the T2
read. Rows P read ch S d  A; read D (SPU D9Ch), S (SPUSTAT DAEh), T (timer 1 count), M (RAM lw). Both cores: S - N flat at the block's
length for every read and d (v504 56-62, land_dmaff 51-60); emu-forecast-p14.txt, -p14-dmaff.txt.
- **What would decide it:**
  - D and S rows above T and M at some d (a window after the start): the SPU read waits for the SPU side of the block, which is the r3 term.
  - All four alike: not this.

## Part 14: the console's answer (2026-12-19, SCPH-7001 x2, two passes each, identical but one cell)
An SPU register read (D9Ch) or SPUSTAT after the DMA4 start reads the same as a Timer 1 or RAM read at every d (S - N 53-62, the
usual phase spread, the four kinds alike row for row). There is no SPU-read wait behind the block, so r3 900013-0's 28 is not this either.
