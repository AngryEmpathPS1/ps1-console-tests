# Sound Processing Unit (SPU)

What the sound chip does on real consoles: the sample decoder, interpolation, envelopes, sweeps, noise, pitch modulation, Key On and Key Off, capture buffers, IRQ9, reverb, CD input, transfers and register timing. Everything here was measured on consoles with test programs. Most sound was read as numbers from the capture buffers and the reverb's work area, so "bit for bit" means every bit of every sample compared.

Each finding names its tests (`hwtests/<name>`) and its logs (`consoles/<model>/<session>/<name>-...txt`). Findings 1 to 43 keep the numbers they had on 2026-11-19. Findings 44 to 74 are new. A line that starts with "Corrected" or "Extended" says what changed against the old page. A line "Left out" names the public logs of the same test that a finding does not use, and why.

`spu.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `check.js` opens the logs again and checks every number. For each finding, `by_console` says which consoles were measured, with how many units and logs, and whether they agree.

**How it was checked.** A second AI worked the findings out again from the logs, with programs of its own. After that every finding was worked out once more by at least one reader who had never seen the chapter, from the logs and the source of its test:

| Reader | Findings | With a real fault |
|---|---|---|
| third | 15 by lot | 4 (32, 43, 53, 73) |
| fourth | 15 by lot | 6 (8, 24, 37, 51, 56, 61) |
| fifth | 22 of the 44 that no lot had drawn | 10 (4, 6, 9, 10, 12, 14, 25, 29, 33, 34) |
| sixth | the other 22 | 8 (39, 46, 59, 67, 68, 69, 70, 72) |

Nearly all the arithmetic held. The faults were in what a number was said to measure, in how far a sentence reached, and in rows left out without a word. All of them are corrected. After each of the two draws every finding was read again for the same kinds of fault, and that changed 11, 13, 18 to 22, 28, 35, 44, 52, 57, 59, 63 and 64, too. **The sixth reader then checked the corrections, its own, the fifth's and those of the two draws.** It worked them out again from the logs, but for 4, 6, 8, 22, 29, 32, 51 and 57, which it only read, and 20, which its report does not name. It asked for six more changes (in 59, 60, 68, 69, rules 12 and 15, and one point under Open). They are in. The part of finding 11 on the read bits came later that day.

**A seventh reader, who had never seen the chapter, then took what nobody else had worked out since:** those nine findings, the six changes, and finding 11 with rule 14. It found one real fault: five logs of finding 68's test had been published that evening, and two numbers there no longer covered them. All the rest held. It also asked for a word more in 11's plain line and in 59. That is in, and nobody else has read these last changes.

## What an emulator should do

1. **Decoder:** shift each filter product by 5, add, shift by 1. No +32. Shifts 13 to 15 give -128 or 0. (44)
2. **Interpolation:** shift each of the four products by 14, add, shift by 1. (45)
3. **Envelope clock:** one free sample counter for all voices, a step in the middle of each period. A new phase does not restart it. (47)
4. **Envelope borders:** from 6000h on an exponential attack's shift is 2 larger (30 and 31 wrap to 16 and 17), Decay ends below (S+1) x 800h, and a level below 0 sounds for one sample. (48)
5. **One-shot end:** the sample whose oldest interpolated sample reaches sample 16 of the end block is the last one. A noise voice goes on. (52, 51)
6. **Key On:** every second sample, five silent samples on a sounding voice, and the decoder keeps two old samples. A repeat address written 5 samples after the Key On or later stays, whatever loop-start flag comes. (23, 60, 53, 43)
7. **Pitch modulation:** the modulator's sample of the same moment, bit 0 cleared, step limited to 3FFFh. (49)
8. **Noise:** the envelopes' counter gives a grid of ticks, of which 4 to 7 in 8 move the register. (50)
9. **Reverb:** one side a sample, each product cut at 14 bits, sums halved and limited once. (64, 66)
10. **Reverb runs on** when it is disabled: it reads, moves and raises IRQ9. Only its writes stop. (37, 62)
11. **IRQ on a voice:** in every sample compare the address with the block's header and with the halfword the voice reads now, not with the whole block. Silent voices count. (56, 20, 21)
12. **IRQ on a capture ring:** at the write only, once in 512 samples, not while Rep8 is held (Rep2 and Rep4 were not looked at while held), and only with no fraction of a step left over. The type sets the ring's speed. (59, 73, 57)
13. **Manual writes go through a FIFO of 32 halfwords.** They land when SPUCNT starts them, not at the store. (1, 2)
14. **SPUSTAT is copied once a sample:** mode bits, IRQ flag, busy and the ring's half. After a switch to DMA read, bits 8 and 7 come up at the first copy once 32 halfwords are in the FIFO, or about 1,150 cycles after the write. (12, 55, 11)
15. **DMA takes time.** A write's first 16 words go into the empty FIFO at 4 cycles a word. Each later block of 16 takes about 1,110 cycles. (Both at 200931E1h; at 220931E1h it is 8 and about 1,153.) The last halfwords land up to about 2,000 cycles after CHCR says done. (69, 10, 8, 41)


## Contents

- **What an emulator should do**
- **Conventions**
- **How a voice makes a sample**
  - 44: The ADPCM decoder, bit for bit: two products, each cut to a whole number
  - 45: The 4-point interpolation cuts each product at 14 bits, then halves the sum
  - 46: A whole voice fits bit for bit, over 1,024 random voices a console
  - 47: The envelope runs on one free counter for all voices, and steps in the middle of its period
  - 48: The envelope's borders
  - 29: Envelope rates in samples, from the Key On write
  - 42: An exponential volume sweep downwards from a negative level: the Phase bit decides
  - 16: A fixed voice volume reaches the current-level register two samples later at the latest, and that register reads twice the volume
  - 17: A write to a current-level register or to ENVX is the level the hardware goes on from
  - 49: Pitch modulation: the rounding, and which of the modulator's samples counts
  - 50: The noise generator ticks unevenly: the step bits add ticks, they do not shorten a timer
  - 51: A voice in noise mode still plays its blocks, but the end flag does not stop it
  - 52: A one-shot sound ends in the middle of its last block
  - 70: An odd start address plays part of a block, with the wrong header
- **Key On, Key Off and the two-sample grid**
  - 23: A Key On is taken on a two-sample grid, and the grid sits one of two ways
  - 61: Both classes turn up on nearly every console
  - 24: Holding 1F801DACh at another transfer type changes the class
  - 26: From the Key On write to the first sound
  - 53: Key On on a sounding voice: five silent samples, and the old decoder history lives on
  - 60: Key On and Key Off are read at the end of the sample, and stores that wait in line push them back
  - 30: Key Off acts within a few samples
  - 28: Key On does not copy the start address into the repeat address
  - 43: Up to 4 samples after Key On a loop-start flag that comes later overwrites a written repeat address; from 5 on the address stays
  - 15: Clearing SPUCNT bit 15 turns voices off and swallows a Key On
  - 25: The SPU's sample clock and the DRAM refresh keep their distance through a power-on, and get a new one at the next
- **Capture buffers and transfer types**
  - 31: A voice's capture ring holds the sound after the envelope and before the volume
  - 57: The transfer type sets the speed of the capture ring
  - 58: SCPH-1000 and 1001: with bits 2-3 = 0 the captures go on, but land elsewhere
  - 59: The capture ring raises IRQ9 only when its position has no fraction left over
  - 33: On some units a write to 1F801DBCh stopped all voices, on some days
  - 32: What the unnamed registers hold
  - 71: Some registers as a program finds them
- **The SPU interrupt**
  - 54: Each voice has its own 24 cycles of the sample, and its IRQ and ENVX follow the voice numbers
  - 55: SPUSTAT shows the IRQ flag up to a sample after the interrupt, and hides an acknowledge as long
  - 13: SPUCNT bit 6 does not clear itself when IRQ9 fires, and SPUSTAT bit 6 outlives the acknowledge
  - 18: IRQ9 by its cause
  - 19: An IRQ on a block's start comes 6 source samples before the block is heard
  - 20: A voice reads 8 samples ahead, one halfword at a time
  - 21: A keyed-off, silent voice still reads sound RAM and raises IRQ9
  - 56: An IRQ address fires for as long as the voice reads there: a header for the whole block, a data halfword for four samples
  - 22: A mid-block address, armed again after each hit, gives two hits and then none
  - 27: The first IRQ on a voice's start block follows the grid, not the write
  - 72: The IRQ of a transfer address shows after a few CPU cycles at best, after about 250 at worst
  - 73: The capture ring's IRQ is one short look a sample
- **Reverb**
  - 64: The reverb's arithmetic, bit for bit
  - 74: The reverb's rounding, one rule changed at a time
  - 66: vIIR = -8000h and vIIR = 7FFFh, exactly
  - 34: Left and right run on alternate samples, and the input filter shows it
  - 35: The same reverb gives one of two work areas, by the boot's class
  - 62: The reverb's four writes of a sample have their places, and each reads the enable bit for itself
  - 36: The reverb enable is taken late in the sample
  - 37: The reverb's address runs and raises IRQ9 whatever SPUCNT bit 7 says
  - 63: A reverb offset larger than the work area reaches low sound RAM
- **CD audio in the SPU**
  - 65: The CD input: ring first, then the volume, then the reverb
  - 40: The ring comes before the CD input volume, and the drive's own volume scales what is in it
  - 38: An XA sector with one loud sample rings, in a shape set by the sample's place in a group of six
  - 39: How long XA plays, and what ADPBUSY shows
- **Writing sound RAM by hand**
  - 1: The FIFO holds 32 halfwords
  - 2: Halfwords written while manual write is already on wait for the next start
  - 3: A second batch written while the first drains is taken in part
  - 5: SPUSTAT bit 10 (busy) is seen only at SPUSTAT's own refresh
  - 67: A DMA read started over a full FIFO
  - 4: The same with the older tests
- **Transfer types (1F801DACh)**
  - 6: Types other than Normal write fewer halfwords, and two groups of consoles pick different ones
  - 7: SCPH-1000 and 1001: types 0 and 1 write four halfwords apart
- **DMA4**
  - 8: A DMA write's last halfwords are still on their way when DMA4 is done
  - 41: After a DMA write SPUSTAT bits 7 and 9 fall, then rise once. Polling bit 7 alone fails on a short block
  - 11: SPUSTAT bit 9 is the DMA-write request, bit 8 the DMA-read request
  - 9: With 1F801014h bits 24-27 = 0 a DMA read of sound RAM is unstable
  - 68: DMA reads by block size and by 1F801014h
  - 69: How long DMA4 takes for a block
  - 10: DMA4 rates seen from a polling CPU
- **Reading and writing the registers**
  - 12: SPUSTAT is refreshed once a sample
  - 14: After an SPU register read the next one waits 21 cycles, and 19 instructions run for free meanwhile
- **Where a register write takes effect**
- **Open**
- **Against other emulators**
- **What cost us the most time**

## Conventions

- One SPU sample is 768 CPU cycles (44,100 Hz). Cycles are CPU cycles read with Timer 2.
- "The edge" is the moment a program that polls SPUSTAT sees bit 11 change. It does so every 256 samples (196,608 cycles). Tests that need a fixed place wait for the edge and add a delay D. Findings 60 and 62 and the table "Where a register write takes effect" count from a Timer 2 read done just before the SPUSTAT read that shows the turn. A test that reads Timer 2 after it has numbers about 21 smaller. The other findings give D or times as their test counts them.
- Test names: a name that ends in eight hexadecimal digits is one build of a test. Its source is in the folder without them (spu-oddstart-r4-96a43775 is hwtests/spu-oddstart). runner-lock is not a test: it is the `lock.json` that hwtests/runner leaves beside each session's logs.
- Consoles: SCPH-1000, 1001 (two units), 5000, 5501 (three units), 7001, 7501 (two units), 7502, 9001 (two units) and 101. "#2" and "#3" are further units of a model. "Sure" gives the number of units and logs. An evidence line lists logs as `model ×count`.
- State, not trait: the class of finding 23, the place of finding 25, the ring of finding 59, the counter of findings 47 and 50 and the noise register differ from boot to boot on one console. A program can meet any of them on any console.
- In formulas `>>` is an arithmetic shift (toward minus infinity), and `*` is a full product.
- Most tests ran with 1F801DACh = 0004h and 1F801014h = 200931E1h.
- psx-spx here is nocash's text (no$psx 2.3). "Its dev text" is the community's newer chapter.

## How a voice makes a sample

### 44. The ADPCM decoder, bit for bit: two products, each cut to a whole number

**The filter's two products are shifted right by 5 one by one, added, and the sum shifted right by 1. There is no rounding term of 32. Shifts 13 to 15 give -128 or 0 before the filter. Filter numbers from 5 up predict nothing.** All 16,800 samples of 16,800 fit, and so does every voice of finding 46.

```
x  = the 4-bit sample in bits 15-12 of a signed 16-bit word
t  = x >> shift                      (shift 0-12)
t  = x < 0 ? -128 : 0                (shift 13, 14, 15)
s  = clamp16( t + ( ( ((p1*a) >> 5) + ((p2*b) >> 5) ) >> 1 ) )
p2 = p1 ; p1 = s                     (p1 the last sample, p2 the one before)

filter   a     b        header byte 0: bits 0-3 shift, bits 4-7 filter (all four bits count)
  0      0     0        >> is an arithmetic shift (toward minus infinity)
  1     60     0        clamp16 limits to -32768 ... 32767; the limited value goes into p1
  2    115   -52
  3     98   -55
  4    122   -60
  5-15   0     0        (5, 6, 7 and 12 were tried)
```

The samples of spu-adpcm are 600 different ones, read on 28 logs. In finding 46 all 1,024 voices fit, the same ones on each of 20 logs. With one line changed, 1,024 of one SCPH-7001 log become: `(p1*a + p2*b + 32) >> 6` 428, `(p1*a + p2*b) >> 6` 495, `((p1*a) >> 6) + ((p2*b) >> 6)` 475. The random voices hold no shift above 12. Those rows come from spu-adpcm: 2,128 of 2,128 samples fit. The rows with a filter above 4 fit too: 3,136 of 3,136.
Sure: 10 units, 48 logs.
Noticed by: anything that compares samples. The error is a few units and grows in filters 2 to 4, whose old samples feed back.
psx-spx: gives one sum, plus 32, divided by 64, and says of the reserved shifts that they act as 9. They do not: shift 9 gives -64 to 56.
Evidence: spu-adpcm (1001 ×6, 7001 ×8, 7501 #2 ×8, 9001 ×6); fuzz-spu (1000 ×1, 1001 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-spu 5501 ×1 (16 of the same programs with their samples printed; all 32 voices are those of the full logs); fuzz-spu 5501 ×4 (an earlier build of the test. It did not clear the voices' old samples first (finding 53), so its results depend on what ran before: the two full logs of one console differ in 60 of 512 programs. The later build's two logs of that console are alike).

### 45. The 4-point interpolation cuts each product at 14 bits, then halves the sum

**Each of the four products is shifted right by 14, the four are added, and the sum is shifted right by 1.** The table is psx-spx's, all 512 entries as printed.

```
i   = (position >> 4) & FFh          position: 12 fraction bits
out = (   ((g[0FFh - i] * oldest) >> 14)
        + ((g[1FFh - i] * older ) >> 14)
        + ((g[100h + i] * old   ) >> 14)
        + ((g[      i ] * new   ) >> 14) ) >> 1
voice = (out * ENVX) >> 15
```

The position starts with the block's first sample as `oldest`. It stands still until two samples before the first envelope sample (finding 47). From then on the step is added once a sample (finding 53 has the time from the Key On). With `>> 15` on each product 501 of 1,024 voices fit, with the exact sum and one `>> 15` 507, with the rule above all 1,024, in 20 logs.
Sure: 8 units, 20 logs.
Noticed by: anything that compares samples. The result of the wrong rules is off by one or two.
psx-spx: shifts each product by 15 and adds.
Evidence: fuzz-spu (1000 ×1, 1001 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-spu 5501 ×5 (as in finding 44).

### 46. A whole voice fits bit for bit, over 1,024 random voices a console

**Findings 44, 45, 47 to 49 and 52 together give every sample of 1,024 random voices, the same ones on all 20 logs of 8 consoles.** The test builds 512 random programs from a seed. In each, voices 1 and 3 play random blocks (all filters, shifts to 12, loop flags as they fall) with a random pitch, envelope and pitch modulation. It prints a hash of 400 samples that the voice writes into its capture ring, from the first one that is not 0 (fewer when the 512 it reads end before). A hash fits only when every sample does. A second test prints the rings of 46 of these programs whole: 94,208 of 94,208 samples are equal on two consoles, 92 rings each, 65 of them with sound.

The order inside a sample, for a voice that was keyed on:

```
position = 0, from two samples before the first envelope sample on:
  1. the envelope's step, if one is due (from the first envelope sample on)
  2. sample = interpolation at the position now, times the level
  3. position = position + step (finding 49)
a block with the loop-start flag puts its address into the repeat address when it is read;
after a block with the end flag the voice goes on at the repeat address
```

One rule changed at a time, voices that still fit on the SCPH-7001:

| Rule changed | Voices of 1,024 |
|---|---|
| none | 1,024 |
| interpolation: each product `>> 15` (psx-spx) | 501 |
| interpolation: exact sum `>> 15` | 507 |
| filter: `+ 32`, one `>> 6` (psx-spx) | 428 |
| filter: one `>> 6` | 495 |
| filter: each product `>> 6` | 475 |
| exponential attack slows above 6000h, not from 6000h on (psx-spx) | 984 |
| decay also ends at exactly (S+1) x 800h | 1,022 |
| a falling level stops at 0, no sample below it (psx-spx) | 1,016 |
| step limit 4000h, not 3FFFh (psx-spx) | 1,023 |
| pitch modulation reads the modulator with its bit 0 | 986 |
| pitch modulation reads the modulator one sample earlier | 970 |
| the voice ends one source sample later | 852 |
| the voice ends one source sample earlier | 837 |
| the voice ends when its newest sample leaves the end block | 755 |
| attack rate 79h from 6000h: one step in 32,768 samples (psx-spx) | 1,023 |

Of the voices 344 - 371 are silent in the samples read, 176 use pitch modulation and 468 are ended by an end block.
Sure: 9 units, 22 logs. The last row rests on one voice of the 1,024, on every log.
Noticed by: sound recorded from the capture buffers, or from the speaker output at high volume.
Evidence: fuzz-spu (1000 ×1, 1001 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6); fuzz-spu-ring (7001 ×1, 9001 ×1).
Left out: fuzz-spu 5501 ×5 (as in finding 44).

### 47. The envelope runs on one free counter for all voices, and steps in the middle of its period

**The envelopes share one sample counter N that never stops. An envelope with period P steps in the samples where `N mod P = P/2`. A new phase does not restart it.** So the first step of a slow phase can fall anywhere from 1 to P samples after the phase starts. After a Key On a step may fall from the first sample of the Attack on (finding 53 has its place). Findings 45 and 46 call that sample "the first envelope sample", whether a step falls in it or not.

```
shift = rate >> 2 , s = rate & 3
P     = 2 ^ max(0, shift - 11)            in samples, at most 32,768 (psx-spx's limit; it matters from rate 6Ch on, and no log shows a step there)
step  = (7 - s) << max(0, 11 - shift)     increase
step  = (-8 + s) << max(0, 11 - shift)    decrease
a step is due when (N & (P-1)) == P/2 , and in every sample when P = 1

exponential increase, level >= 6000h before the step:
   shift = shift + 2 ; if shift > 31 then shift = shift - 16      then P and step from it
exponential decrease:  step = (step * level) >> 15     (toward minus infinity, so never 0)
rate 7Fh never steps (in Release: shift 1Fh)
```

6,496 of 6,496 rows fit with one start value of N a log: the same 464 rows on 14 logs. Logs of different boots need different start values. N is counted here against the capture ring, so a hold of another transfer type (finding 57) shifts it. The noise runs on the same counter (finding 50). The sharing was read on voices 1 and 3, both with one N in each log of finding 46.
Sure: 8 units, 14 logs. Every voice of finding 46 rests on it too.
Noticed by: a program that waits for an ENVX value after a slow attack; two voices keyed at different times fade in step, not each on its own clock.
psx-spx: gives a counter that adds up to 8000h for each envelope and does not say where it starts or that it is shared. Its steps, periods and the change at 6000h agree, but for rates 78h to 7Eh (finding 48).
Evidence: spu-envring (1000 ×1, 1001 ×1, 5501 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1).

### 48. The envelope's borders

**Attack ends at 7FFFh, and Decay always takes at least one step. Decay ends after a step that leaves the level below (S+1) x 800h: a level of exactly (S+1) x 800h takes one more step. An exponential increase changes its rate at 6000h itself: from there on the shift is 2 larger. For rates 78h to 7Eh that makes 32 or 33, which acts like 16 or 17, so these are not slower but much faster. A step that takes the level from above 0 to below 0 is used once as it is, negative, for one sample. Then the level is 0 and stays there.**

An exponential increase at or above 6000h:

| Rate | Step | Every |
|---|---|---|
| 60h to 77h | none seen | (512 samples read) |
| 78h, 79h, 7Ah, 7Bh | 7, 6, 5, 4 | 32 samples |
| 7Ch, 7Dh, 7Eh | 7, 6, 5 | 64 samples |
| 7Fh | never | |

- Attack: the level is limited to 7FFFh, and that sample ends the phase. With the fastest decay and S = Fh the level goes 7FFFh, 3FFFh and stays there, as Sustain takes over.
- Both borders are looked at only in a sample in which a step falls.
- The sample after the negative one is 0 whether a step falls in it or not.
- The negative sample is in the voice's output, in its capture ring, and in ENVX. A slow linear fall reads ... 4, FFFCh, 0, 0 with one read a sample, in 16 of 16 falls.

The table is from spu-envslow, which runs the sustain at every rate from 58h to 7Fh in all four directions, below 3000h and near 7F00h. 664 of 664 rows (332 different ones) fit findings 47 and 48 with one counter a log. The linear and the falling directions at 78h to 7Eh do not have the fast rate, and an increase below 6000h does not either.
All 1,024 voices of finding 46 fit with these rules in 20 logs. One rule changed, voices that still fit on the SCPH-7001: decay also ending at the border 1,022; slow above 6000h only 984; no negative sample 1,016; rate 79h waiting 32,768 samples 1,023.
Sure: 11 units, 30 logs. The fast rates past 6000h rest on two consoles, one log each; rate 79h was also seen in one voice on every log of finding 46.
Explanation: the shift field has five bits, and adding 2 to 30 or 31 overflows it.
Other sources: PCSX-Redux has this rule for 78h to 7Eh in its source (adsr.cc, "SCPH-1001, 5501, 7001").
psx-spx: "slows down above 6000h"; "stops at 0".
Evidence: spu-envslow (7001 ×1, 9001 ×1); spu-envxw (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1); fuzz-spu (1000 ×1, 1001 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: fuzz-spu 5501 ×5 (as in finding 44); spu-envxw's falls at shift 17, read every eighth sample only.

### 29. Envelope rates in samples, from the Key On write

**ENVX read every 256 cycles. The numbers are the first sample that reaches the level, counted from the Key On write. In the Release rows the Key Off is written at sample 40 and the count includes those 40.** They hold on every console, and findings 47 and 48 give all of them.

| Setting | Level | Samples |
|---|---|---|
| Attack linear, rate 00h | 0800h, 7FFFh | 5 - 7, 7 - 9 |
| Attack linear, rate 08h | 7FFFh | 14 - 16 |
| Attack linear, rate 20h | 0800h, 7FFFh | 41 - 42, 590 - 591 |
| Attack linear, rate 28h | 7FFFh | 2,345 - 2,347 |
| Attack linear, rate 30h | 7FFFh | 9,366 - 9,367 |
| Attack linear, rate 38h | 0800h, 4000h | 2,342 - 2,349, 18,725 - 18,733 |
| Attack exponential, rate 20h | 6000h, 7FFFh | 443 - 444, 1,028 - 1,029 |
| Attack exponential, rate 28h | 6000h, 7FFFh | 1,760, 4,098 |
| Attack exponential, rate 30h | 6000h, 7FFFh | 7,026 - 7,027, 16,379 - 16,384 |
| Decay shift 4, S = 0 | 0800h | 95 - 97 |
| Decay shift 8, S = 0 | 0800h | 1,368 - 1,370 |
| Decay shift 12, S = 0 | 0800h | 18,174 - 18,176 |
| Sustain linear decrease, rate 20h | 2000h, 1000h, 0 | 136 - 138, 200 - 202, 264 - 266 |
| Sustain exponential decrease, rate 20h | 2000h, 1000h, 0 | 355 - 357, 694 - 696, 2,085 - 2,086 |
| Release linear, shift 8 | 0 | 551 - 552 |
| Release linear, shift 12 | 0 | 8,230 - 8,232 |
| Release exponential, shift 8 | 0800h, 0 | 1,401 - 1,402, 2,466 - 2,468 |

The spread of one to three samples is the place of the write in its sample and in the two-sample grid (finding 23). In rate 38h, and in exponential rate 30h past 6000h, it is the free counter of finding 47.
The Decay, Sustain and Release rows attack at rate 00h. Sustain has S = Fh and begins at 3FFFh, after one Decay step.
Extended 2026-12-25: more runs, five more rows; ranges a sample wider where the new runs widened them.
Sure: 11 units, 59 logs.
Noticed by: a driver that waits for ENVX to pass a level.
Evidence: spu-regs (1000 ×1, 1001 ×7, 5000 ×6, 5501 ×8, 5501 #2 ×4, 7001 ×7, 7501 ×11, 7502 ×2, 9001 ×9, 9001 #2 ×2, 101 ×2).

### 42. An exponential volume sweep downwards from a negative level: the Phase bit decides

**With Phase 0 the level goes to 0 in one step, at every rate tried. With Phase 1 each step adds `(S * |level|) >> 15`, and the sweep stops for good where that is 0: at -(7FFFh / S), rounded down.** S is the step's size before the level scales it: (8 - (rate and 3)) << max(0, 11 - (rate >> 2)). A positive level falls to 0 with either Phase.

| Rate | Stops at (Phase 1) |
|---|---|
| 00h | FFFFh |
| 10h | FFE1h |
| 20h | FE01h |
| 28h | F801h |
| 2Dh | EDB7h |
| 2Eh | EAABh |
| 2Fh | E667h |
| 30h, 34h | F001h |

At rate 2Ch a level of F000h moves one step to F001h, and a level of F800h does not move at all.
Extended 2026-12-25: was one unit; now the same on all.
Sure: 7 units, 13 logs. Every log is alike.
Noticed by: a game that sweeps an inverted (negative) voice or main volume down to silence: at Phase 1 it leaves a small rest.
psx-spx: its dev text has F001h alone and "seems to have no effect". The stop value follows the rate.
Evidence: spu-exp-neg (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

### 16. A fixed voice volume reaches the current-level register two samples later at the latest, and that register reads twice the volume

**1F801E00h + N x 4 (left, right) still reads the old level straight after a volume write. Two samples later it reads the new value times 2: 1234h gives 2468h, 4000h gives 8000h, 7FFFh gives FFFEh.** A voice that is keyed off does the same. The test reads at once and after two samples, so the change may come sooner. A sweep of 8020h from 0 adds 0038h every sample (0038h, 0070h, 00A8h ...), on a playing voice and on a silent one.
Extended 2026-12-25: checked for seven values on 11 units.
Sure: 11 units, 35 logs. 490 of 490 readings are twice the value, 105 of 105 sweeps step as given.
Noticed by: a program that reads the current volume back.
Evidence: spu-curvol (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×7, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

### 17. A write to a current-level register or to ENVX is the level the hardware goes on from

**The register reads the written value at once.**

- Voice level (1E04h) or main level (1DB8h) with a fixed volume: 1234h reads back, and from the next sample on the fixed level is there again.
- The same with a sweep running: 4000h reads back, then 4038h, 4070h ... : the sweep goes on from the written level.
- ENVX with the envelope held (rate 7Fh): 2000h stays, and the voice's sound drops from 1FDFh to 0FF0h.
- ENVX with a sustain of -16 a sample: 7000h, 6FF0h, 6FE0h ... : the envelope goes on from the written level.

A second test writes 2000h to ENVX of voices 1, 12 and 20 at eight places of the sample. The read right behind the write shows it in 191 of 192 trials. In the one other (SCPH-7001, voice 12) the write was lost: 3FFFh stayed for at least 1,600 cycles. Why is not known.

With attack and decay at their fastest and S = Fh, a voice that reaches 7FFFh settles at 3FFFh: one decay step is taken before the sustain level is looked at (finding 48).
Extended 2026-12-25: more runs. The ring's drop needs a live capture ring; it was dead in 5 logs of one SCPH-7501 (finding 33).
Sure: 13 units, 43 logs. The seven kinds of row fit in 35 of 35 logs, the ring's drop in 30.
Noticed by: sound drivers that fade a voice by writing ENVX.
Evidence: spu-curvol (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×7, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); spu-envxw (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1).

### 49. Pitch modulation: the rounding, and which of the modulator's samples counts

**Voice n takes voice n-1's output of the same sample, after its envelope and before its volume, with bit 0 cleared. The pitch is signed. The result keeps 16 bits and is then limited to 3FFFh.**

```
m    = (output of voice n-1 in this sample) & ~1        signed
step = ( (signed16(pitch) * (m + 8000h)) >> 15 ) & FFFFh
if step > 3FFFh then step = 3FFFh                       (also without modulation)
```

The time of 3,762 chains of silent blocks, from Key On to the ENDX bit, was compared with this step. All lie 4.2 to 7.3 samples behind it, the time a Key On takes plus the wait for the poll. With a limit of 4000h the spread is wider, to 9.0. In finding 46's voices the modulator with its bit 0 costs 38 voices and the modulator one sample earlier 54.
Sure: 8 units, 19 logs.
Noticed by: vibrato and siren effects made with PMON; a pitch of 8000h or more under modulation.
psx-spx: "Step=(Step * Factor) SAR 15, Step=Step AND 0000FFFFh", with a sign warning, and a limit of 4000h (its dev text 3FFFh). The cleared bit 0 is not there.
Evidence: spu-pmon (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×3, 101 ×1).

### 50. The noise generator ticks unevenly: the step bits add ticks, they do not shorten a timer

**The noise level is a 16-bit shift register: `level = level*2 + (b15 xor b12 xor b11 xor b10 xor 1)`. One sample counter N, which never stops, gives the ticks: tick k = N / 2^(14 - shift), wherever that is a whole number. The step bits (SPUCNT bits 8-9) choose which of eight ticks move the register.**

| k mod 8 | Step 0 | Step 1 | Step 2 | Step 3 |
|---|---|---|---|---|
| 1, 3, 5, 7 | move | move | move | move |
| 2 | - | move | move | move |
| 6 | - | - | move | move |
| 4 | - | - | - | move |
| 0 | - | - | - | - |
| moves of eight | 4 | 5 | 6 | 7 |

At shift 15 two ticks fall in one sample, and the register moves once.
The rows of a log are read a whole number of turns of the ring apart, so one start value of N must serve them all. It does: 604 of 604 rows (shift 8 to 15, all four steps) fit with one value a log, and of the 512 values 1 - 2 do so. 62,822 bits follow the feedback. Of the slower rows (shift 5 to 7) 162 of 162 fit the same value. psx-spx's timer (20000h >> shift, less 4 + step a sample) fits 272 of the 604 rows, though it was given a start value for every row. A second test reads whole samples at the fastest clock: 510 of 511 neighbours follow the feedback, and with bit 13 for bit 12 only 240 - 281 would (one pair is broken by the ring's write place).
**N is the envelopes' counter (finding 47).** A third test prints the samples in which the noise moves and the samples in which slow attacks (shift 17 to 20) step, in one run. All 134 noise lines fit, each log with exactly one of 512 values of N. In the 2 logs that have the attacks, one on the SCPH-7001 and one on the 9001, their 8 lines fit, too, again with exactly one value. The two values differ by 1 on both consoles, though N itself is another number on each: for the same N a new envelope level is in the ring one sample after the noise's move.
Sure: 10 units, 30 logs.
Noticed by: the pitch of noise is right on average with either rule. The pattern is not, and only a sample compare shows it.
Explanation: an even grid with chosen ticks is how a fractional divider is built.
Slower clocks were timed, too. At shift 1, 2 and 3 with step 0 the noise changes every 16,384, 8,192 and 4,096 samples in all logs, twice 2^(14 - shift), as the rule has it.
psx-spx: the feedback is as printed there; nocash's timer is not. The dev text has this rule, with the ticks counted from 0.
Evidence: spu-noise (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×3, 101 ×1); spu-noise1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-noisegrid (7001 ×2, 9001 ×2).
Left out: rows with a shift below 5: one turn of the ring holds too few steps to tell; the row for shift 0 of the slow clocks, which prints a change at every sample; and rows in which the sign never changes.

### 51. A voice in noise mode still plays its blocks, but the end flag does not stop it

**A noise voice puts out (noise level x ENVX) >> 15, in place of the interpolated sample. Its pitch does not change the sound. The block with an end flag and no repeat, which silences a normal voice, does not silence a noise voice. Its ENDX bit still rises.** Two noise voices put out the same samples. When in the sample a voice takes its noise bit (1F801D94h) is not known.
Corrected 2026-12-25, the same day: the first text of this page said that a voice takes the bit late in the sample, from 456 trials of this test. They measure nothing. The test calls everything outside 3000h to 4800h noise, but at ENVX 3FFFh the plain sound itself reads 1FDFh.
Sure: 8 units, 19 logs.
Noticed by: drums and explosions whose noise voice points at a one-shot sample: an emulator that ends the voice cuts them off.
psx-spx: does not say it.
Evidence: spu-noise (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×3, 101 ×1).

### 52. A one-shot sound ends in the middle of its last block

**In an end block without the repeat flag, the first output sample whose oldest interpolated sample is sample 16 of the block (counted from 0) or later is the last that sounds. The envelope is 0 from the next one on.** So a one-shot loses about the last 12 samples of its end block, at every pitch.

3,986 of 3,986 rows fit: chains of N blocks at many pitches, the last sample that is not 0. A second test does the same at 19 pitches from 2E00h to 3FFFh: 456 of 456. In finding 46's voices, an end one source sample later costs 172 of 1,024, one earlier 187.
Sure: 9 units, 19 logs.
Noticed by: a one-shot sample with sound right up to its end. Sony's encoder pads the end with silence, so most games do not show it.
Explanation: the voice reads 8 samples ahead (finding 20). When sample 16 is the oldest, it reads the block's last halfword (samples 24 to 27), and the flag acts then.
Evidence: spu-endcut (1000 ×1, 1001 ×1, 5501 ×4, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1); spu-endcut-hi (7001 ×1, 9001 ×1).
Left out: the test's rows J (a repeat): their search ends at the first value below 3000h, and that is the envelope's one Decay step, 3 samples after the first sound in every row, not the jump; and the rows whose sound outlasts the 512 samples read.

### 70. An odd start address plays part of a block, with the wrong header

**Bit 0 of 1F801C06h (an address that is a multiple of 8 but not of 16) is not ignored. The voice reads the block's flags from the block's own byte 1. It plays the last 12 samples, from the second half. The first four of them (bytes 10 and 11) are decoded with byte 8 as their shift and filter, the other eight with byte 0. Bytes 8 and 9 are not played.** From the next block on everything is normal. 384 of 392 rows fit directly. The other 8 fit with a decoder history the voice brought along (finding 53), which their logs do not show. The two later builds of the test fit the same way (196 of 212 and 240 of 276 directly, the rest with a history). The rows with pitch modulation on, by a silent voice, are counted apart: 12 of 12, 12 of 12 and 12 of 12 fit directly.

An end flag in that block acts at once. ENDX at pitch 1000h, samples after the Key On:

| Start block's flags | Even address | Odd address |
|---|---|---|
| none (the block after the next one ends) | 78 | 62 |
| end | 22 | 6 |

With an end flag and no repeat the odd start never sounds at all: ENDX is up after 6 samples and the envelope is 0.
Sure: 4 units, 20 logs.
Noticed by: a driver with a wrong start address. Rounding the address down plays 28 samples and clicks differently.
psx-spx: says only that the address is in 8-byte units.
Corrected 2026-12-25, the same day: the table said that the next block ends, and a quote stood here that psx-spx does not have.
Evidence: spu-oddstart (1001 ×3, 7001 ×3, 7501 #2 ×3, 9001 ×3); spu-oddstart-r4-96a43775 (1001 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1); spu-oddstart-r5-9cf8dde6 (1001 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1).

## Key On, Key Off and the two-sample grid

### 23. A Key On is taken on a two-sample grid, and the grid sits one of two ways

**The SPU looks at Key On once every two samples (1,536 cycles). Against the capture ring the grid has one of two places: class A or class B.** Voice 1 loops a block of constant sound, KON is written after a wait of D = 0 to 768 cycles from the edge (the write itself comes a little later), and the log gives the ring index of the first sample that sounds.

- Class A: index 8 for early writes, index 10 for late ones. The step is seen between 637 and 735 cycles after the edge, as this test times it. Its poll sees the edge late, by a different amount in every log. Finding 60 has the place.
- Class B: index 9 for every D from 0 to 768. The step lies outside that window.

The class holds inside a run. Runs that started in each class:

| Console | Logs | Class A |
|---|---|---|
| 1000 | 1 | 0 |
| 1001 | 6 | 4 |
| 5000 | 6 | 5 |
| 5501 | 6 | 5 |
| 5501 #2 | 3 | 1 |
| 7001 | 6 | 0 |
| 7501 | 8 | 3 |
| 7502 | 1 | 0 |
| 9001 | 6 | 2 |
| 9001 #2 | 2 | 2 |
| 101 | 1 | 1 |

It is a state, not a trait of a console. Findings 24 and 61 have what sets it.
Corrected 2026-12-25: the old text left open why the SCPH-7001 and 7502 showed only class B. In later tests both show both (finding 61).
Sure: 11 units, 46 logs.
Noticed by: a program that keys a voice at the bit-11 edge and compares the ring with a stored result: it is one sample off on some boots.
psx-spx: its dev text has the same grid and the indexes 8 and 9. It says that the phase is fixed for a power-on. A program can move it (finding 24).
Evidence: spu-latch (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).
Left out: spu-latch 7501 ×1 (taken while no voice played (finding 33)).

### 61. Both classes turn up on nearly every console

**On one and the same console the onset index is even in one log and odd in another.** spu-bootprobe keys a voice several times and prints the index. It was run just before other tests, so some logs share a power-on, and the counts are not a coin's odds.

| Console | Logs | Class B (odd index) |
|---|---|---|
| 1000 | 12 | 3 |
| 1001 | 20 | 14 |
| 1001 #2 | 2 | 2 |
| 5501 #2 | 19 | 3 |
| 5501 #3 | 2 | 2 |
| 7001 | 22 | 15 |
| 7501 #2 | 18 | 9 |
| 7502 | 18 | 14 |
| 9001 | 19 | 14 |
| 101 | 18 | 17 |

In 150 of 150 logs the parity stays the same through the log.
The class is the lowest bit of a larger number: how far the envelopes' counter (finding 47) is ahead of the capture ring. The same test prints where the steps of slow attacks fall. In 150 of 150 logs all steps with a period of 4 samples or more have the parity of the Key Ons.
Sure: 10 units, 150 logs. The two consoles with only one class have two logs each, which says nothing.
Noticed by: finding 23. For an emulator: pick the class at power-on, at random or fixed, and do not tie it to a model.
psx-spx: agrees ("differs from one power-on to the next").
Evidence: spu-bootprobe (1000 ×12, 1001 ×20, 1001 #2 ×2, 5501 #2 ×19, 5501 #3 ×2, 7001 ×22, 7501 #2 ×18, 7502 ×18, 9001 ×19, 101 ×18).
Left out: spu-bootprobe 5501 #2 ×2 (all 32 Key Ons in both print -1. The test saw no sound in the ring).

### 24. Holding 1F801DACh at another transfer type changes the class

**While the transfer type is not Normal, the capture ring runs at another speed or stands still (finding 57). The two-sample grid does not change. So the ring moves against the grid, and an odd number of samples between them changes the class.** That holds for the SCPH-1000 and 1001, too, whose ring runs 4 or 2 steps a sample at 0000h to 0003h: 3 or 1 too many are odd, as is the 1 too few of a ring that stands still.

The test reads the class, holds a value for about 1,000 cycles, puts 0004h back and reads the class again. Holds that changed it:

| Held value | Changed | Holds |
|---|---|---|
| 0004h | 0 | 104 |
| 0008h (Rep4) | 149 | 200 |
| 0006h (Rep2) | 100 | 200 |
| 000Ah (Rep8) | 175 | 200 |
| 000Eh | 200 | 200 |
| 0001h | 200 | 200 |
| 0010h | 200 | 200 |
| 0005h | 0 | 200 |
| 0002h | 104 | 104 |

With 0000h the length of the hold decides: 100, 300, 1,536 and 3,072 cycles never change it, 600, 900, 2,000 and 2,304 always do. At 1,200 it did in 1 of 104. In steps of 25 cycles (spu-phase3) the change is certain up to 1,125 (88 of 88) and gone at 1,225 (0 of 88). For 0008h it is 3 in 4 up to 1,075 (75 of 100) and 2 in 4 from 1,200 (50 of 100). At 100 and 300 cycles 0008h changes nothing (0 and 0 of 100 each). That is an odd or even number of samples.
One exception: in spu-phase the first hold of 0000h for 1,000 cycles, right after a DMA, changed the class in only 1 of 25 logs, and the five after it in 125 of 125 trials. Why the first one does nothing is not known.
 Nothing else that was tried moves the class: SPU off and on, a DMA of 1 KB or 512 KB, mute, the reverb bit, a wait of an odd number of samples (0, 0, 0, 0, 0 and 0 changes in 125 tries each).
Corrected 2026-12-25: the old text could not say what moves. It is the capture ring: finding 57 measures its speed in each type.
Sure: 9 units, 123 logs.
Noticed by: only programs that use the other types. No game is known to.
Evidence: spu-phase (1000 ×1, 1001 ×4, 5501 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×6, 7502 ×4, 9001 ×4, 101 ×1); spu-phase2 (1000 ×1, 1001 ×4, 5501 ×5, 5501 #2 ×3, 7001 ×1, 7501 ×3, 7502 ×4, 9001 ×4, 101 ×1); spu-phase5 (1000 ×1, 1001 ×2, 5501 ×4, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 9001 ×8, 101 ×1); spu-phase3 (1000 ×1, 1001 ×4, 5501 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×3, 7502 ×4, 9001 ×4, 101 ×1); spu-phase4 (1000 ×1, 1001 ×2, 5501 ×4, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 9001 ×8, 101 ×1).

### 26. From the Key On write to the first sound

**The voice first sounds in its capture ring 7.0 to 9.0 samples after the write, by where the write falls in the two-sample grid. ENVX changes first 3,894 to 5,438 cycles after it.** With the fastest linear attack ENVX has reached 0800h at sample 5 - 7 and 7FFFh at sample 7 - 9, read every 256 cycles from a write at no fixed place.
Extended 2026-12-25: two tests that time the write itself.
Sure: 11 units, 71 logs.
Noticed by: tests; a driver that keys a voice and reads ENVX to see if it plays must wait at least 8 samples.
psx-spx: 6 or 7 samples to the first ENVX that is not 0, for a write at the edge. Agrees.
Evidence: spu-konq (1001 ×1, 5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-konenv (1001 ×1, 5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-regs (1000 ×1, 1001 ×7, 5000 ×6, 5501 ×8, 5501 #2 ×4, 7001 ×7, 7501 ×11, 7502 ×2, 9001 ×9, 9001 #2 ×2, 101 ×2).

### 53. Key On on a sounding voice: five silent samples, and the old decoder history lives on

**The old sound stops, exactly five samples are 0, and the new sound starts. The new block's first samples are decoded with two samples that the old sound had decoded, not with 0.** The same holds for a voice that was keyed off, that stands at level 0 or that has ended: it goes on decoding (finding 21), and the next Key On takes over what it left.

```
E  = output samples from the old sound's first sample to the new sound's first sample
P  = floor( (E - 3) * step / 4096 )        step: the old pitch as in finding 49
     (the old position, in source samples, at the first of the five silent samples)
q  = floor(P / 12)
p1 = old sample 12q + 11 , p2 = old sample 12q + 10
```

Old samples count from the first of the old sound's first block, straight on through its blocks and loops. All 1,024 restarts of a sounding voice show 5 zeros, and the history rule gives the first samples of 1,024 of them. For voices that no longer sound it gives them in 1,152 of 1,152, 1,344 of 1,344 and 1,316 of 1,344 rows of three tests (keyed off long before; at level 0 or ended; keyed off, at three other pitches). The misses are in spu-konhist2, four a log, all at pitch 3000h.
Sure: 8 units, 28 logs.
Explanation: the voice keeps its last 12 decoded samples in a ring: the 4 it plays from and the 8 it has read ahead (finding 20). Key On starts again at place 0, and the decoder takes the two places before it, 11 and 10, whatever they hold.
Noticed by: a sound restarted with a first block that uses filter 1 to 4. It starts with a small click of the old sound's size. A block with filter 0 (nearly all games' first blocks) hides it.
psx-spx: its dev text has four silent samples and an attack from the fifth. The ring shows five samples of 0. It does not say what happens to the history.
Evidence: spu-konhist (1001 ×1, 5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-konhist2 (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 101 ×1); spu-konhist3 (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 101 ×1); spu-konhist4 (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).

### 60. Key On and Key Off are read at the end of the sample, and stores that wait in line push them back

**Key On is taken 759 to 764 cycles after the edge, on every second sample. Key Off is taken 770 to 775 cycles after it, on the same grid: a sample is 768 cycles, so that is just inside the next one. Each SPU store that is still waiting in front of the Key On store moves it back by about 8 cycles.**

These are the bounds that all logs allow together. spu-koff2 gives 7 logs for both. spu-latch2 has Key Ons, too, and allows 757 to 764. spu-konq reads Timer 2 after the SPUSTAT read that shows the edge, not before it, which puts its edge about 21 cycles later. On that clock it has 738 to 743: the same place.
One place explains all 1,120 + 1,920 + 5,760 Key Ons and all 3,360 Key Offs of the three tests.

Store the Key On at once after n other SPU stores, and it reaches the SPU that much later: 6.8 to 9.1 cycles a store by the middles of each log's bounds. One value that lies inside the bounds of all 6 logs is between 7.5 and 8.3.
After a Key Off the first lower sample comes 2.0 to 4.0 samples after the write.
Sure: 8 units, 19 logs.
Noticed by: a program that writes many voice registers and then Key On close to the end of a sample. The one or the other sample decides if two voices start together.
Evidence: spu-konq (1001 ×1, 5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-koff2 (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 101 ×1); spu-latch2-831d476e (5501 #2 ×2, 7502 ×2, 101 ×2).

### 30. Key Off acts within a few samples

**A Key Off written at sample 40 of a voice at 7FFFh, with the fastest linear release (shift 0), brings ENVX below 6000h at sample 40 - 42 and to 0 at sample 42 - 44.**
Extended 2026-12-25: finding 60 has the exact place.
Sure: 11 units, 59 logs.
Noticed by: nothing known beyond finding 60.
Evidence: spu-regs (1000 ×1, 1001 ×7, 5000 ×6, 5501 ×8, 5501 #2 ×4, 7001 ×7, 7501 ×11, 7502 ×2, 9001 ×9, 9001 #2 ×2, 101 ×2).

### 28. Key On does not copy the start address into the repeat address

**After a Key On 1F801C0Eh still holds what was there. It changes when the voice reads a block with the loop-start flag. A write that comes late enough after the Key On stays: such a flag no longer changes the register. What was in the register before the Key On is overwritten by the flag.**

| Case | Result | Logs |
|---|---|---|
| Repeat address written before Key On, the start block has no loop-start flag | loops to the written address | 52 of 52 |
| The register holds another address, nothing is written, the third block has the flag | the flag wins, and the register reads the flagged block | 52 of 52 |
| Written 4 samples after Key On, the same blocks | the written address wins | 34 of 52 |
| Written 20 samples after Key On | the written address wins | 52 of 52 |

The voice reads the third block's header 48 samples after its first sound (finding 20). So the write at 20 samples comes long before the flag and stays all the same. The row at 4 samples lies near the border that finding 43 measures: either result can come.
Corrected 2026-12-25: the old text took that row for a function of the first ENVX reading. It also said that a write before the Key On wins over the flag. The second row of the table says no. The same day: the first text of this page had the flag in the second block.
Sure: 11 units, 52 logs.
Noticed by: drivers that write the repeat address right after Key On to make a one-shot loop elsewhere.
psx-spx: nocash's text says that Key On copies the start address into the repeat address. It does not. The dev text agrees with this finding.
Evidence: spu-regs (1000 ×1, 1001 ×7, 5000 ×6, 5501 ×6, 5501 #2 ×4, 7001 ×7, 7501 ×8, 7502 ×2, 9001 ×7, 9001 #2 ×2, 101 ×2).
Left out: spu-regs 7501 ×1 (no voice played (finding 33), every level reads 0); spu-regs 5501 ×2, 7501 ×2, 9001 ×2 (the test's header calls these rows void: the sound data had not all arrived, and the row with nothing written is wrong, too).

### 43. Up to 4 samples after Key On a loop-start flag that comes later overwrites a written repeat address; from 5 on the address stays

**A sound whose third block has the loop-start flag, and a write to the repeat address n samples after the Key On write. In class B the writes up to n = 4 are lost: the register ends at the flagged block. From n = 5 on the written address stays, though the voice reads the flag later. In class A it is one sample earlier: 3 and 4.** The Key On is written at the edge. 16 of 16 logs follow this rule, and no row lies outside it.
Counted from the first sample that sounds, the last write that is lost is 5 samples ahead of it in both classes. The flag is read 48 samples after the first sound (finding 20), so this is not a race between the write and the flag. The voice takes a write from its start on, and then a flag no longer changes the register.
For an emulator: at the Key On's start clear a mark "written by hand". A write to 1F801C0Eh sets the mark. A loop-start flag changes the register only while the mark is clear. How long the mark lives was not looked at: the voice meets the flagged block once, then it is in the loop that the write chose.
Extended 2026-12-25: was one unit in one class. The other class is one sample earlier. The flag is in the third block, not in the first as the old text said.
Sure: 7 units, 16 logs.
Noticed by: finding 28.
psx-spx: its dev text has three header reads after Key On and a write before the last of them loses. That fits.
Evidence: spu-lsax-sweep (1000 ×1, 1001 ×2, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

### 15. Clearing SPUCNT bit 15 turns voices off and swallows a Key On

**Voice 0 stands at ENVX 7FFFh. Clear bit 15: ENVX still reads 7FFFh at once and 0 after 20 ms. A Key On written while the bit is clear is lost: ENVX is 0 5 ms after the bit is set again.** Only voice 0 was looked at.
Extended 2026-12-25: more runs.
Sure: 11 units, 59 logs. Every log alike.
Noticed by: a driver that writes Key On before it switches the SPU on.
Evidence: spu-regs (1000 ×1, 1001 ×7, 5000 ×6, 5501 ×8, 5501 #2 ×4, 7001 ×7, 7501 ×11, 7502 ×2, 9001 ×9, 9001 #2 ×2, 101 ×2).

### 25. The SPU's sample clock and the DRAM refresh keep their distance through a power-on, and get a new one at the next

**The place of the bit-11 edge against the DRAM refresh (a counter of 0 to 255 cycles) is the same in every program of a session. After a reset it is another.** So a sample is exactly 768 CPU cycles, with no drift.

In 958 of 997 sessions with two programs or more, all values lie within one cycle. In 26 of the others the place moves to another one, once or several times, as a reset does it; the record does not say where there was one. In 10 single programs read 5 cycles more and the next one is back at the old place. That is the runner's reading, not a move. In 3 the first programs stand 3 to 7 cycles off. Over all sessions every console showed values over most of the range: 2 - 86 at the low end, 187 - 255 at the high end.
Extended 2026-12-25: many more sessions.
Sure: 14 units, 4791 logs (a log here is the record `lock.json` of one session).
Noticed by: tests that sit on a knife edge between the SPU and the CPU: they come out differently from boot to boot.
Evidence: runner-lock (1000 ×62, 1001 ×358, 1001 #2 ×32, 5000 ×12, 5501 ×156, 5501 #2 ×745, 5501 #3 ×85, 7001 ×1300, 7501 ×68, 7501 #2 ×570, 7502 ×330, 9001 ×860, 9001 #2 ×1, 101 ×212).
Left out: sessions with one program, which cannot show that the place stays.

## Capture buffers and transfer types

### 31. A voice's capture ring holds the sound after the envelope and before the volume

**Voice 1's ring is the 512 samples at 0800h, voice 3's at 0C00h, the CD's at 0000h (left) and 0400h (right). SPUSTAT bit 11 is 0 while the first half (halfwords 000h to 0FFh) is written and 1 while the second half is.** A block of constant 4000h reads 1FDFh in the ring at ENVX 3FFFh, whatever the voice volume is. After ENVX is written to 2000h it reads 0FF0h from one sample to the next (finding 17). The CD rings are written before the CD input volume (findings 40 and 65).
Extended 2026-12-25: voice 3 and the right CD ring; the 20,480 voices of finding 46 were read this way.
Sure: 11 units, 50 logs.
Noticed by: games that draw a level meter or move lips with the ring. psx-spx names Crash Team Racing and Hercules.
Explanation: the ring takes the value that goes on to the volume multipliers.
psx-spx: agrees.
Evidence: spu-curvol (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×2, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); fuzz-spu (1000 ×1, 1001 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).
Left out: spu-curvol 7501 ×5 (no voice played any more (finding 33)); fuzz-spu 5501 ×5 (as in finding 44).

### 57. The transfer type sets the speed of the capture ring

**1F801DACh does not only change how a transfer lands (finding 6). While a value other than 0004h stands in it, the ring's write position moves at another speed, or not at all. Most values slow it down or stop it. On the SCPH-1000 and 1001 the values 0000h to 0003h and 0010h make it run 4 or 2 times as fast.** Steps a sample:

| 1F801DACh | Steps a sample, all but the two below | SCPH-1000, 1001 |
|---|---|---|
| 0004h | 1.000 | 1.000 |
| 0006h (Rep2) | 0.500 | 0.500 |
| 0008h (Rep4) | 0.250 | 0.250 |
| 000Ah (Rep8) | 0.125 (0.122 read in whole steps) | 0.125 (0.122 read) |
| 000Ch, 000Eh | 0.000 | -0.001 |
| 0000h, 0001h, 0010h | 0.000 | 4.000 |
| 0002h, 0003h | 0.000 | 2.000 |

The speed was read afterwards: how late bit 11 turns once 0004h is back. During the hold itself bit 11 still turns every 256 samples in the Rep types (512 for a full turn), after a first turn that comes a few samples early. In the types that stop the ring it does not turn. On the SCPH-1000 and 1001 a hold of 0000h to 0003h or 0010h can leave the ring anywhere, so the first turn after 0004h is back can come after 57 samples: time a full turn, not one edge. After 0004h is written back the ring goes on from where it is, at one step a sample.
Sure: 8 units, 9 logs.
Explanation: one counter runs in units of the type's address step (finding 6: Rep2, 4 and 8 make each step cover 2, 4 or 8 times the RAM). Written `count` in eighths of a Normal step: Rep8 adds 1 a sample, Rep4 2, Rep2 4, Normal 8. The ring's index is `count / 8`, and bit 11 is looked for in the count as that type scales it. This fits the short first turns, too.
Noticed by: no game known. Any emulator that wants findings 23, 24 and 59 right.
psx-spx: its dev text says that types with bits 2-3 = 3 stop the ring, and that bits 2-3 = 0 stop it on the SCPH-5501 and 7001 but not on the SCPH-1000. The speeds are new, and so is the SCPH-1001, which is like the 1000.
Evidence: spu-capstep (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×2, 7502 ×1, 9001 ×1, 101 ×1).

### 58. SCPH-1000 and 1001: with bits 2-3 = 0 the captures go on, but land elsewhere

**On these two, 1F801DACh = 0000h does not stop the four captures. They are written 1000h bytes apart instead of 400h: to 0000h, 1000h, 2000h and 3000h, each plus an offset that moves 4 halfwords a sample and goes round after 1000h bytes. With 0002h they are 800h apart, and only every second sample writes, 4 halfwords on.** So a program that leaves the register at 0 has sound written over the first 16 KB of sound RAM. On the SCPH-5501 #2, 7001 and 9001 nothing changed in the 4 KB at 2000h that the test reads back. The rings themselves and 1000h to 1FFFh were not looked at there, but the ring stands still in that state (finding 57).

In a hold of 0000h for 300 samples 300 halfwords of 2000h to 2FFFh changed on the two old ones, on the others 0.
Sure: 5 units, 7 logs.
Noticed by: a program that never sets 1F801DACh, or sets it to 0, on an early console: its first samples get noise in them.
Explanation: the invalid size setting makes the chip count addresses for a RAM four or two times wider.
psx-spx: "This register is uninitialized on power-on and must be explicitly set to 0004h". This is what happens else.
Two voices with constant sounds 4FADh and 2FCEh show which capture is which: voice 1 lies at 2000h and up, voice 3 at 3000h, with 0002h at 1000h and 1800h.
Evidence: spu-fillhold (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 9001 ×1); spu-fillhold6 (1000 ×1, 1001 ×1).

### 59. The capture ring raises IRQ9 only when its position has no fraction left over

**With IRQ9 on an address inside a ring, the IRQ comes once a lap, every 512 samples. But a console whose ring was ever moved by a part of a step (Rep2, Rep4 or Rep8 held for a while) raises none until it is put right.** The ring goes on writing, and bit 11 goes on turning.

One day, ten consoles, no preparation, looks of 2,200 samples (more than four laps). Trials with an IRQ every 512 samples, and trials with none:

| Console | IRQ every lap | none |
|---|---|---|
| 1000 | 36 | - |
| 1001 | - | 36 |
| 1001 #2 | 36 | - |
| 5501 #2 | 36 | - |
| 5501 #3 | 36 | - |
| 7001 | - | 36 |
| 7501 #2 | 36 | - |
| 7502 | 36 | - |
| 9001 | - | 36 |
| 101 | - | 36 |

Each console is all one way, but that is its state on that day, not its model. Four more rows a console are not in the table. At address 0000h the IRQ comes back at once at every look on eight of the ten, dead ring or not. The other three rows have a big reverb preset in the registers, and there the reverb raises an IRQ on 408h, too (finding 63).

A test then held one type for one sample and looked, 600 samples long, again and again: 20 holds of Rep8, 8 of Rep4, 4 of Rep2. The ring's position can be counted in eighths of a step: a sample of Rep8 adds one, of Rep4 two, of Rep2 four. The IRQ fired exactly when the sum was a multiple of 8, in 165 of 165 looks, 160 of them after a hold. (The SCPH-9001 was dead at the start. Its first count, 1, is fitted.) A second test uses this to cure a console: hold Rep8 one sample at a time until the IRQ comes. Of 11 logs 11 ended with a live ring.

**While Rep8 is held no IRQ comes, not even at a whole step.** The second test holds it for 4,400 samples, starting from a multiple of 8, with IRQ9 on an address of the ring all the time. In that time the ring moves 550 steps, more than a lap. IRQs seen: 0 in all 11 logs. Rep2 and Rep4 were not looked at while held.

For an emulator: keep a count of eighths. Add 8, 4, 2 or 1 a sample (Normal, Rep2, Rep4, Rep8). The ring moves when the count passes a multiple of 8. Raise the IRQ only on a Normal write, with the count a multiple of 8.
Corrected 2026-12-25, the same day: this recipe raised the IRQ under Rep8, too. The text spoke of holds of N samples, and of a SCPH-1001 that stayed dead after this test. It did not.
Sure: 10 units, 29 logs. One thing breaks the rule, on the two oldest models. The first test ends with 0000h held for 8 samples. After it the SCPH-1000 stayed dead for 8 Rep8 samples in a row, where seven at the most should do (what is left over is one to seven eighths). The other four consoles came alive after 3 - 4. The first SCPH-1001 was one of them. But the second test found it dead later that day, and 9 Rep8 samples did not wake it. After four samples of 0002h, 5 of Rep8 did. What had put it there is not in these logs. On the SCPH-1000 one sample of 0002h and one of Rep8 brought the IRQ back (spu-capfrac3). In that test the IRQ comes again after eight Rep8 holds on the first SCPH-1001, but after seven on the second. Most likely one of the holds, meant for one sample, took two there. See Open.
Noticed by: Crash Team Racing and Hercules wait for this IRQ (psx-spx). No game is known to hold a Rep type, so a game started after a reset does not meet the dead state.
psx-spx: "Capture IRQs do NOT occur if 1F801DACh.bit3-2 are both zero". True, and there is this second way.
Evidence: spu-capring4 (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 5501 #3 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-capfrac (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #3 ×1, 9001 ×1); spu-capfrac2 (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 5501 #3 ×1, 7001 ×2, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-capfrac3 (1000 ×1, 1001 ×1, 1001 #2 ×1).
Left out: the 40 looks of spu-capring4 that are not in the table: address 0000h and the big preset, four a console.

### 33. On some units a write to 1F801DBCh stopped all voices, on some days

**One SCPH-7501 stopped playing on 2026-10-09 and again on 2026-10-13 at the first write to 1F801DBCh, on the first day even with a write of the value that was there. On 2026-10-08 it had done so in spu-curvol, which writes that register among others. On 2026-11-08 the same model went on through every write, in four logs.** What the two tests see is the ring of voice 1, which reads 0. The tests that ran after spu-curvol on 2026-10-08 show that it is more than the ring: no voice gets past the header of its first block. The rings of voices 1 and 3 read 0, ENDX stays 0 for all 24 voices, no loop-start flag is taken, later blocks raise no IRQ9 (the first header still does), and the reverb gets nothing. ENVX and the transfers go on.
All 27 + 27 logs of the other consoles kept their ring through every write.

| Session (SCPH-7501) | Before the first write | After the writes |
|---|---|---|
| 2026-10-08, spu-curvol | alive in the programs before it | dead at its end, and in all programs after it |
| 2026-10-09, both tests | alive | dead at the first write to 1DBCh |
| 2026-10-13, spu-unk-kill | alive in one of two logs | dead |
| 2026-10-13, spu-unk-1dbc | dead already, both logs | dead |
| 2026-11-08, both tests, four logs | alive | alive |

Corrected 2026-12-25: the old text had it as a thing of the unit. It is a state. The logs do not say if it was the same unit. The start values speak for it: C84Dh B8D2h in October and C959h F6DAh in November differ in 8 of 32 bits, as those of one unit do from day to day (1 to 12 in the table of finding 32). What sets the state is not known.
A later report ([issue 2](https://github.com/AngryEmpathPS1/ps1-console-tests/issues/2)) has two more consoles that did it once, a SCPH-5501 and a SCPH-9002.
Of the SCPH-7501's 5 + 5 logs, 2 + 2 end with a live ring.
Sure: 11 units, 64 logs. The dying was seen in 1 + 2 logs of one console.
Noticed by: nothing known writes there. For an emulator: ignore the write.
psx-spx: writes "don't seem to have any effect on sound output". On most consoles so.
Evidence: spu-unk-1dbc (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×1, 5501 #2 ×6, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); spu-unk-kill (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×1, 5501 #2 ×6, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1). For the day of 2026-10-08 the logs in `void-after-spu-curvol` of that session, against the same tests beside that folder.

### 32. What the unnamed registers hold

**1F801DBCh to 1DBFh and 1E60h to 1E7Fh are plain memory: 0000h, FFFFh, 5A5Ah and A5A5h read back as written (630 of 630). 1E80h to 1E87h read FFFFh and ignore writes.** 1F801DA0h took the four values in 33 of 35 logs. Untouched it read 0000h in every log of 7 units. On the other 7 (SCPH-1000, both 1001, 5501 #2, 5501 #3, 7501 and 9001) it read 0100h or AC00h in some logs.

1DBCh and 1DBEh as a program finds them, before it writes there, on all 14 units. They differ from unit to unit, and between days on one unit, often by a few bits only:

| Console | 1DBCh, 1DBEh as found |
|---|---|
| SCPH-1000 | 0000h 0000h |
| SCPH-1001 | B99Fh 7CC9h, FFFFh 3FFFh |
| SCPH-1001 #2 | F7FDh FFFFh |
| SCPH-5000 | BFFBh F3BFh |
| SCPH-5501 | 767Fh D272h |
| SCPH-5501 #2 | DFDFh BFFDh, DFDFh FFBDh, DFDFh FFFDh |
| SCPH-5501 #3 | 7BD6h 3D9Bh |
| SCPH-7001 | BD91h D5DFh, B511h D5DFh |
| SCPH-7501 | C84Dh B8D2h, C959h F6DAh |
| SCPH-7501 #2 | E7D7h 7FD6h |
| SCPH-7502 | B80Dh 3E4Dh, BC79h 7F4Dh |
| SCPH-9001 | 7ABAh 7F4Bh, 7AB8h 7F4Bh |
| SCPH-9001 #2 | 5277h 5BD6h |
| SCPH-101 | BAB4h 794Fh |

Corrected 2026-12-25: the old text called the values constant for a unit. They are memory that wakes up in much the same pattern each time.
Sure: 14 units, 45 logs.
Noticed by: nothing known.
Explanation: static memory cells fall to the same side at most power-ups, not at all of them.
psx-spx: "general-purpose RAM", start values 80h 21h 4Bh DFh on nocash's console.
Evidence: spu-curvol (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×7, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); spu-regdump (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 5501 #3 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).

### 71. Some registers as a program finds them

**1F801DACh reads 04h and the reverb base 1F801DA2h FFFEh on all 10 consoles, when a program starts from a cartridge menu.** Between the older and newer consoles no register tells them apart. The logs do not show who set them: other registers hold what an earlier program left (a reverb preset on some consoles).
Sure: 10 units, 10 logs, one log each.
Noticed by: a program that does not set these two may work here and fail from another start.
Evidence: spu-regdump (1000 ×1, 1001 ×1, 1001 #2 ×1, 5501 #2 ×1, 5501 #3 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).


## The SPU interrupt

### 54. Each voice has its own 24 cycles of the sample, and its IRQ and ENVX follow the voice numbers

**In a sample of 768 cycles the voices take turns, 24 cycles each, in the order 1, 2, 3 ... 23, and voice 0 last. The IRQ for a voice's read of sound RAM comes at the voice's place.** Cycles after voice 1's:

| Voice | Cycles after voice 1 |
|---|---|
| 2 | 24 |
| 3 | 48 |
| 12 | 264 |
| 23 | 528 |

Voice 0 comes 552 cycles after voice 1, which is 216 before the next voice 1. So the voices fill 576 cycles, and 192 are left. A second test, with ten voices (0, 1, 2, 3, 6, 11, 12, 17, 22 and 23), finds each one's IRQ within 28 cycles of 24 x (voice - 1). A third finds the ENVX of the same voices from 1 to 23 changing at the same distance, within 18. There voice 0 is not last but first: its ENVX changes 736 - 760 cycles after voice 1's, just before the next one.
Sure: 8 units, 30 logs. The table's rows are exact in every log.
Noticed by: a program that waits for one voice's IRQ and then changes another. An emulator that does all voices at one moment is off by up to a sample.
psx-spx: its logic-analyzer section shows the RAM reads of the voices in order, 24 of them a sample. This puts the CPU's clock beside it.
Evidence: spu-irqgap (1000 ×2, 1001 ×2, 5501 #2 ×2, 7001 ×2, 7502 ×2, 9001 ×2, 101 ×2); spu-irqslot-2e7763c1 (1001 ×1, 5501 #2 ×2, 7501 ×1, 7502 ×2, 101 ×2); spu-envxslot-6f5c066c (1001 ×1, 5501 #2 ×2, 7501 ×1, 7502 ×2, 101 ×2).

### 55. SPUSTAT shows the IRQ flag up to a sample after the interrupt, and hides an acknowledge as long

**The interrupt line (I_STAT bit 9) rises at once. SPUSTAT bit 6 is copied once a sample, 34 - 38 cycles before voice 1's place.** That is what the test's two reads show. In its first build, which places its reads otherwise, it was 19 - 20 on the same consoles, so the place itself is good to about 20 cycles. From I_STAT to SPUSTAT it takes:

| Source | Cycles |
|---|---|
| voice 0 | 170 - 206 |
| voice 1 | 716 - 756 |
| voice 23 | 204 - 242 |

An acknowledge (SPUCNT bit 6 to 0) is seen as late. In 284 of 3,600 trials SPUSTAT bit 6 was still up from the IRQ before when the IRQ was armed again after the acknowledge. All of these were armed less than 740 cycles after the acknowledge.
Sure: 7 units, 32 logs.
Noticed by: an interrupt handler that reads SPUSTAT bit 6 to see if the IRQ came from the SPU, and does it at once: it can read 0. Wait for the bit, or do not test it.
Evidence: spu-irqgap (1000 ×2, 1001 ×2, 5501 #2 ×2, 7001 ×2, 7502 ×2, 9001 ×2, 101 ×2); spu-irqstat (1001 ×2, 5501 #2 ×2, 7001 ×2, 7502 ×2, 9001 ×2, 101 ×2); spu-irqstale (1001 ×1, 5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1).
Left out: the trials for the transfer address and for a place armed late, which do not have one fixed place in the sample.

### 13. SPUCNT bit 6 does not clear itself when IRQ9 fires, and SPUSTAT bit 6 outlives the acknowledge

**After an IRQ, SPUCNT still reads with bit 6 set, SPUSTAT bit 6 is 1. Writing bit 6 to 0 clears SPUSTAT bit 6, but a program that writes it as soon as it sees the flag still reads 1 for 581 to 818 cycles.** SPUSTAT is copied once a sample, and the flag has just come with one copy (finding 55). A write later in the sample waits less.
Extended 2026-12-25: more consoles; the longest time is one sample and the poll's own step.
Sure: 11 units, 49 logs. 30 of 30 logs of the second test kept bit 6.
Noticed by: interrupt handlers: bit 6 has to be written to 0 and then to 1 again.
Evidence: spu-rearm (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×3, 7502 ×1, 9001 ×3, 101 ×1); spu-curvol (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×2, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).
Left out: spu-curvol 7501 ×5 (no voice played any more (finding 33) and no IRQ came).

### 18. IRQ9 by its cause

**An address that is hit raises the IRQ. So does setting the IRQ address, or the enable bit, onto something that is there already. SPUSTAT shows it up to a sample later.** Cycles after the action:

| Action | Cycles | Logs |
|---|---|---|
| Manual write over the IRQ address, counted from the end of the transfer: up at the first look | 48 - 64 | 62 |
| The same, IRQ address 20h bytes past the end | none | 62 |
| Transfer address set onto the IRQ address | 520 - 528 | 2 |
| IRQ address set onto the transfer address | 152 - 896 | 62 |
| IRQ9 enabled, both already equal | 576 - 768 | 59 |
| IRQ address set onto the first half of a playing block | 200 - 880 | 62 |
| Two addresses that differ | none | 62 |

These times were taken by polling SPUSTAT, so up to a sample of them is finding 55's delay. The IRQ address set onto the second half of a block at pitch 0001h fires 10,886,000 cycles later, when the voice gets there. Only the halfword it reads now counts (finding 56).
Extended 2026-12-25: more runs. The groups the old text could not explain are the place of the write in the sample. Corrected 2026-12-25: 24 and 32 cycles are gone from two rows. They were not times. The row had just acknowledged the IRQ of the row before, and SPUSTAT still showed that one (finding 55). Finding 72 times the transfer address without this fault.
Sure: 11 units, 62 logs.
Noticed by: streaming code that moves the IRQ address: moved onto the block being played, it fires at once.
psx-spx: gives the voice, capture, reverb and transfer causes, and no times.
Evidence: spu-irq (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×6, 7501 ×15, 7502 ×1, 9001 ×10, 9001 #2 ×2, 101 ×1).
Left out: the transfer address in 60 logs and the enable in 3, which read the flag of the row before; the row of the second half in one SCPH-7501 log, where the IRQ did not come in the time the test waits.

### 19. An IRQ on a block's start comes 6 source samples before the block is heard

**The IRQ of a block's first half comes 5.9 - 6.1 output samples before the block's first sample is in the ring at pitch 1000h, and 2.9 - 3.1 at 2000h: 6 source samples at both.** The place of the Key On in the two-sample grid moves both together.
Extended 2026-12-25: more runs, same numbers.
Sure: 11 units, 45 logs. 1,080 rows at 2000h, 1,035 at 1000h.
Noticed by: streaming through a looped buffer. Data for the block must be there before that point.
Evidence: spu-lead-phase (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×5, 9001 #2 ×2, 101 ×1).
Left out: the first row of the test: the flag was up at the first look. The test's upload had left the transfer address on the IRQ address, 1040h, and that raises it (finding 18).

### 20. A voice reads 8 samples ahead, one halfword at a time

**A voice reads a data halfword (4 samples) when the sample it plays now is 8 before the first of them. The next block's header is read 8 samples before that block's first sample.** At a Key On it reads the first halfwords at once. Source samples from the first read, with the IRQ on each address in turn:

| IRQ address | 1008h | 1010h | 1018h | 1020h | 1028h |
|---|---|---|---|---|---|
| holds | samples 12 to 15 of block 0 | header of block 1 | samples 12 to 15 of block 1 | header of block 2 | samples 12 to 15 of block 2 |
| pitch 0010h | 4.01 | 20.01 | 32.00 | 48.01 | 60.00 |
| pitch 0100h | 4.28 | 20.22 | 32.17 | 48.17 | 60.17 |

Each number is the sample's place in the stream less 8: 12 - 8, 28 - 8, 40 - 8, 56 - 8, 68 - 8. The table has the middle value of all logs. The logs lie up to 0.13 apart at 0100h. At higher pitches the wait for a whole output sample is added.
Extended 2026-12-25: the same numbers in more runs. The old text saw gaps of 12 and 16; they are the distances between the headers and the halfwords at bytes 8-9.
Sure: 11 units, 46 logs.
Noticed by: a loop end or start flag, and a write into the block that is playing: they act 8 samples earlier than the sound does.
Evidence: spu-decode-ahead (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).
Left out: spu-decode-ahead 7501 ×2 (taken while no voice played (finding 33). At every pitch only the first address raised its IRQ).

### 21. A keyed-off, silent voice still reads sound RAM and raises IRQ9

**Voice 1 keyed off, ENVX 0, IRQ address on block 6 of its eight-block loop: the IRQ comes after 58,878 - 58,890 cycles, on block 2 after 85,178 - 85,241.** Both are counted from the write that sets SPUCNT bit 6. The blocks count from 0. A playing voice armed again 40 samples after its IRQ fires when it comes round to the block again. That is 140,334 - 140,400 cycles after the arming, and a lap (172,032 cycles) after the first IRQ.
Extended 2026-12-25: more runs.
Sure: 11 units, 30 logs.
Noticed by: a game that leaves the IRQ address on a block some idle voice loops over gets interrupts it did not ask for. Real programs park idle voices on a silent loop.
psx-spx: agrees ("all voices are permanently reading data").
Evidence: spu-curvol (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×2, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).
Left out: spu-curvol 7501 ×5 (no voice played any more (finding 33) and no IRQ came); one row of 699 cycles for block 2 on the SCPH-1001. It is not a flag left over: the test waits until that has fallen. Why it came so early is not known.

### 56. An IRQ address fires for as long as the voice reads there: a header for the whole block, a data halfword for four samples

**In every output sample a voice reads two halfwords again: the header of its block (bytes 0-1) and the data halfword it stands on. IRQ9 comes when one of them is the IRQ address.** The address is compared exactly: 1008h is hit by bytes 8-9 of the block at 1000h, not by bytes 10 to 15. So an IRQ that is switched on, or an address that is moved, onto such a place fires at once.

Voice at pitch 0100h (one source sample lasts 16 output samples). The IRQ goes onto the second block of its loop, s output samples after the Key On:

| IRQ address | Fires at once for s from | to | Too late from (no IRQ in the 90 samples the test then watches) |
|---|---|---|---|
| the block's header | 328.8 | 771.4 | 773.8 |
| its bytes 8-9 | 517.9 | 575.8 | 583.0 |

The first lasts 28 source samples, the second 4. Armed earlier, the IRQ waits for the read: the header's at sample 324.0 - 326.0, bytes 8-9 at 516.0 - 518.0. "At once" is 21 - 777 cycles in the first test and 21 - 781 in the second, a wait for the voice's place in the sample.

After a Key On the reads come like this (cycles after the write, pitch 1000h): header 793 - 2,331, bytes 8-9 6,171 - 7,715, the next header 18,461 - 19,993, its bytes 8-9 27,678 - 29,217.
Sure: 6 units, 12 logs. No trial breaks the rule.
Noticed by: a streamer that arms an address in the block that is playing now. An emulator that tests the address only once per block misses it. One that tests the whole block or the whole half fires when the console does not.
psx-spx: "seems to occasionally miss IRQs" for an address in the middle of a block. It has to be armed while those four samples are read or before. Its logic-analyzer section shows the two reads.
Evidence: spu-irqarm (1001 ×1, 5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-irqarm2 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1).
Left out: the trials with a left-over flag of the trial before (one on each of four consoles).

### 22. A mid-block address, armed again after each hit, gives two hits and then none

**pcsx-redux's own probe (nugget) puts the IRQ on 2008h and arms it again after each hit. It gives two hits, the first after 7,463 - 8,304 cycles, the second 2,258 - 2,319 later, and nothing for 0.5 s.** 52 of 53 logs do. One early SCPH-5501 log has 8: four pairs, 12,601,337 cycles apart. That is 586 blocks exactly. The voice had run on past the four blocks that landed, through what sound RAM held behind them, until an end flag sent it back. The same day's second log has two hits.
Extended 2026-12-25: finding 56 explains the two hits. The first is the read. The second is the same halfword, still being read when the IRQ is armed again. The loop does not come by a second time because its end block was never uploaded (finding 1).
Sure: 11 units, 53 logs.
Noticed by: this test.
Evidence: spu-lead (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).
Left out: spu-lead 7501 ×1 (taken while no voice played (finding 33), no hits printed).

### 27. The first IRQ on a voice's start block follows the grid, not the write

**With the IRQ on the start block and the Key On written D cycles after the edge, D plus the cycles from write to IRQ is 2,963 - 3,074 for every D from 96 to 736 in 14 logs. In the other 5 it is 2,200 - 2,313, and from D of about 640 on 3,750 - 3,828.** These are the two classes of finding 23, seen by the IRQ.
Extended 2026-12-25: the old Open is answered. The reads of 800 to 2,000 cycles after a Key On in another test come from writes at no fixed place, and finding 56 has the full range.
Sure: 9 units, 19 logs.
Noticed by: finding 23.
Evidence: spu-kon-touch (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×3, 7502 ×1, 9001 ×3, 101 ×1).

### 72. The IRQ of a transfer address shows after a few CPU cycles at best, after about 250 at worst

**Set the transfer address onto the IRQ address and read I_STAT after n no-ops: with 7 or fewer the bit is never up, from 8 on it can be, and from 36 on it is in 73% of the trials. After 3,000 cycles it always is.** In the other two orders it can be up from 7 on. With the IRQ address set onto the transfer address it is up from 36 on in 82%, and with both there and the enable set last in 77%. A second test times the wait itself: 40 - 249 cycles in 3,600 trials.
Corrected 2026-12-25, the same day: the first text said a sample at worst, and gave the 7 no-ops to this order.
Explanation: the SPU compares the transfer address in some of its RAM turns and not in others.
Sure: 6 units, 18 logs.
Noticed by: a test. A program that polls for it sees nothing odd.
Evidence: spu-irqlat (1001 ×1, 5501 #2 ×1, 7001 ×1, 7502 ×1, 9001 ×1, 101 ×1); spu-irqstat (1001 ×2, 5501 #2 ×2, 7001 ×2, 7502 ×2, 9001 ×2, 101 ×2).

### 73. The capture ring's IRQ is one short look a sample

**With the IRQ on a ring address, only the write itself counts. SPUCNT bit 6 has to be set before it.** The test finds the write's place with one poll a log, good to about 22 cycles, so the borders are counted here from the earliest moment the same log saw an IRQ. Cycles before that moment:

| Console | In time from | Too late up to | Trials |
|---|---|---|---|
| 7001 | 28 | 7 | 120 |
| 7502 | 24 | 0 | 120 |
| 101 | 29 | 8 | 120 |

The three agree on one place, and every trial armed in time got its IRQ.
Corrected 2026-12-25, the same day: the first text of this page said that 46 trials on the SCPH-7502 gave no IRQ. They did. The test prints the IRQ's time less the expected write, and -1 for "none". On that console the poll loop sees the IRQ at +11 or at -1, on the other two at -11 or -21 and at -10 or -22.

Set at any time after the write, from 127 to 3,179 cycles, the IRQ came a full lap later, 393,186 - 393,237 cycles after the write. So a ring is not like a voice's block, where a late arming fires at once (finding 56).
Sure: 3 units, 6 logs.
Noticed by: code that arms the ring's IRQ again in the handler: no second IRQ comes for the same write.
Evidence: spu-capirqen-bc1ea6c4 (7001 ×1, 7502 ×1, 101 ×1); spu-capirqhw-8650a8dd (7001 ×1, 7502 ×1, 101 ×1).


## Reverb

### 64. The reverb's arithmetic, bit for bit

**Every multiplication is cut to a whole number at 14 bits. The products of one stage are added. The sum is halved and limited to 16 bits. The left side is worked out in one 44,100 Hz sample, the right side in the next.** With that, every halfword of the work area is right: 48,000 of 48,000 in four setups on three consoles, and 208,000 of 208,000 in psx-spx's Studio Small preset on all consoles. The first number is four different work areas on three consoles, the second two different areas (finding 35), each read on many logs.

```
P(a,b) = (a * b) >> 14             >> goes toward minus infinity ; [x] = halfword of the work area
neg(v) = 7FFFh if v = -8000h, else -v
clamp  = limit to -8000h ... 7FFFh

one side, once in two samples (written for the left; for the right swap L and R in every name):
  in  = clamp( ( P(tap 1, newest input) + ... + P(tap 39, oldest input) ) >> 1 )
  Ls  = clamp( ( P([dLSAME], vWALL) + P(in, vLIN) ) >> 1 )
  Ld  = clamp( ( P([dRDIFF], vWALL) + P(in, vLIN) ) >> 1 )        the other side's d register
  [mLSAME] = clamp( ( P(Ls, vIIR) + H([mLSAME - 2]) ) >> 1 )
  [mLDIFF] = clamp( ( P(Ld, vIIR) + H([mLDIFF - 2]) ) >> 1 )
     H(old) = P(old, (8000h - vIIR) with bit 0 cleared)           for vIIR = -8000h see finding 66
  C   = P([mLCOMB1], vCOMB1) + P([mLCOMB2], vCOMB2) + P([mLCOMB3], vCOMB3) + P([mLCOMB4], vCOMB4)
                                                                  not halved, not limited yet
  f1  = [mLAPF1 - dAPF1]
  a1  = clamp( ( C + P(f1, neg(vAPF1)) ) >> 1 )                   -> [mLAPF1]
  f2  = [mLAPF2 - dAPF2]
  a2  = clamp( f1 + ( ( P(a1, vAPF1) + P(f2, neg(vAPF2)) ) >> 1 ) )  -> [mLAPF2]
  out = clamp( f2 + ( P(a2, vAPF2) >> 1 ) )
```

The input is the sum of the voices that have reverb on, after their volume, and the CD (finding 65). After a write to mBASE the left side comes first. After both sides are done the address moves on by one halfword, and at the end of RAM it goes back to mBASE. Addresses past the end: finding 63.

The 39 taps, for samples at 44,100 Hz (tap 20 is the middle one; tap 40 - n = tap n):

```
tap  1   3   5     7     9     11    13     15    17     19    20    2 4 6 ... 18
    -1   2  -10   35  -103   266  -616   1332  -2960  10246  16384   0
```

psx-spx's dev text has the same taps. The logs of finding 65 settle them: change any one tap by 1, and at least 11 of 1,080 work-area values no longer fit (four of the five logs; the fifth had quieter music). These are the first five of the seven parts of a log that finding 65 counts: 216 values a part, so 1,080 here and 1,512 a log there.
Sure: 11 units, 55 logs. `out` is not in the work area. It fits psx-spx's formula and is not checked bit for bit.
Noticed by: long reverb tails. A rule that is off by one unit is heard by no one, but the tail ends at another value, and a sample compare fails.
psx-spx: has the formula with a division by 8000h. Its dev text says that the rounding is not known.
Evidence: spu-reverb-edge (7001 ×1, 7502 ×1, 9001 ×1); spu-reverb (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).
Left out: spu-reverb 7501 ×1 (taken while no voice played (finding 33)); spu-reverb 5501 ×2, 7501 ×2 (an early build that did not read its sound data back. Its two logs of one console do not agree (4,000 and 1,682 halfwords that are not 0), so what the reverb was fed is not known); spu-reverb 5501 ×6, 7501 ×2, 9001 ×2 (the test itself printed that its sample read back different, so what the reverb was fed is not known).

### 74. The reverb's rounding, one rule changed at a time

**These are the halfwords of 4,000 that still fit on the SCPH-9001 when one line of finding 64 is changed.** CONTROL is a plain preset, APF and APF1 have the all-pass volumes at -8000h, IIR has vIIR at -8000h.

| Change | CONTROL | APF | APF1 | IIR |
|---|---|---|---|---|
| none | 4,000 | 4,000 | 4,000 | 4,000 |
| each product `>> 15` | 2,274 | 2,261 | 2,275 | 3,945 |
| exact sum, one `>> 15` | 3,924 | 3,919 | 3,937 | 3,958 |
| input filter: each product `>> 15` | 3,967 | 3,958 | 3,966 | 3,596 |
| input filter: exact sum `>> 15` | 3,966 | 3,960 | 3,964 | 3,651 |
| -(-8000h) wraps to -8000h | 4,000 | 3,666 | 3,725 | 4,000 |
| both sides from the same two samples | 3,783 | 3,848 | 3,839 | 3,701 |

In every row the rule of finding 66 for vIIR = -8000h is kept.
Sure: 3 units, 3 logs. The other two consoles give the same count for the exact sum with IIR (3,958), and the same within 2 in every other row.
Noticed by: finding 64.
Evidence: spu-reverb-edge (7001 ×1, 7502 ×1, 9001 ×1).

### 66. vIIR = -8000h and vIIR = 7FFFh, exactly

**The factor of the old value is `(8000h - vIIR)` with its bit 0 cleared.**

- vIIR = 7FFFh (the only odd value tried): the factor is 0, not 1. The line holds the input alone. In 7,488 of 7,488 values it is so (those of the two impulses that are not 0; the test's part with a constant input is not counted here). With a factor of 1 only 6,864 fit.
- vIIR = -8000h: 8000h - vIIR is 10000h, and it acts as a negative number. The new value is `clamp(-Ls - 2 * old)`. Only an old value of -8000h counts as 0. All 4,000 halfwords of the IIR setup fit; with the old value left out 3,454 do.

Sure: 11 units, 55 logs.
Noticed by: presets with vIIR = 7FFFh, and test programs that use the reverb as a delay line.
psx-spx: for -8000h it has "the final result gets negated", also the added old value. The formula gives -Ls + 2 x old, negated Ls - 2 x old. The console does -Ls - 2 x old.
Evidence: spu-reverb-in (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); spu-reverb-edge (7001 ×1, 7502 ×1, 9001 ×1).
Left out: spu-reverb-in 7501 ×1 (taken while no voice played (finding 33)).

### 34. Left and right run on alternate samples, and the input filter shows it

**With only the input stage on, one loud sample leaves the filter's own taps in the work area. The left lines get two peaks of nearly the same size and the right lines one peak, or the other way round when the sample comes one later.** Each side runs the whole filter, psx-spx's 39 taps, over the samples at 44,100 Hz, but only in every second sample. So one loud sample shows every second tap. A voice on a constant block of 4000h, 3FBFh in its ring, settles at C049h with vLIN = vRIN = -8000h.
Corrected 2026-12-25, the same day: the first text said that each side keeps every second tap.

The filter, for four samples FFFFh, 10A5h, 4E7Bh and 106Dh:

```
left lines  : 0001 ffff 0006 ffeb 003f ff5d 017a fcd0 0717 DF26 DF41 0717 fcd0 017a ff5d 003f ffeb 0006 ffff
right lines : 0001 fffd 0009 ffeb 002e ffa3 00d6 fc49 CE6D fc5f 00ce ffa6 002c ffec 0008 fffe 0001
```

Extended 2026-12-25: 7,488 values of this test fit findings 64 and 66. The step number where the peak lands is one later in class B.
Sure: 11 units, 52 logs.
Noticed by: finding 64.
psx-spx: its dev text says the same of an SCPH-1001.
Evidence: spu-reverb-in (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).
Left out: spu-reverb-in 7501 ×1 (taken while no voice played (finding 33)).

### 35. The same reverb gives one of two work areas, by the boot's class

**psx-spx's Studio Small preset, one loud sample, stopped a fixed time later: the work area holds 1,033 non-zero halfwords or 1,031.** Both are the arithmetic of finding 64. Against the voice's sound the reverb starts two 44,100 Hz samples apart in the two: the sound comes 30 samples after the first left step or 32. 27 logs have the first and 25 the second.
Extended 2026-12-25: the cause is now known, and both come out bit for bit.
Sure: 11 units, 52 logs.
Noticed by: a test that compares a checksum of the work area must allow both.
Evidence: spu-reverb (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).
Left out: spu-reverb 7501 ×1 (as in finding 64); spu-reverb 5501 ×2, 7501 ×2 (as in finding 64); spu-reverb 5501 ×6, 7501 ×2, 9001 ×2 (as in finding 64).

### 62. The reverb's four writes of a sample have their places, and each reads the enable bit for itself

**SPUCNT bit 7 is looked at anew at each write.** A write of the enable bit that falls between two of them gives the later one and not the earlier. Cycles after the edge, on the clock of finding 60, each side in its own sample. The bounds are those that all logs allow together:

| Write | From | To |
|---|---|---|
| mSAME | 633 | 640 |
| mDIFF | 657 | 666 |
| mAPF1 | 704 | 712 |
| mAPF2 | 713 | 722 |

An earlier test has the first two at 626 to 633 and 650 to 659. Key On (finding 60) comes about 46 cycles after the last of them.
Sure: 6 units, 15 logs. All 17,280 values fit one place a write. They are the trials in which mBASE is written right before the enable. The 80 trials a log with 700 cycles between the two fit as well: with them it is 23,038 of 23,040, and the last two lie on a bound.
Noticed by: a test. It gives an emulator with a cycle clock the place of the reverb in the sample.
Evidence: spu-latch3-4233e0dd (1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×1, 7502 ×2, 101 ×2); spu-latch2-831d476e (5501 #2 ×2, 7502 ×2, 101 ×2).

### 36. The reverb enable is taken late in the sample

**The first reverb write of a side moves one step later when SPUCNT bit 7 is set more than 469 to 571 cycles after the edge.** In class A runs the test sees it on the left side, in class B on the right.
Corrected 2026-12-25: the place is later. Finding 62 times each store itself and has the first write at 633 cycles or later. This test sees it earlier because its poll sees the edge late (finding 23). One lateness a log, 61 - 113 cycles, puts its Key On on finding 60's place and its reverb write on finding 62's in all 23 class A logs, to within 2 cycles.
Sure: 11 units, 46 logs.
Noticed by: finding 62.
Evidence: spu-latch (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).
Left out: spu-latch 7501 ×1 (taken while no voice played (finding 33)).

### 37. The reverb's address runs and raises IRQ9 whatever SPUCNT bit 7 says

**A 64 KB work area at 70000h, the IRQ address at 78000h: the IRQ comes 24,808,960 - 24,809,920 cycles after it is enabled. The test writes mBASE first, then some 55 other registers, then enables the IRQ. That is one halfword in 1,536 cycles, with the furthest offset of that setup 1D0h bytes ahead.** With bit 7 clear the reverb reads on and the IRQ comes all the same. 6 logs show it: armed again, the IRQ came 50,046,536 - 50,050,960 cycles later. That is a lap of the area (32,768 halfwords, 50,331,648 cycles) less the time the program had used since the last hit. In the other 56 logs this row read the flag of the row before (finding 55) and shows nothing. Finding 63 has a second test with bit 7 clear.
Extended 2026-12-25: more runs. Corrected 2026-12-25: those logs were counted as an IRQ "at once".
Sure: 11 units, 62 logs for the first sentence, 6 logs for bit 7 clear.
Noticed by: a game that sets an IRQ address inside an area where the reverb is parked gets interrupts though the reverb is off.
psx-spx: agrees that reverb accesses raise the IRQ.
Evidence: spu-irq (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×6, 7501 ×15, 7502 ×1, 9001 ×10, 9001 #2 ×2, 101 ×1).

### 63. A reverb offset larger than the work area reaches low sound RAM

**The taps are not kept inside the work area. With mBASE at 7F000h (4 KB) and offsets up to F6B0h bytes, IRQ9 fires at 1008h, far below the area, every 4,096 samples, with the reverb on or off.** At 7F008h, inside the area, it fires at the same rate: one lap of 2,048 halfwords at 2 samples each. With the offsets as most programs found them (nearly all 0) 1008h stayed silent for 13 s in all 22 logs. In 6 logs of the SCPH-1000 and 9001 a program before had left a big preset. There 1008h stayed silent while mBASE stood at FFFEh as found, and fired as soon as the test wrote mBASE = FE00h, with no other reverb register written.
Sure: 8 units, 28 logs.
Noticed by: a program that sets a small area, or mBASE near the top, and leaves a big preset in the registers: with the reverb on it writes into its own samples. A comment in DuckStation's source names a game that does so, Super Hero Sakusen.
The rule: `a = address + offset; if a > 7FFFFh then a = a - 80000h + base; a = a AND 7FFFFh`. So the base is added once, and what is still past the end goes round to address 0. The IRQ's place in the lap of 4,096 samples, counted from the write of mBASE, tells the rules apart (1008h is armed at once; the other two later, so theirs is not the first lap):

| IRQ address | This rule | Going round without the base | Staying inside the area | Console |
|---|---|---|---|---|
| 1008h | 3,296 | 3,696 | never | 3,297 - 3,299 |
| 408h | 224 | 624 | never | 225 - 226 |
| 7F008h | 0 | 0 | 0 | 1 - 3 |

The first two are met by the read at mRAPF1 - dAPF1. Three addresses of one preset (psx-spx's Space Echo) stand behind the rule.
psx-spx: "wrapped within mBASE..7FFFEh when exceeding that region". True for offsets smaller than the area, at the one mBASE tested (7F000h). Its next lines warn that with mBASE at 45000h or lower the wrapping goes wrong and raises stray IRQs. That was not tested here, and the rule above gives no reason for it.
Evidence: spu-mbase (1000 ×2, 1001 ×4, 5501 #2 ×4, 7001 ×4, 7501 #2 ×3, 7502 ×3, 9001 ×4, 101 ×4).
Left out: spu-mbase 1000 ×2, 7501 #2 ×1, 7502 ×1 (an idle voice looped at 1000h and raised the IRQ at 1008h itself); 408h on the consoles whose capture ring was alive, as the ring meets that address first (finding 59).

## CD audio in the SPU

### 65. The CD input: ring first, then the volume, then the reverb

**The CD's sample goes into the ring as it is. The reverb gets `(sample * volume) >> 15`, with the volume (1F801DB0h, 1DB2h) signed. SPUCNT bit 0 clear or bit 2 clear, and the reverb gets nothing.** 7,560 of 7,560 work-area values fit, for volumes positive, negative and at the ends. With bit 0 or bit 2 clear 0 were not 0.
Sure: 4 units, 5 logs.
Noticed by: games that send CD music through the reverb.
psx-spx: gives the bits and the range of the volume, not the rounding.
Evidence: spu-cdmix (1001 ×1, 5501 #2 ×2, 7501 #2 ×1, 7502 ×1).
Left out: spu-cdmix 7001 ×1, 101 ×1 (the disc did not start in these two runs).

### 40. The ring comes before the CD input volume, and the drive's own volume scales what is in it

**1F801DB0h at 4000h instead of 7FFFh leaves the ring as it was (peaks 23,199 and 27,152, the same as at 7FFFh). The drive's matrix volume (1F801802h/1803h) changes it: 40h gives half of 80h.** The peak of finding 38's impulse:

| Matrix volume | Peak, when it is highest | Peak, when it is lowest |
|---|---|---|
| 40h | 13,575 | 11,599 |
| 7Fh | 26,939 | 23,017 |
| 80h | 27,152 | 23,199 |
| 90h | 30,546 | 26,098 |
| A0h | 32,767 | 28,311 |
| C0h | 32,767 | 30,702 |
| FFh | 32,767 | 32,767 |

80h is a factor of 1. Up to 90h the scale is exact. Above, the peak falls short of the factor (at C0h 30,702, not 34,798.5) and stops at 32,767.
The two columns are the places of finding 38, not two kinds of console.
Not in the table: nine parts with a peak of 0, where no sound came (five of the SCPH-1001: 18,900 Hz, 40h, 90h, C0h and the last 80h; three of the SCPH-7501, one of them at 4000h; one of the SCPH-9001), and the part for A0h of one SCPH-7001 log. That one has the sector's first 1,799 samples only: the recording was full before the impulse came.
Extended 2026-12-25: a SCPH-7502 and its two logs.
Sure: 6 units, 13 logs.
Noticed by: games that fade CD music with the drive's volume, and lip sync that reads the ring.
Evidence: cd-xa (1001 ×1, 5501 ×2, 7001 ×2, 7501 ×3, 7502 ×2, 9001 ×3).

### 38. An XA sector with one loud sample rings, in a shape set by the sample's place in a group of six

**The resampler from 37,800 Hz turns every 6 samples into 7. So an impulse can come out in six shapes, by its place in the group, and psx-spx's 25-point table gives them.** Three were seen: the peak is 27,152 at one place, 23,204 or 23,199 at two others. The SCPH-5501, the 7501 and the 9001 gave different ones in different sessions.

With psx-spx's table (the sector taken as 15 with one sample of 28,671) each of the 34 impulse responses fits within 16 (of 32,768) at every one of the 38 output samples compared. A sector at 37,800 Hz plays 4,702 - 4,707 samples, one at 18,900 Hz 9,406 - 9,407.
Corrected 2026-12-25: the old text listed three shapes and asked if they were places in that table. They are.
Sure: 6 units, 13 logs.
Noticed by: a comparison of recorded XA sound sample by sample. For an emulator: use psx-spx's table.
psx-spx: "nearly correct results, but with small rounding errors". Agrees; the size of the error is here.
Explanation: the place depends on where the resampler stands when playback starts.
Evidence: cd-xa (1001 ×1, 5501 ×2, 7001 ×2, 7501 ×3, 7502 ×2, 9001 ×3).
Left out: for the two lengths, five parts that sounded for another length: 1,799 (a peak of 17) and 4,135 samples at 37,800 Hz and 1,372 (a peak of 15) at 18,900 Hz were cut off, as the recording holds 128 halves of the ring and was full; 10,203 and 32,768 begin before the ReadN, with sound of an earlier sector; and nine silent parts.

### 39. How long XA plays, and what ADPBUSY shows

**ADPBUSY (1F801800h bit 2) is up for 3,612,588 - 3,612,753 cycles for one 37,800 Hz sector (4,704 samples x 768 = 3,612,672) and 7,225,223 - 7,225,393 for one at 18,900 Hz. It rises 107,627 - 136,806 cycles before the INT1 of the next data sector, and falls 10,168 - 11,064 cycles before the last sample is written to the ring.** The bit is up for as long as the sector plays, so the first sample must follow the rise by about the same 10,000 cycles.

Twenty silent 37,800 Hz sectors, every other sector on the disc: ADPBUSY stays up 18,063,285 - 18,063,417 cycles. That is five playbacks, not twenty. So a sector that arrives while the one before is still playing is lost.
Extended 2026-12-25: more consoles.
Corrected 2026-12-25, the same day: the start of the sound stood here as 82,888 to 115,802 cycles before that INT1, from cd-xa. That test takes the time of each half of the ring after it has read it out by DMA, which is about 10,000 cycles late.
Sure: 6 units, 20 logs. That a sector is lost is read from the length alone. The place of the first sample is worked out, not timed.
Noticed by: a disc with XA sectors closer together than they play. Games interleave them right.
Evidence: cd-adpbusy (5501 ×1, 7001 ×2, 7501 ×1, 7502 ×2, 9001 ×1); cd-xa (1001 ×1, 5501 ×2, 7001 ×2, 7501 ×3, 7502 ×2, 9001 ×3).
Left out: cd-adpbusy 1001 ×1 (the disc did not read).

## Writing sound RAM by hand

### 1. The FIFO holds 32 halfwords

**33 to 128 halfwords written to 1F801DA8h with the transfer stopped, then manual write: the first 32 land, the rest is lost. Up to 32 land whole.** The stopped case lands 32 for every longer length tried, in 141 trials, and in the other two tests 32 of 64, 32 of 40, 32 of 65 and 32 of 128.
Extended 2026-12-25: more consoles.
Sure: 11 units, 88 logs.
Noticed by: an upload loop with more than 32 halfwords a round.
psx-spx: agrees (1 to 32 halfwords).
Evidence: spu-fifo (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); spu-fifo2 (1000 ×1, 1001 ×4, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 9001 ×4, 101 ×1); spu-fifo3 (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×3, 7502 ×1, 9001 ×3, 101 ×1).

### 2. Halfwords written while manual write is already on wait for the next start

**With SPUCNT in manual write and the last transfer done, 8 or 64 halfwords written to 1F801DA8h land nowhere (0 and 0 of 64). They are kept, through a Stop, too.** A new transfer address and a new start write up to 32 of them there. Writing SPUCNT again with the same manual-write mode also starts it, and goes on at the next address.

| Case | Halfwords that land |
|---|---|
| 8 while on, Stop, start | 8 |
| 40 while on, Stop, start | 32 |
| 32, start, 32 more, SPUCNT written again | 64 in a row |

Extended 2026-12-25: more consoles.
Sure: 11 units, 88 logs.
Noticed by: a program that writes SPUCNT first and the data after it. On a console its data comes one transfer late, or not at all.
psx-spx: gives the order that works (data, then the mode).
Evidence: spu-fifo (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); spu-fifo2 (1000 ×1, 1001 ×4, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 9001 ×4, 101 ×1); spu-fifo3 (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×3, 7502 ×1, 9001 ×3, 101 ×1).

### 3. A second batch written while the first drains is taken in part

**32 halfwords, start, and 32 more as soon as SPUSTAT shows manual write: 37 - 40 land in a row in one test, 45 - 50 in another, where the program is slower. A few later ones land singly. The rest is lost.** The FIFO frees about one place in 24 cycles, and a store that finds it full is dropped.
Extended 2026-12-25: more consoles.
Sure: 11 units, 69 logs. The time a place is from finding 67.
Noticed by: finding 1.
Evidence: spu-fifo (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); spu-fifo2 (1000 ×1, 1001 ×4, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 9001 ×4, 101 ×1).

### 5. SPUSTAT bit 10 (busy) is seen only at SPUSTAT's own refresh

**With the start written at the bit-11 edge, bit 10 is already 0 again when the new mode shows, for up to 16 halfwords. The first length seen busy is 17 - 19.** For those it falls 1,395 - 1,474 cycles after the SPUCNT write. Eight halfwords are always seen busy when the write comes 384 to 576 cycles after the edge, never at 0 to 192 or at 672, and at 288 in 86 of 94 tries.
Extended 2026-12-25: more runs.
Sure: 11 units, 47 logs.
Noticed by: a loop that waits for bit 10 to rise before it waits for it to fall hangs on a short upload. Wait for the mode bits, then for bit 10 = 0.
psx-spx: agrees with that order.
Evidence: spu-busy (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×9, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).

### 67. A DMA read started over a full FIFO

**32 or more halfwords wait in the FIFO, never started. Then SPUCNT goes to DMA read and DMA4 starts within about 1,000 cycles. The read gives the first K halfwords right, repeats the last of them to the end of the 32, and goes on with halfword K.** So the data is late by 32 - K, and nothing is missing. (In two of the 48 late reads it went on with K + 1, and one halfword was missing.) K grows with the wait between the mode and the DMA start, by one in about 24 cycles: 14 - 30 for waits of 546 - 926 cycles. From 1,037 on the read is clean. With 31 or fewer waiting it is always clean. A second read is clean, too. The waiting halfwords are gone from the FIFO: after the reads the test starts manual write at another address, and in 144 rows with something waiting 0 of them came out there. Whether they went to their own address was not read.
Sure: 8 units, 8 logs.
Noticed by: a program that leaves data in the FIFO and reads sound RAM back soon after.
Explanation: the old halfwords leave the FIFO first, one in about 24 cycles, and the DMA starts before that is over.
Evidence: spu-fifo4 (1000 ×1, 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).

### 4. The same with the older tests

**After 32 halfwords queued behind a finished transfer, a DMA read gives 9 - 12 good halfwords in one test and 4 - 6 in another, then the last one again to the end of the 32. Then it goes on with the next halfword (finding 67).** A third test has 9 - 12 the first time. Its second read of the same place is right (32 of 32), so sound RAM is not harmed.
Corrected 2026-12-25: the number is not a property of the case. It is K of finding 67, set by how soon the DMA starts.
Sure: 11 units, 88 logs.
Noticed by: finding 67.
Evidence: spu-fifo2 (1000 ×1, 1001 ×4, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 9001 ×4, 101 ×1); spu-fifo (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); spu-fifo3 (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×3, 7502 ×1, 9001 ×3, 101 ×1).

## Transfer types (1F801DACh)

### 6. Types other than Normal write fewer halfwords, and two groups of consoles pick different ones

**Eight halfwords, 1111h to 8888h, written by hand at 5000h:**

| 1F801DACh | SCPH-1000, 1001, 5000, 5501, 7001 | SCPH-7501, 7502, 9001, 101 |
|---|---|---|
| 0004h (Normal) | 1 to 8 in order | 1 to 8 in order |
| 0006h (Rep2) | 1, 3, 5, 7 in a row | 2, 4, 6, 8 in a row |
| 0008h (Rep4) | 4, 8 | 4, 8 |
| 000Ah (Rep8) | 7 | 8 |
| 000Ch, 000Eh | 8 | 8 |
| 0000h, 0002h | 8 (1000 and 1001: finding 7) | 8 |

So Rep2, Rep4 and Rep8 use up 2, 4 or 8 halfwords for each address.
Extended 2026-12-25: the SCPH-1000 and the SCPH-101 were added. They fall on the two sides as expected.
Sure: 11 units, 55 logs. 31 logs have the first column, 24 the second, and no console has both.
Noticed by: a program that uses the types on purpose. None is known.
Explanation: the split lies between the 7001 and the 7501. The second group's SPU sits in one chip with the CD parts, and by psx-spx's list of boards and chips that begins behind the 7001, too.
psx-spx: lists eight written halfwords for each type (A,A,C,C,E,E,G,G and so on). The values fit for Rep2 on the older consoles. The places do not: A, C, E, G lie in four places in a row.
Evidence: spu-xfer (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×12, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).
Left out: some rows of the SCPH-7001 with stray FFFFh from the unstable DMA read (finding 9).

### 7. SCPH-1000 and 1001: types 0 and 1 write four halfwords apart

**With 0000h the read-back shows 1111h, 2222h, 3333h at +0, +4, +8 halfwords. With 0002h 1111h, 3333h, 5555h.** All other consoles write the last halfword only.
Extended 2026-12-25: the SCPH-1000 does the same as the 1001. Finding 58 shows the captures doing the like.
Sure: 11 units, 55 logs. 7 logs of these two consoles, all alike; 48 logs of the others.
Noticed by: finding 58.
Evidence: spu-xfer (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×12, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

## DMA4

### 8. A DMA write's last halfwords are still on their way when DMA4 is done

**A Stop written k cycles after CHCR bit 24 falls loses the end of a 32-halfword upload.** Halfwords that land:

| k (cycles) | Landed of 32 |
|---|---|
| 0 | 4 - 8 |
| 25 | 4 - 5 |
| 50 | 5 - 6 |
| 100 | 7 - 9 |
| 200 | 12 - 13 |
| 400 | 15 - 16 |
| 800 | 28 - 30 |
| 1,600 | 32 |
| 3,200 | 32 |

SPUSTAT bit 10 is never up after that Stop has shown (1,377 trials). The test looks until 2,000 cycles after the end of the DMA, so at k = 1,600 for less than 400 cycles and at 3,200 once. Between the end of the DMA and the Stop this test does not look.
Extended 2026-12-25: more consoles.
Sure: 11 units, 51 logs.
Noticed by: a sound driver that stops the transfer right after the DMA loses the last bytes of each upload: clicks at the end of samples.
psx-spx: agrees (the last 50 to 60 bytes).
Evidence: spu-dma (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×11, 7502 ×1, 9001 ×7, 9001 #2 ×1, 101 ×1).

### 41. After a DMA write SPUSTAT bits 7 and 9 fall, then rise once. Polling bit 7 alone fails on a short block

**The two bits rise together once the last halfword is written: with 1F801014h at 200931E1h, for a 32-halfword block 1,262 - 1,878 cycles after CHCR bit 24 falls, for 64 1,198 - 1,971, for 128 1,154 - 2,009, by the place in the sample.** At 220931E1h it is 1,218 - 1,953 for 32 halfwords. Before that they must have fallen, and on a block this short that may not have happened yet when CHCR is done: the bits are still 1 from the start. A program that then sees bit 7 = 1 and stops lands 0 - 7 of 32 halfwords. That was 74 of 104 trials. In the other 30 the bit was seen to rise and all 32 landed. With 128 halfwords all land at every phase.
So: after a DMA write wait for bit 7 to be 0, or for 2,100 cycles if it never is, then for bit 7 = 1.
Extended 2026-12-25: was one unit; the others do the same.
Sure: 7 units, 13 logs.
Noticed by: finding 8.
psx-spx: its dev text gives 1,400 to 1,700 cycles, and that polling bit 7 after CHCR "keeps every byte". Not for a block of 32 halfwords.
Evidence: spu-statx-tail (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).

### 11. SPUSTAT bit 9 is the DMA-write request, bit 8 the DMA-read request

**Switch to DMA write: bits 9 and 7 come up together with the mode bits, 120 - 784 cycles after the SPUCNT write. Switch to DMA read: first the mode bits alone, 56 - 840 cycles after the write. Bits 8 and 7 rise together one or two updates of SPUSTAT later: at the first update that comes about 1,150 cycles or more after the write.** SPUSTAT is updated once in 768 cycles (finding 12).
spu-xfer has the order of the bits in 50 of 50 logs for the write and 42 of 42 for the read. It cannot time bits 8 and 7 on a read: it prints in between and looks again 15,872 - 32,552 cycles later. spu-readstart times them. It sets DMA read, waits, looks at SPUSTAT once and starts DMA4, at another moment in each trial:

| Build | Trials | Both bits up | Both down | One without the other | The rule fits |
|---|---|---|---|---|---|
| spu-readstart-4f48f687 | 2,160 | 321 | 1,839 | 0 | 2,144 |
| spu-readstart-52d9bfa4 | 2,160 | 310 | 1,850 | 0 | 2,140 |
| spu-readstart-aad50583 | 2,160 | 0 | 2,160 | 0 | 2,160 |

The third build never looks later than 1,566 cycles after the write. The soonest look that found them up came 1,228 cycles after the write, the latest that found them down was that one. The rule fits 6,444 of 6,480 trials. In the other 36 the look lies within 29 cycles of an update, too close to say which side it is on. "One update after the mode bits" is not enough: of the looks 800 cycles or more after the mode was seen, 244 still found them down. The 1,150 is good to about 60 cycles.
Explanation: the bits wait for the read FIFO to hold its 32 halfwords, which is what DMA4 waits for, too. When the first block of these reads has to wait, it is over 997 to 1,367 cycles after the write. These trials cannot tell "FIFO full" from a fixed time.
Extended 2026-12-25: more runs, and the moment on a read, which was not known.
Sure: 11 units, 80 logs in all. The moment on a read has 6 units (SCPH-1001, 5501 #2, 7001, 7501, 7502, 101) and 27 logs, all of one day. What the bits do between the blocks of a running read was not looked at.
Noticed by: a program that waits for the request bit before it starts DMA4.
psx-spx: has the names of bits 8 and 9 the wrong way round in its table.
Evidence: spu-xfer (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×6, 7501 ×11, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); spu-readstart-4f48f687 (1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×1, 7502 ×2, 101 ×2); spu-readstart-52d9bfa4 (1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×1, 7502 ×2, 101 ×2); spu-readstart-aad50583 (1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×1, 7502 ×2, 101 ×2).
Left out: spu-xfer 5501 ×1, 7501 ×1 (both of their first changes were bit 11); the logs whose first change was bit 11: the test prints then and looks again too late (5 for the write, 13 for the read).

### 9. With 1F801014h bits 24-27 = 0 a DMA read of sound RAM is unstable

**At 200931E1h (the BIOS's value) every block starts with an FFFFh that is not in sound RAM, everything moves back by one, and the last halfword of the 32 is lost. Now and then one more halfword reads FFFFh. At 220931E1h the read is clean.** 51 of 153 reads of two blocks (64 halfwords) had such extra ones, 2 at the most. Three halfwords in the 612 blocks of this test read F7FFh, D7FFh (SCPH-1000) and F7FBh (1001): an FFFFh with one or two bits missing.
With blocks of 17 words nothing is lost at 200931E1h: FFFFh, the 32 halfwords, the last one once more. At 220931E1h each block gives its 32 halfwords and the last one twice more.
Corrected 2026-12-25, the same day: F7FFh does not begin a block, and the sentence on 17 words held for 220931E1h only.
Extended 2026-12-25: more consoles; finding 68 has the other sizes and settings.
Sure: 11 units, 51 logs.
Noticed by: a program that reads sound RAM back without setting 1F801014h.
psx-spx: agrees.
Evidence: spu-dma (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×11, 7502 ×1, 9001 ×7, 9001 #2 ×1, 101 ×1).

### 68. DMA reads by block size and by 1F801014h

**The SPU gives each block 32 halfwords at the most, from the block's own address. A longer block gets halfword 31 again and again, and the next block goes on 32 halfwords further. A shorter block simply takes its share.** Block sizes from 1 to 64 words were tried.

| 1F801014h bits 24-27 | What the read gives |
|---|---|
| 0 | each block begins with an extra FFFFh and loses one halfword at its end; stray wrong halfwords besides, up to 5 in the 96 printed. Most are FFFFh, or FFFFh with a few bits missing, such as F7FFh. On the SCPH-9001 31 of 48 are not FFFFh, B309h 21 times. On the SCPH-1000's second run 8 of 12 are far from it, such as 9049h |
| 1 | clean on the SCPH-101, 7501 #2, 7502 and 9001 (120 of 120 rows). On the SCPH-1000 and 1001 the same as with 0. On the SCPH-7001 the same, too, but the extra halfword is mostly 10FFh or 11FFh: its low byte is FFh, its high byte varies. On the SCPH-5501 #2 the same shift by one, with data mixed out of neighbouring halfwords |
| 2, 3, 4, 6, 8, 12, 15 | clean on all (2,730 rows, 0 wrong halfwords) |

Corrected 2026-12-25, the same day: 10FFh stood here as 00FFh. The log prints 1000h to 10FFh by the last two digits only.
Extended 2026-12-25, the same evening: five more logs (SCPH-1000, 1001, 5501 #2 and two of the 7001). They say the same of every setting, but have more kinds of strays.
Sure: 8 units, 13 logs. The four consoles that are clean with 1 have one log each.
Noticed by: a program that sets the bits to 1.
psx-spx: "MUST be nonzero". On half the consoles 1 is not enough: use 2.
Evidence: spu-dmaread3 (1000 ×2, 1001 ×2, 5501 #2 ×2, 7001 ×3, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).

### 69. How long DMA4 takes for a block

**In a long transfer a halfword takes about 34.7 cycles at 200931E1h (1,109 / 32). Cycles from block to block, the mean of blocks 5 to 32, lowest and highest log:**

| Block | Read, 200931E1h | Read, 220931E1h | Write, 200931E1h | Write, 220931E1h |
|---|---|---|---|---|
| 16 words | 1,109 - 1,110 | 1,152 - 1,154 | 1,109 - 1,110 | 1,153 - 1,155 |
| 8 words | 576 - 577 | 597 - 599 | 548 - 572 | 597 - 598 |
| 4 words | 287 - 289 | 307 - 309 | 288 | 287 - 307 |

Single steps are not that even: at 200931E1h and 220931E1h together 949 - 1,412 cycles for 16 words, 374 - 731 for 8 and 177 - 473 for 4 on reads, and nearly the same on writes (931 - 1,425, 359 - 729, 176 - 459).

The first block of a write goes into the empty FIFO as fast as the bus gives it: 4 cycles a word at 200931E1h, 8 at 220931E1h. The test sees blocks of 4, 8 and 16 words over after 73, 89 and 121 cycles, at 220931E1h after 89, 121 and 185 (middle values). 57 of these are the test's own code. In finding 10 that code takes 22, and the same words give the 86 and 150 cycles there. The first block of a read is as quick once the SPU has filled the FIFO: 16 words at 200931E1h take 115 - 155 when DMA4 starts 1,200 cycles or more after SPUCNT was set to DMA read. When it starts sooner the block can wait for the data, up to 696 cycles in 43 such trials. The latest start with such a wait was 1,086 cycles after the mode.
Corrected 2026-12-25, the same day: the table was headed as if it held single steps, and the wait of a read's first block stood here as if every read had it.
Sure: 6 units, 18 logs.
Noticed by: loading times; how long the CPU stands still beside DMA4.
Evidence: spu-readtime-c891b5e5 (1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×1, 7502 ×2, 101 ×2); spu-writetime-7736fb78 (1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×1, 7502 ×2, 101 ×2).

### 10. DMA4 rates seen from a polling CPU

**Cycles until CHCR shows a DMA write of n blocks done, 16 words a block, with 16 ALU operations between looks:**

| 1F801014h | 1 block | 4 | 16 | 64 |
|---|---|---|---|---|
| 200931E1h | 86 - 95 | 3,319 - 3,382 | 16,556 - 16,582 | 69,956 - 70,042 |
| 220931E1h, left by the test before | 150 | 3,592 - 3,616 | 17,470 - 17,500 | 72,766 - 72,796 |

One block is done at the first look: its 16 words fit into the empty FIFO and take 4 cycles each at 200931E1h, 8 at 220931E1h (finding 69). The rest of those numbers is the test's own code.
A write of 2,048 words with the CPU spinning ends after 140,792 to 140,976 cycles. Each test sees the end only to one look, 272 - 704 cycles. Within that, loads, stores and arithmetic beside the DMA do not move it: 0 of 630 rows lie outside. SPUSTAT reads make it later. In 23 of 45 logs that is certain, by 136 cycles or more, and it is 864 at the most.
Corrected 2026-12-25, the same day: the first text gave the size of a look as a move of the end.
Extended 2026-12-25: more consoles. The second row's setting is now certain: finding 69 has the same rate with the register set by the test.
Sure: 11 units, 97 logs. The table's second row is 5 logs.
Noticed by: finding 69.
Evidence: dma-rates (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×11, 7502 ×1, 9001 ×7, 9001 #2 ×1, 101 ×1); dma-arb (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×5, 9001 #2 ×2, 101 ×1).
Left out: dma-rates 5501 ×1 (the console did not answer, so the program never ran).

## Reading and writing the registers

### 12. SPUSTAT is refreshed once a sample

**A SPUCNT write shows in SPUSTAT bits 5-0 at the next refresh, never sooner.** Written D cycles after the bit-11 edge, cycles until it shows:

| D | Cycles |
|---|---|
| 0 | 606 - 699 |
| 96 | 608 - 693 |
| 192 | 534 - 549 |
| 288 | 377 - 467 |
| 384 | 303 - 390 |
| 480 | 226 - 309 |
| 576 | 149 - 154 |
| 672 | 765 - 862 |

The table is the part of the test that tries every D. The same logs write at D = 0 in two more parts, and with those the first number is 600 - 737. Bit 11 itself changes at a refresh. So does bit 6 (finding 55).
Extended 2026-12-25: more runs, wider by a few cycles.
Sure: 11 units, 47 logs.
Noticed by: a program that writes SPUCNT and reads SPUSTAT once, without a loop. An emulator that copies the bits at once hides such a fault.
psx-spx: "applied a bit delayed". This is how much.
Evidence: spu-busy (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×9, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).

### 14. After an SPU register read the next one waits 21 cycles, and 19 instructions run for free meanwhile

**Per loop pass, over the empty loop: SPUSTAT 18.94, SPUCNT 18.95, a voice volume 18.92 cycles. Up to 16 no-ops behind the read add nothing (19.11 at 16), each one more adds a cycle. Two reads in a row cost 39.99.** That is 1F801014h = 200931E1h.
The loop's own 3 instructions run behind the read, too. So the whole pass is the number to use: 22 cycles with 3 to 19 instructions behind the read, 23 with 20, 37 with 34, and 43 with two reads.
Corrected 2026-12-25, the same day: the title said 19 cycles and 16 instructions. That leaves out the loop.
Extended 2026-12-25: more consoles. All agree to 0.08 cycles.
Sure: 11 units, 17 logs.
Noticed by: cycle-timed code that polls SPUSTAT.
Explanation: the CPU goes on while the bus waits for the SPU, as long as nothing needs the value.
Evidence: spu-read-grid (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×1, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

## Where a register write takes effect

Places in the sample, in cycles after the edge, all on the clock that Conventions defines. A sample has 768.

| What | Place | Finding |
|---|---|---|
| Key On | 759 to 764, every second sample | 60 |
| Key Off | 770 to 775, every second sample | 60 |
| Repeat address, after a Key On | lost up to 5 samples before the first sound, later it stays | 43 |
| Reverb enable (SPUCNT bit 7) | before each of the reverb's writes, 633 to 722 | 62 |
| SPUCNT bits 5-0 into SPUSTAT | next refresh | 12 |
| IRQ enable or IRQ address onto a halfword a voice is reading | at the voice's place in the sample | 54, 56 |
| IRQ enable for a capture ring | only before the ring's write | 73 |
| Fixed volume into 1E00h and up | two samples at the latest | 16 |
| Current level, ENVX | at once, and the sweep or envelope goes on from it | 17 |
| Noise bit | not known | 51 |
| Another SPU store in front | about 8 cycles later each | 60 |


## Open

- **The slow rates past 6000h** (finding 48). Rates 60h to 77h stood still for the 512 samples read, as the rule says. A test that waits through a whole period (up to 32,768 samples) would show their step.
- **The second dead state of the capture ring** (finding 59). The SCPH-1000 after a hold of 0000h, and a SCPH-1001 as a test found it, had lost the ring's IRQ in a way that eight and nine Rep8 samples in a row did not cure. One sample of 0002h and one of Rep8 did on the first, four of 0002h and five of Rep8 on the second. The rule for it is not known. Ruled out: 1 to 9 samples of Rep8 alone do not end it, and the IRQ has not moved to 10F8h or 20F8h, where holds of the other types write (spu-capfrac3).
- **What moves the ring's fraction on a console nobody touched.** Four of ten consoles were dead on 2026-11-25 (finding 59). The source of spu-capfrac names the likely cause: spu-capstep, which holds the Rep types, had run on eight of the ten the day before. The four dead ones had not been restarted since, the others had. How the ring stands right after power-on was not looked at. A run there, several times, would tell. Ruled out: the model (the two SCPH-1001 stood on opposite sides), every register that can be read (spu-regdump), the CD and external input bits, the CD volume, mute and the reverb (spu-capring4 tried each).
- **What stopped the SCPH-7501's voices** (finding 33). The same writes after a power-on, ten times on the same unit, would show if it is a draw at boot. Ruled out: the value (writing back the register's own value did it, too), the other unnamed registers (it was already dead when they were written) and the model.
- **The reverb's output to the speaker** (finding 64): the last stage and the filter back to 44,100 Hz are not in RAM. psx-spx's dev text has a recording of the digital signal between the SPU and the converter of a SCPH-1001. From it, it gives the two filters together a delay of 38 samples, and 1 to 2 LSB for the left and right side taking turns. What stays open there is the exact rounding: its best fit is still about 24 LSB off on a channel that is mostly reverb. Such a recording with finding 64's sums put in would settle it. Ruled out: finding it in sound RAM or in a register. Neither holds it.
- **The one ENVX write that was lost** on the SCPH-7001 (finding 17). The same test again, some hundred times, would show if it comes back.
- **How long a repeat address written by hand holds** (finding 43). A sound that meets a loop-start flag in every round would show if the second round changes it.
- **When a voice takes its noise bit** (finding 51). spu-noise tried, but its limit for "noise" lay above the plain sound, so its rows say nothing. The same test with the voice at ENVX 7FFFh, or with a limit that fits the level, would find the place.
- **The second audio input** (1F801DB4h, SPUCNT bits 1 and 3) was not fed with anything.
- **Rounding of the voice volume, the main volume and the final sum.** They come after the capture buffers. Only the part that goes to the reverb (volume 3FFFh) was compared.
- **SPUSTAT bits 7 and 8 between the blocks of a running DMA read** (finding 11). The test looks once, before the DMA starts. Looks at scattered times during a long read would show if the bits fall while the FIFO fills again. Not ruled out for the switch itself: a fixed time in place of "FIFO full".
- **DMA read with 1F801014h bits 24-27 = 1** (finding 68): why half of the consoles read it right. Ruled out: the block size (1 to 64 words fail alike).
- **1F801DA0h**: what its bits do.


### SPU tests in the public checkout that this page does not use

Their logs are there for anyone who wants them. They were not scored against this page.

| Tests | What they look at | Why they are not used |
|---|---|---|
| redux-spu, redux-spuenvx (and its d4 to d48 builds), redux-spu-dbuf | PCSX-Redux's own tests, run on these consoles | they print passes against their own recordings; several depend on where the program starts in the sample |
| spu_memory-transfer | a pass / fail list for transfers | findings 1 to 11 have the numbers |
| spu-path, spu-health, spu-read-trace, cd-spunup | is the ring alive, how is a register read timed, how does the drive start | checks of other tests; no rule of their own |
| spu-wqread, spu-wqland, spu-wkick2 and their parts, spu-fresh, bus-cutspu, bus-freshspu | how the CPU's store queue meets SPU stores and reads | the CPU's bus, not the SPU |
| spu-unststamp2 to 13, spu-readback, dma-coldstart and their parts | which halfword goes bad in finding 9 | mostly one SCPH-7001; no finished rule |
| spu-dmaread, spu-dmaread2, spu-writetail, spu-readtime-8f970a64 | the time of each single halfword of a DMA | finer than finding 69; no finished rule |
| spu-envphase-move to move3, spu-xfermove, spu-fillhold2 to 5, spu-rulerdump | the edges of a hold of a transfer type | follow-ups of findings 57 to 59 |
| spu-late, spu-latch3-15e7c996, spu-envrows | earlier or other forms of the tests of findings 56, 62 and 47 | the later form is used |
| spu-capirqad | the IRQ address moved onto the ring's write | the IRQ flag was already up from the ring's last pass, so it shows nothing |
| cd-da-capture, cd-xa-switch and its builds | CD music in the ring; switching between XA channels | recordings of a music disc; the CD chapter |

## Against other emulators

What two emulators do differently from the consoles, read in their source, **by reading, not run**. Only points that stand in one place of the source and that software could notice.

### A1. PCSX-Redux

**Commit bcf5b3ea403926dd17688ab152bd28d552cd4efc, `src/spu`.** Its interpolation, decoder rounding, the noise's pattern of moves, the fast rates 78h to 7Eh past 6000h, the address rule of finding 63, Key On and Key Off grid, repeat-address rule, reverb arithmetic with alternating sides, one-shot end and the shared envelope counter already follow the consoles as described here. What differs:

| Where | What it does | Consoles |
|---|---|---|
| `registers.cc`, the write of 1F801DA8h | puts each halfword into sound RAM at once, in any transfer mode, with no FIFO | findings 1, 2, 3 |
| `registers.cc`, voice start and repeat address | clears the low 4 bits, so an odd start address plays the block from its beginning | finding 70 |
| the voice reader, end block without repeat | ends the voice also when it is in noise mode | finding 51 |
| `adsr.cc`, Sustain and Release | sets a level below 0 to 0 in the same sample | finding 48 |
| SPUSTAT | the mode bits show at once | finding 12 |
| 1F801DACh | the value is kept, the transfer types have no effect | findings 6, 57 |

### A2. DuckStation

**Commit b09d761f37907686ed7598c05eefd361e4cc29f0, `src/core/spu.cpp`.** Its interpolation rounding, the border at 6000h, the end of Decay, the noise's pattern of moves, the address rule of finding 63, noise voices past an end flag and the step limit 3FFFh agree with the consoles. What differs:

| Where | What it does | Consoles |
|---|---|---|
| ADPCM block decode | shifts each filter product by 6; shifts 13 to 15 act like shift 9 | finding 44 |
| `VolumeEnvelope`, on each new phase | restarts the envelope's counter | finding 47 |
| Key On | sets the two old decoder samples to 0 | finding 53 |
| voice sample, end block without repeat | goes silent once the newest sample leaves the block | finding 52 |
| voice start address | odd addresses are rounded down | finding 70 |
| pitch modulation | uses the modulator with its bit 0 | finding 49 |
| a write to 1E00h to 1E5Fh (a voice's current volume) | is ignored | finding 17 |
| a write to 1DB8h or 1DBAh with a fixed main volume | stays | finding 17: gone after one sample |
| SPUSTAT bit 10 | never rises for a manual write | finding 5 |
| volume envelope | limits a falling level at 0 in the same sample | finding 48 |
| volume envelope, exponential increase from 6000h on | stands still at every rate from 64h on | finding 48: 78h to 7Eh are fast. At 64h to 77h it should step once in 32,768 samples. No log shows such a step |
| reverb | the input filter's sum is exact and shifted once by 15; both sides are worked out from the same input sample | findings 64, 34 |
| IRQ address or enable set late (`CheckForLateRAMIRQs`) | fires for either half of the block a voice plays, at any time in it | finding 56 |
| 1F801DACh | the value is kept, the transfer types have no effect | findings 6, 57 |
| reverb, vIIR = 7FFFh | the old value counts with a factor of 1, not 0 | finding 66 |
| reverb reads and writes | raise no IRQ | finding 37 |
| the write of 1F801DA8h | reaches sound RAM at once, in any transfer mode | findings 1, 2, 3 |
| SPUSTAT | the mode bits show at once | finding 12 |

## What cost us the most time

Wrong turns that took days or weeks. They are here so that nobody has to take them again.

**An IRQ that half of the consoles did not have.** IRQ9 on a capture ring came every 512 samples on six consoles and never on the other four. Each console kept to its side in every run, so it looked like two kinds of chip. But the two SCPH-1001 stood on opposite sides, and no register told the groups apart (spu-capring4, spu-regdump). Then Rep8 was held for one sample at a time, and the SCPH-101 came alive after 7 of them, the SCPH-7001 after 6 (spu-capfrac2). The ring counts in eighths of a step, and an earlier test had left a fraction behind. (Finding 59)

**A Key On that was one sample off, by console, as we thought.** A voice starts at ring index 8 or at 9, and at first each console seemed to have its own. More runs of spu-latch then gave both on most of them. Nothing moved it but another value in 1F801DACh for a moment (spu-phase), so we took that to shift the SPU's two-sample grid. It is the other way round: the hold moves the ring, and all our tests had read the grid against the ring (spu-capstep). (Findings 23, 24, 57 and 61)

**An IRQ flag that was the last trial's.** One row of spu-irq sets the transfer address onto the IRQ address and saw SPUSTAT bit 6 after 24 or 32 cycles, in 60 of 62 logs. So we thought that a transfer's flag shows at once, and a voice's late. The row had read the flag of the row before it. SPUSTAT goes on showing an acknowledged IRQ for up to a sample (spu-irqstale). Time an IRQ with I_STAT bit 9, not with SPUSTAT. It is easy to fall for twice: the first text of this page still had those values in its table of times, and took 56 more of them for a reverb that is hit at once. (Findings 55, 18 and 37)

**A "none" that was a time.** spu-capirqen prints the IRQ's time less the expected one, and -1 for "none". On one console the poll loop saw the IRQ exactly one cycle before the expected moment, 46 times in 120, and we wrote down 46 lost IRQs. A test should print a word for "none". (Finding 73)

**A result from sound data that was not there.** In the first runs of spu-regs a repeat address written 4 samples after the Key On won on the SCPH-7501, and gave silence or odd levels on two other consoles. That looked like a difference between models. But the test had stopped its upload when DMA4 said done, with most of the last 32 halfwords still in the FIFO, and the voice played whatever was in that RAM. The control row, with nothing written, was wrong in the same way, and that gave it away. With a wait before the stop, either result comes at 4 samples, on most consoles. (Findings 8, 28 and 41)

**A noise rule that fitted every row and was wrong.** We gave each row of spu-noise its own start value for the counter, and found a table of ticks that fitted all of them. A free value for each row can hide a wrong rule. It had step 1 move the register on ticks 1, 3, 4, 5 and 7 of 8, where the consoles do it on 1, 2, 3, 5 and 7. The other three steps were right. With a start value of its own a row hides that, as both patterns are the same one shifted. With one value a log the wrong table fits only 25 - 28 of 32 rows, and the right one fits all. A second reader found it, on the day this page was first written. (Finding 50)

**Envelopes counted from the wrong moment.** We counted each phase's steps from the start of the phase. Fast rates fit that way, as they step in every sample or nearly so. spu-envring then ran every attack, decay, sustain and release setting, and only a counter that never restarts fits all 464 rows. (Finding 47)

**A decoder that is right for most sounds.** The usual formula adds the two products of the filter, adds 32 and shifts once by 6. It is wrong by a little, and no other single shift is right. 428 of 1,024 random voices come out the same all the same. The products are cut one by one (spu-adpcm, fuzz-spu). A second fault hid behind this one: a Key On keeps the voice's two old samples, so the first samples of a sound were off even with the right formula (spu-konhist). (Findings 44 and 53)

**Two clocks for one edge.** Two tests put the Key On at different places in the sample, about 21 cycles apart. Both were right. One read Timer 2 before the SPUSTAT read that shows the edge, the other after it. A place inside a sample means nothing without the order of the reads that timed it. (Finding 60)

**What the last program left.** With the IRQ address at 1008h, spu-mbase got an IRQ in 10 of 32 logs that the other 22 did not have. It was not the consoles. In 4 of them the IRQ came with nothing else written: a program before had left a silent voice that still looped at 1000h. In the other 6 it came when the test wrote mBASE: a program before had left a big reverb preset. mBASE, the reverb registers, 1F801DACh, the IRQ address and all 24 voices have to be set by the test itself. (Findings 21, 63 and 71)


