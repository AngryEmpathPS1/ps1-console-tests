# spu-oddstart: forecast (frozen 2026-12-18 before any console run; spu-fuzz)

THE CORE (next, stack fe78ebddea; emu-forecast.txt): an odd start plays exactly as the even one below it (start & ~1), every F0 / B9 /
pitch: ENDX rises at sample 26 where block 0 ends (F0 01h / 03h / 45h) and at 82 where block 2's end + mute comes (F0 00h); ENVX
7FFFh by sample 12 and 0000h after an end + mute; the ring from index 9.

THE CONSOLES, from experiments/spuwgap/endxkon2.js on the 7001 (r3 900014-8's voice 18: start 291h, pitch 392h, its aligned header
45h, the bytes at the odd half A9h 78h): keyed from the odd start the voice never sounded (ENVX 0 through 16 samples) and ENDX rose
~6 samples after the KON; from 290h / 292h it played as the core. So the forecast for the four consoles:
  - EVEN starts (200h): as the core, row for row (ENDX samples within one, the ring alike).
  - ODD starts (201h): NOT as the core in at least the rows with F0 45h (the case's header) - ENDX within ~8 samples and ENVX 0.
    Which of the other F0 / B9 rows end early, and whether the early end scales with the pitch (the 0400h / 0392h rows), is what
    the test is for: no prediction is made for them.

## Round 2: which byte gives an odd start its shift and filter (frozen 2026-12-18 before its runs)

Round 1 on the 7001, 7501-u2, 9001 and 1001 (all alike, row for row): an odd start plays the block's LAST 12 samples (bytes 10-15),
skipping bytes 8-9 as a header slot; its flags are block 0's own (F0 decides, B9 never does); with F0's end bit ENDX rises at
sample 6 at every pitch and an end + mute silences it before its first output; even starts play as the core but ENDX rises 4
samples earlier at 1000h (22 / 78 against 26 / 82) and ~20+ earlier at 392h (78 against over 96). The test now prints H0 / B8 too
(rows as before with 00h 00h) and eight rows more: header shift 4 or filter 1 in block 0's own header (H0) or in byte 8 (B8).
Forecast: the 26 old rows exactly as round 1. The new rows: even starts as the core (emu-forecast.txt). Odd starts: if the
flags' byte is read, its neighbour is (one halfword): the H0 rows' last 12 samples scaled / filtered, the B8 rows not.

## Round 3: an odd start at a low pitch, with loop start and PMON (frozen 2026-12-18 before its runs)

Why: experiments/land_spuoddstart.js (30 of the test's 34 cases) makes r3's 900013-27 worse in its verbose run. Voice 15, keyed from
341h (its block's header flags 27h: end + repeat + loop start), pitch 208h, PMON on it: the lander's ENDX rises a sample after the
restart, and the warm run's ENDX read, about 30 samples after the cold run's KON, reads bit 15 set. The console reads it clear, and
no key-on class gives the lander the console's 0020h (the core's class: 8020h; the other: 0000h). Seven rows more, each forecast
two ways (emu-forecast.txt is the lander's; the base core's in brackets):
- 201 0208 27; 201 0208 27 pm: ENDX at 6 (base: none within 96). If the console reads none here, then at a low pitch the odd
  start's end is NOT read at once; if it reads none only with pm, PMON is what holds it.
- 200 0208 27 pm: none within 96, both cores (an even start's end at 208h is ~200 samples on).
- 201 0208 03: as 201 0208 27 (is the loop-start bit what matters?).
- 201 1000 27 / 07 / 03 pm: ENDX at 6 (base 25), as round 1's 01 / 03 / 45 rows.
The 34 old rows as round 2.

## Round 4 (frozen 2026-12-18 before it ran): byte 8 as the first played halfword's header
Round 3 left 4 rows open: an odd start with shift 4 / filter 1 in H0 or B8 differs from land_spuoddstart in the first two or three
samples. The knob core experiments/_mkoddhdr.js (PSX_CB_ODDHDR) reads them all on every console (41/41; the 7501-u2 40, its key-on
class row) when bytes 10-11, the first halfword played, decode with BYTE 8's shift / filter and 12-15 with block 0's (ODDHDR 1), and
equally when the dropped bytes 8-9 decode with byte 8's too (ODDHDR 2). Decoding 10-15 all with byte 8's (3) reads 37, as the lander
(0). Fifteen rows more (B9 70h gives bytes 8-9 data; flags 70h set nothing): filters 2-4 and shift 12 in byte 8, and two rows that
split 1 from 2 (H0 00h B8 14h: 27 30 against 1c 2c; H0 0Ch B8 14h: 03 01 against 15 07). The forecasts: emu-forecast-r4-oddhdr0/1/2.txt
(at the console's key-on class, PSX_VC_ENVPHASE=807). FORECAST: ODDHDR 1 or 2 on every row; which one, the two split rows say.

## Round 4 read (four consoles, console-logs/2026-12-18-*-spuoddstart-r4; every console alike)
ODDHDR 1 and 2 read 54 of 56 (the 7501-u2 53: its key-on class row), the lander 39: byte 8 gives bytes 10-11 their shift and
filter, filters 2-4 and shift 12 included. Neither reads the two split rows: H0 00h B8 14h console 0b 26 (1: 27 30, 2: 1c 2c); H0 0Ch
B8 14h console 16 07 (1: 03 01, 2: 15 07). ODDHDR 6 (bytes 10-11 predicted from the key-on's carried pair, SPU_KON_CARRY, not from
bytes 8-9) reads H0 0Ch B8 14h exactly, 55 of 56; 7 and 8 (bytes 8-9 with block 0's header; or taking no decoder slot) read the same:
bytes 8-9 reach no sample measured. The one row left, H0 00h B8 14h (6: 1e 2d), follows round 3's last row, a voice looping block 0
from an odd start until its key-off: what it carries depends on where that loop stood at the next key-on.

## Round 5 (frozen 2026-12-18 before it ran): the split rows behind a row that ends at an end + mute
Each split row again, behind 200h F0 01h (block 0 to its end) or 200h F0 00h (blocks 0-2): the carried pair is then the same every run,
and differs between the two. Forecasts emu-forecast-r5-oddhdr0/1/2/6.txt. FORECAST: ODDHDR 6 on every row (the first samples of the
odd rows: 1e 2d, 14 29, 1b 09, 32 34, 32 34, f7 1f, fe 21, 1b 2c); 1 and 2 differ from it on 6 and 5 of the round's 32 lines.

## Round 5 read (four consoles alike, console-logs/2026-12-18-*-spuoddstart-r5)
Behind blocks 0-2 (F0 00h) every split row reads as ODDHDR 6 forecast (0014 14 29, 0010 32 34, 0034 fe 21, 0024 1b 2c). Behind block 0
alone (F0 01h) 0010 does, but 0014, 0c14 and 0034 do not (consoles 14 29, 03 01, fe 21; forecast 1e 2d, 1b 09, f7 1f). The core enters
them carrying 5000h, against 3000h behind blocks 0-2, and the consoles read 0014 and 0034 as the 3000h rows. What a voice ended in
block 0 leaves for the next key-on's carry is the open question (SPU_KON_CARRY), not the odd start's rule.
