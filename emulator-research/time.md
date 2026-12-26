# Timers, interrupts and the screen's timing

How long a line and a frame last in CPU cycles, on which console; what the display range does to HBlank and VBlank; and what the three timers count, stop and lose. Everything here was measured on real consoles with test programs. What an access to a timer costs is in [the CPU chapter](cpu.md) (findings 21, 35 and 39 there), and so is how many instructions still run before an interrupt is taken (63). How the picture slows drawing down is in [the graphics chapter](gpu.md), DICR in [the DMA chapter](dma.md), the SPU's interrupt in [the sound chapter](spu.md).

Each finding names its tests (`hwtests/<name>`; `timers_timers` is `timers` from [ps1-tests](https://github.com/JaCzekanski/ps1-tests) by Jakub Czekański) and its logs (`consoles/<model>/<session>/<name>-...txt`). Findings 3 to 9 and 48 were on the graphics page of 2026-11-19, 44, 45 and 51 on the CPU page; 52 and higher are new. A line that starts with "Corrected" or "Extended" says what changed against the old page. A line "Left out" names public logs of the same test that a finding does not use, and why.

`time.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `node check.js time` opens the logs again and checks every number. Small programs in the folder `time/` hold rules as code: `togg.js` (findings 9 and 55), `relay.js` (finding 52), and `textrules.js`: the rules of findings 3, 5, 6, 48, 54, 55, 56, 57, 58, 59, 61 and 62 programmed again from this page's sentences, to see whether they are enough.

**Who checked what.** An AI wrote this chapter from the logs and the tests' sources. **Two more AIs, one for each half, then read it against the logs, without having seen how it was made. They found a real fault in 13 of the 25 findings and wording to mend in others.** The largest was finding 55, whose rule was wrong at some widths. The writer checked each point in the logs before changing the text; the findings say what changed. The two then read the corrected text and named what was still wrong; that is mended too. After that finding 59 was rewritten from four new tests, with rule 10. One of the two read that again and found two sentences to mend. **At the end a further AI, which had never seen the chapter, checked every place that had been changed last against the logs and found no fault.** Two small things it couldn't check: the simulation in finding 9 and the fitted figures in finding 63. **No human has checked any of it.** Expect more faults, mostly in what a number is called or how far a sentence reaches. `check.js` checks every number by machine, but it can't judge a sentence.

## What an emulator should do

1. **Run the video clock at 65/41 of the CPU's** (53.69 MHz) for an NTSC console, and at 432/275 for the PAL one. A line is 3,412.5 video clocks in NTSC mode and 3,405 in PAL mode, on every console. (3, 5)
2. **Make all lines alike,** 263 a frame in NTSC and 314 in PAL. No line alternates between two lengths. (3, 4, 5)
3. **In 480i give the fields 263 and 262 lines,** 313 and 312 in PAL. (6)
4. **Don't give a model a frame length to the hundredth of a cycle** if it has two crystals. Two units of a model differ, and one of ours runs 26 millionths off. (52)
5. **HBlank is what lies outside GP1(06h)'s range.** The range begins on a whole dot, and its width in dots goes to (w + 2) AND NOT 3; a single dot counts as 4. Both edges come 5 dots behind X1 and X2, 4 on the old GPU. Timer 1 ticks where the range ends, Timer 0's sync edges are both ends. An empty range, or an end behind the line's end, gives no tick at all. (55, 61, 62)
6. **Let GPUSTAT bit 31 change with the line's end,** 1.5 video clocks before it, at every width and on every GPU. (9, 55)
7. **VBlank is a latch:** it begins on the line Y2, ends on the line Y1, and only those two lines matter. IRQ0 comes when it begins. (54)
8. **GP1(00h) restarts the picture:** the next VBlank is 257 lines away, and one is raised at once if the picture was being shown. (48)
9. **Timer 1's sync modes follow that VBlank latch,** at once on the system clock, a tick late on the HBlank clock, where a few ticks are lost at VBlank's end. (57, 58)
10. **For an SCPH-1000 or 1001 with the old CPU, take the sync bits of a MODE write only if the clock the timer is on ticks within some 2 cycles of the write.** From the system clock they are always taken. While Timer 1 counts HBlanks they are taken at the tick only, or outside HBlank if the write selects the system clock; else the old ones stay at work. Timer 0 on dots and Timer 2 on the clock / 8 do the same with their ticks as long as they stay on that clock. On the way to the system clock they keep the old bits only for a part of each tick: 3.3 of 8 cycles on the clock / 8, about 1.5 of 6.3 at 256 wide, 0.8 of 5.0 at 320, 0.8 of 4.4 at 368, 0.2 of 3.2 at 512, never at 640. In mode 1 on HBlanks let the count reach 262. (59)
11. **Count whole dots a line on Timer 0:** 341, 426, 487, 682, 853 in NTSC, 340, 426, 486, 681, 851 in PAL. (8)
12. **A write to Timer 1 behind the tick waits for the next line's tick.** (56)
13. **Let Timer 2's divider by 8 run on through every write.** With reset at target a lap on it is exactly 8 x target, on the system clock target + 2. (44, 51)
14. **A counter written above its target runs on to FFFFh.** The wrap raises an interrupt only with MODE bit 5. (64)
15. **Leave one thing out, or do it well:** a read that meets a tick of the HBlank or dot clock can come out too low on consoles, a mix of the old and new number's bits. Software that compares two reads was written for that. (60)

## Contents

- **What an emulator should do**
- **Conventions**
- **The screen: how long a line and a frame are**
  - 3: An NTSC line is 3,412.5 video clocks, 2,152.5 cycles, and a frame 263 of them
  - 52: How far each console's crystal is off
  - 4: All NTSC lines are equally long
  - 5: PAL mode: 3,405 video clocks a line, 314 lines, at whatever video clock the console has
  - 6: In 480i the two fields have 263 and 262 lines, in PAL 313 and 312
  - 7: An SCPH-5000 and one SCPH-1001 have no picture timing in PAL mode
  - 8: Timer 0 counts whole dots, the same number on every line
  - 45: Dots against cycles: 0.198 a cycle, or 0.196 on the PAL console
- **The screen: bits, ranges and VBlank**
  - 9: GPUSTAT bit 31 is the lowest bit of the VRAM line being shown
  - 53: The field bit, GPUSTAT bit 13, changes with the field's last line, and the old GPU doesn't have it
  - 55: Timer 1 ticks where the display range ends, counted in steps of 4 dots, and bit 31 changes with the line's end
  - 54: VBlank begins on the line Y2 and ends on the line Y1
  - 48: GP1(00h) restarts the picture's timing, down and across
- **The timers: sync modes**
  - 57: Timer 1's sync modes on the system clock follow VBlank
  - 58: When Timer 1 counts HBlanks it sees VBlank a tick late, and loses ticks at its end
  - 59: With the old CPU a MODE write can leave the sync bits as they were, and Timer 1's mode 1 counts one further
  - 61: Paused in HBlank, Timer 0 counts the display range, less one cycle
  - 62: Where Timer 0's sync edges are
- **The timers: counting, writing, reading**
  - 56: A write to Timer 1 behind the tick waits for the next line's
  - 60: A read of a timer can come out too low while the timer counts HBlanks or dots
  - 63: On the dot clock a written counter starts as on the system clock, about a cycle later
  - 44: Timer 2's divider by 8 runs on through every write
  - 51: With reset at target a lap is 8T on the system clock / 8, T + 2 on the system clock
  - 64: A counter written above its target runs on to FFFFh, and only MODE bit 5 makes the wrap an interrupt
  - 65: A target can be raised over a count that was above it, and a counter write after the target's interrupt stays
- **Open**
- **What cost us the most time**
- **Against other emulators**

## Conventions

- **Cycles** are CPU cycles (33.8688 MHz by name, finding 52 for what the units really run at), read with Timer 2 on the system clock. **Video clocks** are the GPU's 53.69 MHz; X1 and X2 of GP1(06h) count them.
- **ppm** are millionths.
- **Tick** is Timer 1's step on the HBlank clock. **Change** is a change of GPUSTAT bit 31.
- **The VBlank edge** is the moment I_STAT bit 0 comes on. **It is always found by polling here,** so it is seen up to some 10 cycles late, more in the slower loops. Two such edges can't give a length to the cycle; many frames between them can, up to that error divided by the frames.
- **Sync mode n** is MODE bits 1 and 2, with bit 0 set. "Sync off" is bit 0 clear.
- **The range** is what GP1(06h) and GP1(07h) set: X1, X2, Y1, Y2. The tests' usual one is 260h to C60h and 10h to 100h.
- **Phases.** The two clocks of the older boards drift against each other, and on the newer boards a program starts at any place of the 41 cycles in which they repeat. Where a number depends on that, it is given as the spread over the runs, never as one value.
- **Old** consoles are our SCPH-1000 and the first of our two SCPH-1001: the older GPU (version 1 in the graphics chapter) and the older CPU together. **"SCPH-1001" without a number always means that first unit.** The second, "#2", has the older CPU with the newer GPU (`machine-id`). Where it was tested, it tells the two chips apart: finding 59 goes with the CPU, the dot of finding 55 with the GPU.
- **Nocash's text** is his psx-spx as it came with no$psx 2.3. **The dev text** is the version kept by the psx-spx project on GitHub, branch `master`, looked at on 2026-12-25 (commit 241ba57b); it is being rewritten just now, partly from measurements on other consoles. Its branch `stable` has nocash's text for nearly all that is said here.
- **Units:** SCPH-1000, 1001, 5000, 5501, 7001, 7501, 7502 (PAL), 9001 and 101. "#2" is a second unit of a model, "#3" a third.
- "Sure" gives the number of units and logs. An evidence line lists logs as `model ×count`. **Many logs of one console print the same numbers;** they are then one measurement repeated, not many.


## The screen: how long a line and a frame are

### 3. An NTSC line is 3,412.5 video clocks, 2,152.5 cycles, and a frame 263 of them

**On a console whose CPU and video clock come from one crystal, an NTSC line takes 2,152.5 cycles and a frame 566,107.5. On a console with two crystals each unit is a little off that, up to 26 millionths among ours.**

Two numbers go round for the frame, so here is what each of them is:

- **566,107.5 cycles is the frame:** 263 x 3,412.5 video clocks at 65 video clocks to 41 cycles. A console's own count over 1,800 frames gives 566,107.50 - 566,107.51 (finding 52's method, five sessions of one SCPH-7501).
- **566,108.23 is what `pal-line` prints,** and what our old page gave as the frame. The test polls for a VBlank, counts 64 frames and polls again. The second edge was seen 47 cycles later in its loop than the first, and that is spread over the 64 frames. Every one-crystal console prints the same, because its two clocks keep step and the loop meets the edges alike. Don't use it.

| Console | `pal-line`: a frame, 64 frames between two polled edges | `line-split`: mean of one line |
|---|---|---|
| 1000 | 566,113.45 | 2,152.49 |
| 1001 | 566,120.78 - 566,122.07 | 2,152.54 |
| 5000 | - | 2,152.52 - 2,152.53 |
| 5501 | 566,122.93 - 566,123.12 | 2,152.55 |
| 5501 #2 | 566,115.73 | 2,152.52 |
| 7001 | 566,108.23 | 2,152.47 - 2,152.50 |
| 7501 | 566,108.23 | 2,152.49 - 2,152.50 |
| 7502 | 571,317.65 | 2,167.52 |
| 9001 | 566,108.23 | 2,152.45 - 2,152.50 |
| 9001 #2 | 566,108.23 | 2,152.49 - 2,152.50 |
| 101 | 566,108.23 | 2,152.50 |

The SCPH-7502 ran `pal-line`'s first row in NTSC mode, but `line-split` in the PAL mode it starts in.
A frame is then 59.8275 Hz at the CPU's nominal speed. In dots: 341, 426, 487, 682 or 853 a line (finding 8). In Timer 1 ticks: 263 a frame in all logs of `timers_timers`.
The two tests don't agree to the last digit: `line-split`'s one SCPH-1000 log lies under that console's `pal-line` frame by 15 millionths, and on the one-crystal consoles its mean falls up to 0.05 cycles short in some logs: one pass of its loop, 13 cycles, spread over 260 lines. Take the crystals from finding 52, not from it.
Corrected 2026-12-25: the old page gave 566,108.23 as the length of the frame. That is the length plus a share of the polling loop, see above. It also gave these figures by model; the difference between two consoles with two crystals is that of the units.
Sure: 11 units, 145 logs.
Noticed by: everything that counts frames against time: music, films, and emulators that compare their frame with a console's.
psx-spx: nocash's text has 3413 "(or 3413.6 or so?)" video clocks a line and a video clock of 11/7 of the CPU's. The dev text (2026-12-25) has 3,412.5 and 2152.5 cycles, from other consoles.
Evidence: pal-line (1000 ×1, 1001 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); line-split (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); timers_timers (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); `sio1-clocks` is under finding 52.

### 52. How far each console's crystal is off

**Measured on one unit each: against the same counter an SCPH-1001 runs 48 ppm faster than an SCPH-7501, and an SCPH-5501 36 ppm faster. A console with one crystal keeps its frame at 566,107.50 of its own cycles all the same; one with two crystals doesn't.** These are figures of our units, not of models.

Two consoles sat on one cable, with a small computer (a Raspberry Pi Pico) between them that noted when each byte arrived. `sio1-clocks` sends one byte every 1,048,576 CPU cycles (1,023 - 1,024 of them, half a minute) and another at each VBlank (1,800). The CPU's rate follows from the first, and the frame in the console's own cycles from both.

| Unit | CPU against 33.8688 MHz, first Pico | second Pico (A) | third Pico (B) | A frame in its own cycles |
|---|---|---|---|---|
| SCPH-1001 | - | - | 1.9 ppm | 566,122.13 |
| SCPH-5501 #2 | -3.3 ppm | -3.7 ppm | - | 566,115.64 - 566,115.68 |
| SCPH-7001 | - | - | -47.3 to -47.1 ppm | 566,107.51 |
| SCPH-7501 | -39.2 ppm | - | -46.5 to -46.4 ppm | 566,107.50 - 566,107.51 |
| SCPH-101 | - | -43.5 ppm | - | 566,107.50 |
| SCPH-7502, PAL frame | - | -27.9 ppm | - | 680,605.91 |

**Each Pico has a crystal of its own, and its error is in every ppm figure of its column.** The SCPH-7501 reads 7 ppm apart on two of them. So compare only inside a column. Between two consoles on one Pico its error falls out: 35.94 ppm for the SCPH-5501 #2 against the SCPH-7501, -48.38 ppm for the SCPH-7501 against the SCPH-1001, 0.63 - 0.84 ppm for the SCPH-7501 against the SCPH-7001 in three sessions.

What it says about the video clock:

- **SCPH-7001, 7501 and 101:** the frame is 566,107.5 to a hundredth. The video clock comes from the CPU's crystal, at 65 to 41. `pal-line` gives the same for both SCPH-9001 (finding 3).
- **SCPH-1001 and 5501 #2:** the frame is 25.8 and 14.4 ppm longer. Two crystals, and the two clocks drift against each other, on this SCPH-1001 by some 870 cycles a second. Where a program starts, their phase is any.
- **SCPH-7502:** 314 x 3,405 video clocks, 432 of them to 275 cycles, are 680,605.9 cycles. One crystal too, with another ratio.

`pal-line` (finding 3) puts the first SCPH-5501 and the SCPH-1000 among those with two. It can't tell which of a console's two crystals is off, and neither can the frame here.
Extended 2026-12-25: new. The old page gave such differences by model.
Sure: 6 units, 7 sessions. Each pair of consoles sat on the cable once, but for the SCPH-7501 and 7001 (three times). One temperature, one evening each: a crystal moves by a few ppm with warmth, and no session was made for that.
Noticed by: two consoles that play together over a cable, and long recordings of sound beside picture.
psx-spx: the dev text says that its cycle counts match the nominal clocks "to within crystal tolerance". It gives no unit's figure.
Evidence: sio1-clocks (pairs ×7).
Left out: sio1-clocks pairs ×2 (these two sessions' relay records hold no marks).

### 4. All NTSC lines are equally long

**There is no pattern of 3,412 and 3,413 video clocks: over 10,000 frames odd and even lines differ by 0.02 cycles at most, wherever the test can see it.** `line-split` measures the time from one Timer 1 tick to the next, by line number, for even and odd frames apart.

| Console | Odd lines against even lines, half the difference, in cycles |
|---|---|
| SCPH-1000, 1001, 5000, 5501, 5501 #2 | 0.000 - 0.010 |
| SCPH-7502 (PAL mode) | 0.005 - 0.018 |
| SCPH-7001, 7501, 9001, 9001 #2, 101 | 0.000 - 0.508 |

The last row isn't the console. There 2,152.5 cycles repeat exactly, the test counts whole cycles, and so it sees 2,152 and 2,153 by turns: half a cycle each way. In some runs of those consoles the two clocks met at another place, and the figure is small there too. The first row decides it: on those consoles the clocks drift through all phases, an alternation between 3,412 and 3,413 would show 0.32, and there is nothing.
On the first five consoles the mean of a single line lies up to 0.26 cycles from the average of all, without a pattern, and up to 0.65 in the first 60, where the loop's phase still shows. The last step that the test sees on the SCPH-1000 and 1001, line 261, reads 2.56 to 2.88 cycles short. That is probably not the line but how the test catches it (finding 59).
Not tested: whether the line is made of 3,412.5 clocks or of two halves of a faster one. Only the sum is known.
Sure: 11 units, 53 logs.
Noticed by: nobody, most likely.
psx-spx: nocash's text has 3413 and a question mark, the dev text 3,412.5 "(average)".
Evidence: line-split (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### 5. PAL mode: 3,405 video clocks a line, 314 lines, at whatever video clock the console has

**A PAL frame is 1.19129 times as long as an NTSC one on every console, so a PAL line has 3,405 video clocks and a frame 314 lines. An NTSC console in PAL mode shows 50.22 frames a second, not 49.76.** The PAL console's figures come from one SCPH-7502 and one run.

314 x 3,405 / (263 x 3,412.5) is 1.191292. The test finds 1.191290 - 1.191293, and 3,406 clocks would give 1.191642.

| Console | PAL frame, as `pal-line` prints it (cycles) | NTSC frame |
|---|---|---|
| 1000 | 674,405.45 | 566,113.45 |
| 1001 | 674,415.98 - 674,417.03 | 566,120.78 - 566,122.07 |
| 5501 | 674,417.21 - 674,418.26 | 566,122.93 - 566,123.12 |
| 5501 #2 | 674,408.60 - 674,409.70 | 566,115.73 |
| 7001 | 674,399.18 | 566,108.23 |
| 7501 | 674,399.18 | 566,108.23 |
| 7502 | 680,605.45 | 571,317.65 |
| 9001 | 674,399.18 | 566,108.23 |
| 9001 #2 | 674,399.18 | 566,108.23 |
| 101 | 674,399.18 | 566,108.23 |

Like the NTSC figures of finding 3 these hold a share of the polling loop. The frame itself is 674,399.5 cycles on a console with one crystal and 65 to 41, 50.22 Hz, and 680,605.9 on the SCPH-7502, 49.76 Hz. In NTSC mode the SCPH-7502 makes 59.28 Hz. Its two frames give one and the same video clock, 432 for each 275 cycles, 53.2 MHz.
The SCPH-5000 and our second SCPH-1001 have no line in the table: in PAL mode their picture timing stops (`pal-probe`, finding 7).
Corrected 2026-12-25: the ratio's last digit. `pal-line` prints 1.191317 beside its result as what 3,405 clocks would give; that constant in the test is wrong, and nothing on this page rests on it.
Sure: 12 units, 43 logs.
Noticed by: PAL games on an NTSC console: whatever they time by frames runs 0.9% faster than at home, and what they time by the CPU doesn't.
psx-spx: nocash's text has 3406 clocks "(or 3406.1 or so?)". The dev text has 3,405, 50.219 Hz for PAL mode on an NTSC console and 59.280 Hz the other way round, as here.
Evidence: pal-line (1000 ×1, 1001 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); pal-probe (1001 #2 ×2, 5000 ×1).

### 6. In 480i the two fields have 263 and 262 lines, in PAL 313 and 312

**An interlaced frame isn't two fields of 262.5 lines. One field is a line longer than the other, and they take turns.** `pal-line` counts single frames from one VBlank edge to the next.

| Mode | Mean of 64 fields, cycles | Lines of the single fields | Runs where they strictly take turns |
|---|---|---|---|
| NTSC 480i, all but the SCPH-7502 | 565,030.93 - 565,046.75 | 262 - 263 | 39 of 39 |
| PAL 480i, all but the SCPH-7502 | 671,177.03 - 671,196.17 | 312 - 313 | 39 of 39 |
| NTSC, SCPH-7502 | 570,230.93 | as above | as above |
| PAL, SCPH-7502 | 677,354.07 | as above | as above |

As in finding 3 the means hold a share of the polling loop; 262.5 lines of 2,152.5 cycles are 565,031.25. Single fields come out near 566,107 and 563,955 cycles, give or take some 50 for the two polled edges.
Some line counts in the logs are 65,536 or 1,024 too high: a low read of Timer 1 (finding 60). We took them off.
How GPUSTAT tells them apart is finding 53.
Sure: 10 units, 40 logs.
Noticed by: 480i menus and films; a frame counter that adds up 262 or 263 lines each time drifts.
psx-spx: nocash's text gives 263 and 314 lines and nothing for interlace. The dev text has the same as here.
Evidence: pal-line (1000 ×1, 1001 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).

### 7. An SCPH-5000 and one SCPH-1001 have no picture timing in PAL mode

**On our one SCPH-5000 and on the second of our two SCPH-1001, after GP1(08h) selects PAL, HBlank and VBlank stop. Drawing goes on.** At all five widths Timer 1 took 0 steps in 3,000 polls (NTSC: 18), and no VBlank came in 1,500,000 polls. In NTSC mode one came within 51,461 - 51,464.

In PAL mode GP0(E1h) still arrives in GPUSTAT, and a 64x64 fill ends after 50 polls (47 in NTSC mode; the count starts some reads behind the command). Back in NTSC mode the drawing side is idle (`pal-probe2`); whether Timer 1 and VBlank run again wasn't measured.
Explanation: psx-spx, in its part on PAL and NTSC modifications, says of boards with places for two video crystals that the missing one "is either GNDed or shortcut with the" other. That fits: the picture has lost its clock, the drawing side runs on another. We haven't looked at the board.
The two consoles give the same figures. `t1-toggle` agrees: its four PAL rows print "no VBlank IRQ" in all 7 logs of the SCPH-5000 and both of the second SCPH-1001. The first SCPH-1001 runs all four rows.
A test that waits for a VBlank without a limit hangs these consoles in PAL mode. The SCPH-1000, first 1001 and 5501 keep their video clock apart from the CPU's too (findings 3 and 52), and do run PAL mode, on the NTSC clock.
Sure: one SCPH-5000 (one run of each probe) and one of two SCPH-1001 (two runs of each). The first SCPH-1001's logs are there for contrast. A second SCPH-5000 was not tried.
Noticed by: a program that selects PAL mode on such a console: it waits for ever.
psx-spx: nocash's text has the crystals, nothing on what the console then does. The dev text has the same of "at least one SCPH-1001"; our second is another such one, our first runs PAL mode (6 logs of `pal-line`).
Evidence: pal-probe (1001 #2 ×2, 5000 ×1); pal-probe2 (1001 #2 ×2, 5000 ×1); t1-toggle (1001 ×6, 1001 #2 ×2, 5000 ×7); pal-line (1001 ×6).
Left out: t1-toggle 1000 ×1, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1 (other consoles; see finding 55); pal-line 1000 ×1, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1 (other consoles; see finding 5).

### 8. Timer 0 counts whole dots, the same number on every line

**On the dot clock Timer 0 advances by 341, 426, 487, 682 or 853 a line in NTSC mode and 340, 426, 486, 681 or 851 in PAL mode, on every console.** But for PAL mode at 512 wide the line isn't a whole number of dots long, so the dot clock starts anew on each line.

| Width | Video clocks a dot | NTSC: line / dot | NTSC, measured | PAL: line / dot | PAL, measured |
|---|---|---|---|---|---|
| 256 | 10 | 341.25 | 341.00 | 340.5 | 340.00 |
| 320 | 8 | 426.56 | 426.00 | 425.63 | 425.99 - 426.00 |
| 368 | 7 | 487.5 | 487.00 | 486.43 | 486.00 - 486.01 |
| 512 | 5 | 682.5 | 682.00 | 681 | 681.00 |
| 640 | 4 | 853.13 | 853.00 | 851.25 | 851.00 - 851.01 |

"Measured" is the mean over 16 x 64 lines, per console. It's off the whole number by the poll at both ends, up to 4 dots in 64 lines; four single rounds, in three logs, are 7 to 16 dots off, and we don't know why. A part that falls away wherever there is one, and one exception: PAL at 320, which counts 426 out of 425.63.
Corrected 2026-12-25: the old page gave 340.95 to 340.98 for 256 wide. That was the first round of 64 lines alone; over all 16 it is 341.
Sure: 10 units, 46 logs.
Noticed by: programs that take a dot position from Timer 0, light guns among them.
psx-spx: both texts say that the fraction is dropped and that 320 in PAL mode is the exception. The dev text has the same ten numbers.
Evidence: pal-dots (1000 ×1, 1001 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### 45. Dots against cycles: 0.198 a cycle, or 0.196 on the PAL console

**At 320 wide a line's 426 dots go into the line's length in cycles, so in NTSC mode Timer 0 counts 0.1979 dots a cycle on NTSC consoles and 0.1961 on the SCPH-7502.** The width and the mode decide the number of dots, the console's crystals the cycles.

| What | NTSC consoles | SCPH-7502 (one unit) |
|---|---|---|
| `timers_timers`, 320 wide, dots in 5,011 cycles | 991 - 992 | 982 - 983 |
| the same, by 426 dots in a line of 2,152.5 or 2,172.3 cycles | 991.7 | 982.7 |
| `timers_timers`, dots in a frame | 112,024 - 112,039 | 112,029 - 112,034 |
| the same, by 263 x 426 | 112,038 | 112,038 |
| `t0-dot-write2`, dots a cycle over waits of 24 to 129 cycles | 0.1973 - 0.1983 | 0.1958 |

Of the ten frames that `timers_timers` prints we left out the first, which is short on every console. `t0-dot-write2`'s waits start anywhere, so some of them cross a line's end.
Inside a line the rate is one dot in 8 video clocks, 0.1982 a cycle at 65 to 41; over whole lines it's a little less, because each line drops its last part of a dot.
Corrected 2026-12-25: the old page turned these counts into 6.71 and 6.65 MHz and named the models. The rate inside a line is one eighth of the video clock, 6.71 or 6.65 MHz; counted over lines it is 6.7 and 6.64.
Sure: 11 units, 66 logs.
Noticed by: raster effects placed by Timer 0.
psx-spx: both texts list dot clocks for a 53.2224 MHz video clock, 6.6528 MHz at 320 wide; the dev text adds that an NTSC console's are 0.9% higher.
Evidence: timers_timers (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); t0-dot-write2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1).

## The screen: bits, ranges and VBlank

### 9. GPUSTAT bit 31 is the lowest bit of the VRAM line being shown

**In 240-line modes bit 31 changes on every line of the picture, and it equals bit 0 of the VRAM line. From the VBlank edge to the first line of the picture it holds bit 0 of the display's start line, so it isn't always 0 there.** `gpustat31` sets the start line Y with GP1(05h) and compares each read with Timer 1.

| Y | In VBlank, share of reads with bit 31 on |
|---|---|
| 0 | 0.0% |
| 1 | 100.0% |
| 2 | 0.0% |
| 3 | 100.0% |

In the picture the test asks how often bit 31 is the parity of the number of Timer 1's ticks since the VBlank edge:

| | Y = 0 | Y = 1 |
|---|---|---|
| NTSC consoles, first sessions (October 5 and 6; 5501, 7501, 9001) | 5.8% | 94.1% |
| all later sessions | 8.7% | 91.2% |
| SCPH-7502, in PAL mode with another range | 91.3% | 8.6% |

It would be 0 or 100% if Timer 1 ticked where the bit changes. It ticks a little before (finding 55), and the figure is that piece of the line. From the tick to the change are 5.9% of a line with X2 = C60h, and 8.8% with C00h. The test sets GP1(07h), not GP1(06h): **the two groups are two loaders that left different ranges, not two kinds of console.** That the ranges were C60h and C00h is our reading of the figures; the logs don't print them. The figures have one digit behind the point and are cut off, not rounded. By finding 55 the SCPH-1000 and 1001 should read 9.0 with C00h; they read 8.7 as the others. The test can't show that difference. It takes some 34 samples a line (32,195 - 32,236 in four frames of 234 lines), so a figure goes in steps of 2.9%: two samples are 5.8 and three are 8.7. The loop drops the pass that meets the tick, and so falls into step with it. In a small simulation of the loop every lead from 178 to 194 cycles gives three samples, and the two are 188.6 and 193.6. The costs of its bus accesses were chosen there to fit the count of samples.
In 480i bit 31 holds for the whole picture of a field and is on in every other one. In VBlank it's bit 0 of Y there too.
Corrected 2026-12-25: the old page gave the two figures as an open difference between sessions.
Sure: 11 units, 53 logs.
Noticed by: games that wait on bit 31 to change, or that draw to the field that isn't shown.
psx-spx: nocash's text says "The bit is always zero during Vblank". With an odd Y it isn't. The dev text has it as here: "it reads Y AND 1" outside the display range.
Evidence: gpustat31 (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### 53. The field bit, GPUSTAT bit 13, changes with the field's last line, and the old GPU doesn't have it

**In 480i bit 13 tells the two fields apart on the newer GPUs and is always 0 on our SCPH-1000 and first SCPH-1001, which have the old one. It changes not at the VBlank edge but at the start of the field's last line, line 262 or 261. With interlace off it keeps what it had.** The place of the change was measured on one console, an SCPH-7001, in one run.

In the picture of eight fields, from `gpustat31`, bit 13 is 01010101 with an even Y and 10101010 with an odd one on every newer console, while bit 31 is 10101010 with both. (On the SCPH-7502 the test starts on the other field and all of them are the other way round.) So with an odd Y bit 13 equals bit 31 in the picture, with an even Y it's the opposite. With the old GPU bit 31 does the same and bit 13 stays 0.

When it changes (`gpu-stat-field1`, GP1(08h) = 25h): 1,611 ticks of 8 cycles after the VBlank edge when it goes off, 1,343 when it goes on. Those are 5.99 and 4.99 lines. The range is not set by the test; with Y2 = 100h, which GP1(00h) leaves, VBlank begins at line 256, and 6 and 5 lines on are lines 262 and 261, the last ones of a 263-line and a 262-line field. With another Y2 the distance from the VBlank edge is another one. That the long field is the one that goes off is in `gp1-reset-480i`, whose range has its Y2 at 255, so that VBlank lasts 24 lines behind a long field and 23 behind a short one. 24 lines after the edge VBlank was still on in all 22 rows where bit 13 had gone off, and over in all 22 where it had come on.

By mode, on the same SCPH-7001:

| GP1(08h) | Mode | Bit 13 |
|---|---|---|
| 25h, 27h | 480 lines, interlace on | changes each field |
| 21h | 240 lines, interlace on | changes each field |
| 05h, 01h | 480 or 240 lines, interlace off | keeps its value |

It keeps a 1 there. That it keeps a 0 as well is in `pal-line`: that test goes from NTSC 480i to PAL without interlace, and bit 13 then reads 0 in all 33 logs of the newer consoles; it goes from PAL 480i to PAL without interlace, and it reads 1 in all 33. After GP1(00h) it is 1.
Corrected 2026-12-25, after a second reader: our draft said that the bit stays on with interlace off. The old page's finding 9 had the eight fields.
Sure: 11 units, 99 logs; the place of the change one unit, one log.
Noticed by: 480i games that pick the field to draw from bit 13; with the old GPU they never see it.
psx-spx: nocash's text gives bit 13 as "Interlace Field (or, always 1 when GP1(08h).5=0)", and 0 for old GPUs. The dev text has the two places, lines 6 and 5 after the VBlank in NTSC, from other consoles, other distances for other Y2, and that the bit keeps what it had.
Evidence: gpustat31 (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); gpu-stat-field1 (1001 ×1, 7001 ×1); pal-line (5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); gp1-reset-480i (5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1).
Left out: pal-line 1000 ×1, 1001 ×6 (the old GPU; the bit is 0 in every row); gp1-reset-480i 1000 ×1, 1001 ×1 (the old GPU; the bit is always 0).

### 55. Timer 1 ticks where the display range ends, counted in steps of 4 dots, and bit 31 changes with the line's end

**HBlank begins where the range of GP1(06h) ends, and Timer 1's tick is there. The range's width is rounded to a multiple of 4 dots. GPUSTAT bit 31 changes at one place, about 1.5 video clocks before the line's end, at every width. Neither PAL or NTSC mode nor a display that is off moves them.**

As a program, in video clocks (`togg.js`), with D the clocks of a dot (finding 8), L the line's length, and x1 and w in dots:

```
x1 = floor(X1 / D)
w  = floor(X2 / D) - x1          through the line's end if X2 < X1
w  = (w + 2) AND NOT 3           but a single dot makes 4
HBlank begins, Timer 1 ticks     at (x1 + w + 5) * D     4 for 5 with the old GPU
HBlank ends (finding 62)         at (x1 + 5) * D         the same
bit 31 changes                   at L - 1.5
no tick if X1 = X2, or if X2 is behind the line's end
```

The old GPU was measured in one SCPH-1000 and in the first of our two SCPH-1001. **It is the GPU and not the CPU:** the second SCPH-1001 has the old CPU with the newer GPU, and the first row of the table below reads 128.04 - 128.30 there, like the newer consoles, in two logs. A tick that would come behind the last whole dot of a line comes that many dots into the next one. The places are counted from the start that X1 and X2 are counted from; where the VBlank edge lies against that start is not measured to the cycle.

`t1-toggle` times 600 lines from tick to change for each of 19 modes and ranges. All widths in this table are multiples of 4 already:

| Mode and range | Rule, newer GPU | Measured, mean of each log | Old GPU: rule | measured |
|---|---|---|---|---|
| NTSC 320, 260h to C60h | 128.05 | 127.99 - 128.54 | 133.09 | 132.96 - 133.40 |
| NTSC 320, 25Bh to C5Bh | 133.09 | 132.98 - 133.62 | 138.14 | 137.94 - 138.84 |
| NTSC 320, 260h to A60h | 451 | 450.93 - 451.63 | 456.05 | 455.99 - 456.34 |
| NTSC 320, 260h to D00h | 27.12 | 26.84 - 27.58 | 32.17 | 32.27 - 32.38 |
| NTSC 256, 265h to C65h | 120.48 | 120.36 - 121.08 | 126.78 | 126.56 - 127.27 |
| NTSC 512, 260h to C60h | 139.4 | 139.30 - 140.03 | 142.55 | 142.56 - 142.91 |
| PAL 320, 260h to C60h | 123.32 | 123.17 - 123.72 | 128.36 | 128.54 - 128.85 |

Over all rows with a short wait (9 - 13 a log) the largest error is 0.76 cycles, the SCPH-7502 at its own clock ratio included. In 4 rows the wait lasts most of a line. There the loop's reads give medians on steps of 11 cycles, and they lie -5.2 to 5.8 from the rule: as near as such steps can.

**The 4 dots.** Some widths aren't multiples of 4, and those decide. The first two columns of figures are the distance from tick to change (`t0-hreset`), the last two the tick against the tick of a range that needs no rounding (`runner-toggle`: 260h to C60h, 320 wide; `runner-x2sweep`: the same at 512, its own three runs -0.22 to 0.11 about their mean). These two are the records of the program that starts our tests, `consoles/SCPH-5501/2026-10-08-toggle`, the same for the SCPH-7501, and `2026-10-08-x2sweep`; it finds the tick by single reads a cycle apart. The width of 512 in the last three rows isn't printed there: it's what that program sets.

| Range, width | Dots, rounded | Newer: rule | measured | SCPH-1001: rule | measured |
|---|---|---|---|---|---|
| 260h to A60h, 512 | 410, 412 | 454.78 | 454.81 - 455.36 | 457.94 | 458.18 |
| 260h to C60h, 368 | 366, 368 | 124.89 | 124.81 - 125.58 | 129.31 | 129.50 |

Over all rows of `t0-hreset` on the system clock, the SCPH-1001 and 7502 included, tick to change lies -0.3 to 0.7 from the rule.

| Range, width | Dots, rounded | Tick against the other, rule | SCPH-5501 | SCPH-7501 |
|---|---|---|---|---|
| 260h to A60h, 320 | 256, 256 | -322.95 | -323.15 to -323.08 | -323.08 |
| 260h to C40h, 320 | 316, 316 | -20.18 | -20.51 to -19.95 | -21.08 to -20.08 |
| 260h to C4Ch, 320 | 317, 316 | -20.18 | -20.22 to -19.95 | -20.58 to -20.08 |
| 260h to A60h, 512 | 410, 412 | -315.38 | -315.66 to -314.94 | - |
| 260h to BC0h, 512 | 480, 480 | -100.92 | -100.94 to -100.61 | - |
| 260h to B60h, 512 | 461, 460 | -164 | -163.89 to -163.66 | - |
| 260h to C00h, 512 | 493, 492 | -63.08 | -62.94 to -62.71 | - |
| 260h to C40h, 512 | 506, 508 | -12.62 | -12.72 to -12 | - |

So one dot over a multiple is dropped and two are filled up. **Three over isn't measured;** the formula fills them up. A range of a single dot doesn't vanish, as the formula has it: `t1-toggle`'s row 260h to 268h has ticks, where 4 dots put them.

**The 5 dots.** The tick moves with the dot's size, bit 31 doesn't. On the same record, with 260h to C60h:

| Width | Tick against 320 wide, rule | SCPH-5501 | SCPH-7501 | Bit 31's place, 5501 | 7501 |
|---|---|---|---|---|---|
| 256 | 1.26 | 1.16 - 1.32 | 0.42 - 0.92 | -6 | -20 |
| 320 | 0 | -0.13 to 0.16 | -0.08 to 0.17 | -6 to -5 | -20 |
| 368 | 3.15 | 3.05 - 3.32 | 2.42 - 2.92 | -6 to -5 | -21 to -20 |
| 512 | -11.35 | -11.84 to -10.95 | -12.08 to -11.58 | -7 to -5 | -21 to -20 |
| 640 | -12.62 | -12.51 to -12.38 | -13.58 to -13.08 | -5 | -21 to -20 |

Bit 31's place is in cycles from a point of the program's own, to a cycle; that point is another one on each console, so compare down a column only.

- **No tick:** with X1 = X2, and with X2 = FFFh, none of 600 lines had one, in all 49 logs. An X2 smaller than X1 ticks.
- **The old GPU's dot is in the tick, not in bit 31.** Bit 31 comes no later there. After GP1(00h), at 256 wide, where a dot is 6.3 cycles, its first change comes after 38,728.9 cycles, on the newer NTSC consoles after 38,731.5. In `t1-line` it follows VBlank's end by whole lines less a few cycles: 2,147.6 - 2,149.1 against 2,146.5 - 2,149.4. Timer 0 at the tick reads the same on old and new, because its setting to 0 comes a dot sooner too.
Corrected 2026-12-25, after a second reader: our draft rounded X2 down to a dot, put the 5 dots before bit 31's change, 7 at 368 wide, and the old GPU's dot there too. The place of the tick against the change is the same by both at most widths; `t0-hreset` and the two records decide. The page of 2026-11-19 had 5.8 and 8.7% of a line for the piece between tick and change, finding 9 here.
Sure: 12 units, 150 logs. The rounding: 7 units; the 5 dots by themselves: one SCPH-5501 and one SCPH-7501.
Noticed by: raster effects timed by Timer 1, and code that waits on bit 31 and then reads Timer 1.
psx-spx: both texts have the rounding, for the number of pixels shown: "(((X2-X1)/cycles_per_pix)+2) AND NOT 3". That it holds for the timers' HBlank too is new. Both say that a range of no width gives no usable HBlank. The dev text adds the ends behind the line's end: with X2 there no HBlank, with X1 there one that never ends. No text gives the place of the tick or the change.
Evidence: t1-toggle (1000 ×1, 1001 ×6, 1001 #2 ×2, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); t0-hreset (1001 ×1, 5501 #2 ×6, 7001 ×1, 7502 ×3, 101 ×6); runner-toggle (5501 ×8, 7501 ×8); runner-x2sweep (5501 ×6); t1-line (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×6, 7501 ×9, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); gp1-reset (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1).
Left out: t1-line 7502 ×1 (its lines have another length); gp1-reset 7502 ×1 (its lines have another length).

### 54. VBlank begins on the line Y2 and ends on the line Y1

**VBlank is a latch. The line that equals Y2 sets it and raises IRQ0; the line that equals Y1 clears it. Moving Y2 while VBlank is on doesn't end it and raises no second interrupt.** `vblank-edge` moves Y2 by 40 lines, d lines after the VBlank edge, and counts the lines to the next one. It doesn't look at VBlank's end; that this is Y1 comes from Timer 1, which finds it 23 lines on with the range 16 to 256 (finding 57).

| What | NTSC consoles (range 16 to 200) | SCPH-7502, PAL (35 to 220), one log |
|---|---|---|
| Y2 40 lines down, d = 1 | 302 | 353 |
| the same, d = 30 | 273 | 324 |
| Y2 40 lines up, d = 1 | 222 | 273 |
| Y2 moved above the line being shown | 233 | 284 |
| Y2 = 110h (NTSC) or 150h (PAL), behind the last line: IRQ0 in 10 frames | 0 | 0 |
| the old Y2 back: IRQ0 in 3 frames | 3 | 3 |

- **Y2 down, inside VBlank:** 302 lines less the 1 already gone are 303, the whole frame and 40 more. If VBlank followed "the line is outside the range", it would have ended at once and come again after 39.
- **Y2 above the line being shown:** nothing happens until the next frame. VBlank isn't "the line is at or past Y2" either.
- In 480i the same, a line or two less, as the 262-line fields fall.
- One more thing raises it: GP1(00h), finding 48.
Extended 2026-12-25: new.
Sure: 11 units, 38 logs. All NTSC logs print the same rows.
Noticed by: games that move the picture up and down by GP1(07h); one that shifts it during VBlank must not get two interrupts for a frame.
psx-spx: nocash's text says that a Y2 over 106h (139h in PAL) stops the VBlank interrupts. The dev text has the latch in a table, with the same outcomes and more (Y1 = Y2, Y2 up to 1023 in 480i).
Evidence: vblank-edge (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 48. GP1(00h) restarts the picture's timing, down and across

**After a GPU reset the next VBlank comes 257 lines later and the one after it 520 lines later, wherever in the frame the reset was written. If the picture was being shown, a VBlank interrupt is raised at once.** That is a restart at the line before line 0, with the reset's own range of 16 to 256.

| Reset written | First VBlank edge, cycles | Second one |
|---|---|---|
| 0 to 23 lines after the VBlank edge, NTSC consoles | 553,168 - 553,238 | 1,119,270 - 1,119,360 |
| the same, SCPH-7502 | 558,259 - 558,314 | 1,129,577 - 1,129,628 |
| 24 to 262 lines after it, NTSC consoles | 64 - 74 | 553,167 - 553,238 |
| the same, SCPH-7502 | 64 - 73 | 558,258 - 558,311 |

- 257 lines are 553,192.5 cycles; the rest is the polling. The 64 cycles and up in the picture are the first look at I_STAT: the interrupt was there already.
- **The console ends in NTSC timing,** so on the SCPH-7502, which started in PAL mode, the lines are NTSC lines of its own clock: 257 of 2,172.3 cycles are 558,283.
- **Bit 31** reads 0 after the reset and changes first 38,699 - 38,759 cycles later, 18 lines: it stays 0 through the line before line 0, lines 0 to 15 and line 16, which shows VRAM line 0. On the SCPH-7502 it is 39,054 - 39,114.
- **Across:** the next Timer 1 tick comes 1,965 - 2,016 cycles after the reset, at whatever place in the line it was written (1,989 - 2,030 on the SCPH-7502). The reset leaves a range of 200h to C00h at 256 wide, and the tick is that range's end. Without a reset it came at 40 - 1,839.
- **In 480i** it's the same, in both fields, with the display on or off (`gp1-reset-480i`): 553,161 - 553,234 cycles to the first edge for a reset 0 to 22 lines after the VBlank edge (558,258 - 558,311 on the SCPH-7502). At 24 lines that is so behind one of the two fields only: VBlank lasts 24 lines there and 23 behind the other, with this test's Y2 of 255. Later resets raise an interrupt at once.
Corrected 2026-12-25: rested on one SCPH-5501, now on 7 units with the same rows. New: the SCPH-7502 and 480i.
Sure: 7 units, 26 logs.
Noticed by: every program that calls the library's graphics reset: its first VBlank comes at once or 257 lines on. Two consoles can be brought into step this way.
psx-spx: nothing in nocash's text on the timing. The dev text has the same: 257 lines, IRQ0 at once in the picture and none in VBlank, NTSC timing after it.
Evidence: gp1-reset (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×1, 101 ×1); gp1-reset-480i (1000 ×1, 1001 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1).

## The timers: sync modes

### 57. Timer 1's sync modes on the system clock follow VBlank

**Sync mode 0 stops Timer 1 in VBlank, mode 1 sets it to 0 at VBlank's end, mode 2 counts from 0 in VBlank and stays 0 outside, mode 3 waits for VBlank's end and then runs free. VBlank is finding 54's: from line Y2 to line Y1.** All consoles that ran the tests agree on this clock, both SCPH-1001 too.

`t1-vedges` finds the edges in cycles after the VBlank edge, 64 frames a mode. With the range 16 to 256 VBlank lasts 23 lines, 49,507.5 cycles. Both ends of that are seen by polling, so a figure is right to 10 cycles or so, and moves from run to run:

| Edge | Mean of each log, NTSC consoles | What it is |
|---|---|---|
| mode 0, stop | -10.57 to -8.52 | VBlank begins |
| mode 0, runs on | 49,498.28 - 49,500.76 | VBlank ends |
| mode 1, set to 0 | 49,500.73 - 49,503.17 | VBlank ends |
| mode 2, begins to count | -8.44 to -4.86 | VBlank begins |
| mode 2, set to 0 | 49,511.68 - 49,517.10 | VBlank ends |
| mode 3, begins to count | 49,500.92 - 49,507.46 | VBlank ends |

The SCPH-7502 ran the test in PAL mode, where VBlank ends 74 or so lines on, outside the test's window; its begin edges are the same (-8.93 to -8.21 and -5.88 to -5.41). `t1-gate`, 16 frames a log and more consoles, has mode 1's 0 on the NTSC ones between 49,408 and 49,530 cycles.
In mode 1 nothing happens when VBlank **begins**: `t1-vedges` watched the count run on through it. In mode 3 MODE's bit 0 stays 1 after the counter has begun to run free.
`timer1-sync1` reads inside VBlank and in the picture and sees the same four modes. (On the SCPH-7502, in PAL mode, its second look falls into the longer VBlank too.)
Extended 2026-12-25: new.
Sure: 13 units, 85 logs.
Noticed by: few games; test programs mostly.
psx-spx: nocash's text says "Reset counter to 0000h at Hblank(s)", with VBlank for Timer 1, and leaves open which end. The dev text says "at the end of each Hblank", and that the times are those outside the GP1(06h) and GP1(07h) ranges. As here.
Evidence: t1-vedges (1001 ×1, 5501 #2 ×6, 7001 ×1, 7502 ×6, 101 ×6); t1-gate (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×6, 7501 ×9, 9001 ×6, 9001 #2 ×2, 101 ×1); timer1-vsync (1001 ×1, 1001 #2 ×2, 5501 #2 ×3, 7001 ×1, 7502 ×3); timer1-sync1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).
Left out: t1-gate 7502 ×1 (PAL mode; the falls it shows are the counter's own wraps, its VBlank ends later).

### 58. When Timer 1 counts HBlanks it sees VBlank a tick late, and loses ticks at its end

**With the newer CPU the sync modes work on the HBlank clock too, but not to the line one would expect: with 240 of 263 lines shown, a frame gives 239 counts in mode 0, not 240, and 261 in mode 1, not 263. The highest number in mode 1 is 261.** Measured with 23 lines of VBlank on NTSC consoles, and with 74 on one SCPH-7502 in PAL mode.

Number the ticks from the VBlank edge: tick 0 comes about 1,950 cycles after it, at the end of the first line of VBlank. VBlank has V lines, so tick V is the one at the end of the first line of the picture. Then:

| Mode | Which ticks count | When it goes to 0 |
|---|---|---|
| 0 stop in VBlank | all but 1 to V + 1 | never |
| 1 to 0 at VBlank's end | all but V + 1 and V + 2 | with the end of tick V's HBlank |
| 2 count in VBlank | 1 to V | with the end of tick V's HBlank |
| 3 free after VBlank's end | all from V + 2 on | never |

`timer-sync` sets the mode just behind a VBlank edge, reads at the next edge and then once a line:

| Mode | At the next edge, NTSC consoles | The reads after it |
|---|---|---|
| 0 | 239 | one count more, the same number 25 times, then up again |
| 1 | 237 | up to 261, twice 0, then up |
| 2 | 0 | 0 once more, up to 23, then 0 to the end |
| 3 | 238 | up all the time, 0 falls |

On the SCPH-7502 in PAL mode, with 74 lines of VBlank, the next edge reads 239, 237, 0 and 238 in modes 0 to 3, and mode 1 goes up to 275.

The table of ticks was made from these reads and then programmed from its own words (`textrules.js`): it gives 7,514 of the 7,520 reads of the newer consoles, 40 for each mode and log. The six others are on the SCPH-7502, a read that fell next to a tick.
**Where the mode comes from matters.** `timer-sync` had the timer on HBlanks before. If MODE brings it from the system clock into mode 0 just behind the VBlank edge, tick 0 is lost too: `timer1-vsync` reads 238 at the next edge, in all 7 logs of three newer units, and `t1-chip` 238 on the SCPH-7001. That fits the explanation below: on the system clock the timer has seen VBlank begin already when the write comes, so tick 0 finds it stopped. **With the old CPU tick 0 counts:** both tests read 239 on the two SCPH-1001, `t1-chip` 239 on the SCPH-1000 too. That doesn't fit, and we don't know why.
**In PAL mode** the end is the same: with 74 lines of VBlank and 314 a frame the SCPH-7502 counts up to 312 in `gpu-a0abort6` and 312 in `gpu-a0abort7`, two less than the lines, and then reads 0.
`t1-ticks` shows where mode 1 goes to 0: between tick 23 and the next, some 51,960 cycles after the edge in 31 logs. VBlank ends at 49,507, the tick is near 51,420, and HBlank lasts 538 cycles (finding 62), so that is HBlank's end. With the sync off nothing falls.
The consoles with the old CPU are finding 59.
Explanation: the timer looks at VBlank with its own clock, so what VBlank did in one line acts from the next HBlank on. That is a guess that fits.
Extended 2026-12-25: new.
Sure: 12 units, 103 logs.
Noticed by: programs that take the line number from Timer 1 in mode 1: the first lines of the picture read 261, 0 and 0.
psx-spx: both texts describe the modes; neither says that ticks fall away.
Evidence: timer-sync (5501 ×10, 5501 #2 ×3, 7001 ×6, 7501 ×14, 7502 ×1, 9001 ×10, 9001 #2 ×2, 101 ×1); t1-ticks (5000 ×7, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); timer1-vsync (1001 ×1, 1001 #2 ×2, 5501 #2 ×3, 7001 ×1, 7502 ×3); t1-chip (1000 ×1, 1001 ×1, 1001 #2 ×2, 7001 ×1); gpu-a0abort6 (7502 ×3); gpu-a0abort7 (7502 ×6).
Left out: gpu-a0abort6 1001 ×1, 5501 #2 ×6, 101 ×6 (NTSC mode, findings 59 and 60); timer-sync 1000 ×1, 1001 ×6 (finding 59); t1-ticks 1000 ×1, 1001 ×1, 1001 #2 ×2, 7502 ×1 (finding 59; the SCPH-7502's window ends before its VBlank does).

### 59. With the old CPU a MODE write can leave the sync bits as they were, and Timer 1's mode 1 counts one further

**On our three consoles with the old CPU, an SCPH-1000 and two SCPH-1001, a timer takes the new sync bits of a MODE write only if the clock it is on ticks during the write. On the system clock that is always so. On HBlanks it is a window of about 2 cycles a line: a MODE write that keeps Timer 1 on HBlanks nearly always leaves the old sync at work. A write that goes back to the system clock is taken outside HBlank and not inside it.** The newer consoles take every write. MODE reads back the new bits either way, and the counter is set to 0 either way.

It goes with the CPU: the second SCPH-1001 has the old CPU with the newer GPU, and does the same as the two that have both old. `t1-chip` writes just behind a VBlank edge and reads at the next:

| MODE before, then | Old CPU, three units | SCPH-7001 |
|---|---|---|
| 0100h, then 0101h, 0103h, 0105h, 0107h | 263: all four run free | each its own mode, finding 58 |
| 0101h, then 0100h, 0103h, 0105h, 0107h | 239: all four stop in VBlank, as 0101h does | each its own mode |
| 0000h, then 0103h, 0105h, 0107h | 237, 0, 238: each its own mode | the same |
| 0500h, then 0001h, 0003h, 0005h, 0007h | all four run free: after 50,000 cycles the count is 50,072 - 50,102 | below 747 |

**Where in the line the write lands.** `t1-latch` writes 25,200 or some 20,150 times a row at places of chance. P is Timer 0, set to 0 by every HBlank and read right before the write; read that way, Timer 1's tick is at 1,601 and HBlank ends near 2,138. One log a console:

| The write | Old CPU, three units | SCPH-7001 |
|---|---|---|
| HBlanks to the system clock (0100h, then 0005h; 0105h, then 0000h) | the old sync stays from 1,603 to 2,137, in both rows; at 1,602 and 2,138 it stays for some; taken everywhere else | taken every time |
| HBlanks to HBlanks (0100h, then 0105h; 0105h, then 0100h) | taken at 1,601; at 1,600 and 1,602 for some or all; the old sync stays everywhere else | taken every time |

So of 60,443 writes from 0100h to 0105h the three consoles took 43. The kept stretch of 535 places is HBlank, 538 cycles (finding 62), less the window. `t1-way` says that every line does this, in VBlank and in the picture: of 24 places in a line 5 - 7 keep the old sync on the way to the system clock, and 23 - 24 on the way to HBlanks; on the SCPH-7001 it's 0 and 0.

**Behind a switch away from the system clock** a further write is still taken until the first tick has come. In `t1-way`'s first line, where 0100h was written just before, 4 of 24 places keep the old sync, those behind the tick.

**Timer 0 on dots and Timer 2 on the clock / 8 do it too.** Their ticks come so often that a write is taken by luck. `t02-latch` counts how many of 3,000 writes at places of chance are taken; the third and the last column turn that into cycles, the share of the time between two ticks:

| Clock | Old CPU: taken when the timer stays on it | As a window, cycles | Taken on the way to the system clock | There the old bits stay for, cycles of a tick |
|---|---|---|---|---|
| dots, 256 wide | 848 - 927 | 1.78 - 1.95 | 2,257 - 2,355 | 1.4 - 1.6 of 6.3 |
| dots, 320 wide | 1,047 - 1,131 | 1.76 - 1.90 | 2,490 - 2,573 | 0.7 - 0.9 of 5.0 |
| dots, 368 wide | 1,233 - 1,284 | 1.81 - 1.89 | 2,390 - 2,520 | 0.7 - 0.9 of 4.4 |
| dots, 512 wide | 1,713 - 1,788 | 1.80 - 1.88 | 2,785 - 2,899 | 0.1 - 0.2 of 3.2 |
| dots, 640 wide | 2,165 - 2,250 | 1.82 - 1.89 | 3,000 | 0 of 2.5 |
| Timer 2, clock / 8 | 695 - 716 | 1.85 - 1.91 | 1,761 - 1,787 | 3.2 - 3.3 of 8 |

Timer 2's four counts are the same to the write on all three consoles, so they are one measurement, not three.

The SCPH-7001 takes all 3,000 in every row. From the system clock to dots the old CPU takes 2,973 - 3,000; why a few are missing we don't know. **An older test shows what that luck looks like.** `timer1-vsync` writes 0101h, 0103h and 0105h over each other, a frame apart, with Timer 0 on dots. In one run on the second SCPH-1001 all three rows ran free; in the other 0101h was taken, 0103h wasn't, and the timer went on stopping in HBlank without a fall to 0. On the first SCPH-1001, by luck, and on the newer consoles each row shows its own mode.

**Mode 1, where it works, isn't the same either.** On the newer consoles the count is set to 0 with the end of HBlank after 261 (finding 58). With the old CPU it goes on to the next tick, reads 262 for a moment, and is then set to 0. In finding 58's count the tick V + 1 still counts and clears, and only V + 2 is lost; the newer consoles lose both.
- `t1-chip` polls the count: of the falls to 0 it saw, 6 - 10 a log come from 262 and 75 - 82 from 261, 2,154 - 2,155 cycles after the 261 on average: a whole line. The SCPH-7001 falls from 261 every time, 539 - 540 cycles after it: HBlank.
- `line-split` times the steps from each count to the next. The last step it ever sees ends at 262 on the SCPH-1000 and first 1001, in all 7 logs, and at 261 on the newer NTSC consoles.
- That moment is short, some cycles at most. In `gpu-a0abort6`'s one whole frame on the first SCPH-1001 262 is seen, and 0 at the next look. `gpu-dma-map` prints the highest count and one more; it has 263 in 1 of its 10 logs and 262 in the others. And only the looks that come right behind the tick can see it. That is probably why `line-split`'s last step is 2.56 to 2.88 cycles shorter than the others; the log doesn't say how often that step was seen.

**How far to trust it.** The first form of this rule came from the logs of older tests: `timer-sync` (the four modes over 0100h: at the VBlank edge 263, no fall in 40 reads), `t1-ticks` (0 falls) and `timer1-vsync`. We wrote it down before opening `gpu-dma-map` and three more tests that write 0103h from the system clock. It said that mode 1 works there; the reading we had before ("these consoles ignore the sync on HBlanks") said that it doesn't. It works: 0 waits timed out in 10 logs, and in `gpu-a0abort8` to `-10` the line count never passes 261, 261 and 261.
That first form let every write that changes the clock be taken. One row stood against it: in `timers_timers` 0007h over 0500h leaves the count at 0 in 6 of 7 logs, and in one of the first SCPH-1001 it ran free, up to 1,353. That test writes at any time, and a quarter of the line is HBlank: `t1-latch` was made for this. What it should show was written down before the runs, and came. For `t02-latch` the forecast took the window for 2 cycles; the counts came out some 7% lower. For Timer 2's way back it was wrong: 2,250 expected.
The part on the way back was made from `t1-chip` and from `t1-way` on the SCPH-1000. `t1-latch` was the test of it, on all three consoles; `t02-latch` tested whether the other two timers do it.
Programmed from this finding's words (`textrules.js`) the rule gives all 34,409 places of `t1-latch` that are wholly taken or wholly kept, all 75 rows of `t1-chip` that begin on HBlanks, and 8,627 of the 8,640 places of `t1-way`; the 13 others lie next to an edge of HBlank, where that test doesn't know its place well enough.
Each of `t1-way`, `t1-latch` and `t02-latch` ran once on each of four consoles, `t1-chip` twice on the second SCPH-1001. Of the newer consoles only the SCPH-7001 ran them; the others show in the older tests that they take the writes.
"System clock" before `gpu-dma-map` and the tests below it is what `state-peek` finds in MODE when a test starts there, 1C00h. The 0500h of `timers_timers` is what the library's start leaves, by its source.
**Mode 3:** `t0-edges` writes it again on every line, with Timer 0 on dots. On the first SCPH-1001 a new wait shows in 122 of 360 lines at 320 wide and 202 at 512, close to the shares in the table; on the newer consoles in every line (counted: 360 and 360 - 361). So a write that isn't taken doesn't begin the wait anew (one log).
**What isn't covered:** the same for Timer 1, a write that is not taken while VBlank already holds the timer, and a display range without any HBlank (finding 55).
Explanation, a guess that fits: the sync bits sit in a latch that the timer's own clock works, and the MODE write holds it open for about 1.9 cycles. A new clock takes over only when the old one is down, so inside HBlank the system clock comes too late for the write. The old bits then stay for the clock's high time less some 1.7 cycles, in all rows: HBlank's 538, and 5, 4, 4, 3 and 2 video clocks of a dot at the five widths. That is made from the same logs, and for the clock / 8 it asks for 5 high cycles of 8, which we haven't seen otherwise.
Extended 2026-12-25: new.
Sure: 12 units, 172 logs with the newer consoles; the claims themselves rest on one SCPH-1000 and two SCPH-1001.
Noticed by: a game that switches Timer 1's sync while it counts lines would lose its line count on such consoles only.
By this rule a way round it is to write 0000h, a line later 0000h again, and then the mode wanted. We haven't tested that by itself.
psx-spx: nothing on this in either text.
Evidence: t1-chip (1000 ×1, 1001 ×1, 1001 #2 ×2, 7001 ×1); t1-way (1000 ×1, 1001 ×1, 1001 #2 ×1, 7001 ×1); t1-latch (1000 ×1, 1001 ×1, 1001 #2 ×1, 7001 ×1); t02-latch (1000 ×1, 1001 ×1, 1001 #2 ×1, 7001 ×1); t0-edges (1001 ×1, 5501 #2 ×6, 7001 ×1, 7502 ×6, 101 ×6); timer-sync (1000 ×1, 1001 ×6); t1-ticks (1000 ×1, 1001 ×1, 1001 #2 ×2); timer1-vsync (1001 ×1, 1001 #2 ×2); line-split (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 9001 ×8, 9001 #2 ×2, 101 ×1); gpu-dma-map (1001 ×10); gpu-a0abort6 (1001 ×1); gpu-a0abort8 (1001 ×1); gpu-a0abort9 (1001 ×1); gpu-a0abort10 (1001 ×1); state-peek (1000 ×1, 1001 ×2); timers_timers (1000 ×1, 1001 ×6, 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).
Left out: timer-sync 5501 ×10, 5501 #2 ×3, 7001 ×6, 7501 ×14, 7502 ×1, 9001 ×10, 9001 #2 ×2, 101 ×1 (finding 58); t1-ticks 5000 ×7, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1 (finding 58); timer1-vsync 7502 ×3 (newer consoles, finding 58); line-split 7502 ×1 (PAL mode); gpu-dma-map 5501 #2 ×10, 7001 ×10, 7501 ×10, 7502 ×10, 101 ×10 (newer consoles, where mode 1 works anyway); gpu-a0abort6 5501 #2 ×6, 7502 ×3, 101 ×6 (newer consoles, findings 58 and 60); gpu-a0abort8 5501 #2 ×6, 101 ×6 (newer consoles); gpu-a0abort9 5501 #2 ×6, 101 ×6 (newer consoles); gpu-a0abort10 5501 #2 ×6, 101 ×6 (newer consoles); state-peek 5501 ×2, 5501 #2 ×4, 7001 ×2, 7501 ×4, 7502 ×2, 101 ×1 (newer consoles); timers_timers 5000 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1 (the other rows and consoles are in findings 57, 58 and 62).

### 61. Paused in HBlank, Timer 0 counts the display range, less one cycle

**In sync mode 0 on the system clock Timer 0 counts a line's display range, in whole dots of the width that is set and rounded to 4 of them (finding 55), and about one cycle less than that.** NTSC and PAL mode give the same, because the range is in video clocks.

| Range | Video clocks | in cycles | `timer-sync`, NTSC mode | PAL mode |
|---|---|---|---|---|
| 260h to C60h, 512 or 320 wide | 2,560 | 1,614.77 | 1,613.50 - 1,614 | 1,613.56 - 1,613.81 |
| 400h to A00h, 512 wide | 1,540 | 971.38 | 970 - 970.50 | 970.25 - 970.50 |
| 400h to A00h, 320 wide | 1,536 | 968.86 | 967.50 - 968 | 967.81 - 967.93 |
| 260h to C60h, SCPH-7502 | 2,560 | 1,629.63 | 1,628.62 | 1,628.68 |
| 400h to A00h, 512 wide, SCPH-7502 | 1,540 | 980.32 | 979.25 | 979.25 |

With C60h the count is 0.77 to 1.27 short of the range.
400h isn't a whole number of 512-wide dots (5 video clocks). There the range goes from dot 204 to dot 512, which are 308 dots and 1,540 clocks. All these widths are multiples of 4 already; the test has none that isn't. `t0-hreset` has two, and there Timer 0, read just behind Timer 1's tick, stands 12 to 12.98 cycles over the rounded range in every row, the poll's own time. **Which width was set is our reading, not these logs':** the test takes the one it finds. Other tests print it, and find 512 where the program that starts our tests ran, from October 8 on; the sessions before had another loader, and fit 320.
Corrected 2026-12-25: our draft rounded both ends down to a dot, which is the same in these rows and wrong in others.
Sure: 10 units, 71 logs.
Noticed by: programs that measure the width of the picture with Timer 0.
psx-spx: both texts give the mode, and the rounding for the pixels shown, not for the timer.
Evidence: timer-sync (1000 ×1, 1001 ×6, 5501 ×10, 5501 #2 ×3, 7001 ×6, 7501 ×14, 7502 ×1, 9001 ×10, 9001 #2 ×2, 101 ×1); t0-hreset (1001 ×1, 5501 #2 ×6, 7001 ×1, 7502 ×3, 101 ×6).

### 62. Where Timer 0's sync edges are

**Timer 0's HBlank begins with Timer 1's tick and ends where the next line's range begins (finding 55). On the system clock Timer 0 stops, starts and goes to 0 at these places. On the dot clock it starts about 2 dots after the range's begin and counts on for about 1 dot after its end, so a line paused in mode 0 counts one dot less than the range has.** `t0-edges` finds stop, start and setting to 0 in each of 360 lines, in cycles after the tick was seen.

| Mode, 320 wide, range 260h to C60h | Edge | System clock | Dot clock, as the test sees it |
|---|---|---|---|
| 0 | stops, at the next tick | 2,142.80 - 2,143.33 | 2,160.46 - 2,161.26 |
| 0 | runs on | 528.83 - 529.46 | 540.72 - 541.23 |
| 1 | set to 0 | 529.85 - 530.36 | 543.70 - 544.60 |
| 2 | set to 0, stops | 543.58 - 544.02 | 546.10 - 547.30 |
| 2 | runs, at the next tick | 2,143.74 - 2,144.29 | 2,150.20 - 2,151.16 |
| 3 | runs | 529.05 - 529.58 | 540.78 - 541.28 |

**System clock.** Each figure is the spread of the means of the logs. The next tick is 2,152.5 cycles after the last, so by the first row the test sees a tick 9 to 10 cycles late. From the range's end to its begin in the next line are 537.7 cycles, and 529 and those 9 to 10 come to that. At 512 wide it is the same: 528.86 - 529.78, and the SCPH-7502 has 533.83 - 533.93 where its slower video clock wants 5 more. At 368 wide, where the range is rounded up by 2 dots, HBlank is that much shorter: `t0-hreset` finds the setting to 0 after 524.92 - 525.44 cycles there and after 536 at 320 wide.

**Dot clock.** Three things in those figures are the test's own. A stop is dated by the first read that shows the last count, half a pass of the loop late, some 13 cycles; a start half a dot late; and in mode 2 the count stays at 0, so its setting to 0 is dated by the first read that shows it. Without them the timer starts some 9 cycles behind the system clock's place at 320 wide and some 6 at 512, which is 2 dots, and stops a dot behind it. A count that needs no edge says the same: `timer1-vsync`, 512 wide, mode 0, gives 8,176 - 8,177 dots in 16 lines, 511 a line, where the range has 512. And `t0-hreset`, 320 wide, reads 318.72 - 319.37 just behind the tick, not 320.
- **Mode 3 keeps MODE at 0007h** after it has begun to run: `timer-sync` reads 0007h at once and 3 lines later. Until HBlank ends the counter is 0.
The SCPH-7502 has the dot clock's start in mode 0 at 545.78 - 545.90. The SCPH-1001 is left out of the dot column (536.01 for that edge, and 320.30 at the tick). In its one log only part of the lines show each mode, see Open.
Extended 2026-12-25: new.
Sure: 11 units, 98 logs; NTSC mode only.
Noticed by: games that time something inside a line by Timer 0.
psx-spx: the dev text has the setting to 0 "at the end of each Hblank" and HBlank as what lies outside GP1(06h)'s range. No text gives the dot clock's delay.
Evidence: t0-edges (1001 ×1, 5501 #2 ×6, 7001 ×1, 7502 ×6, 101 ×6); t0-hreset (1001 ×1, 5501 #2 ×6, 7001 ×1, 7502 ×3, 101 ×6); timer-sync (1000 ×1, 1001 ×6, 5501 ×10, 5501 #2 ×3, 7001 ×6, 7501 ×14, 7502 ×1, 9001 ×10, 9001 #2 ×2, 101 ×1); timer1-vsync (1001 ×1, 1001 #2 ×2, 5501 #2 ×3, 7001 ×1).
Left out: timer1-vsync 7502 ×3 (PAL mode with another range); timer1-vsync 1001 #2 ×1 (its writes to Timer 0 on dots weren't taken, finding 59).

## The timers: counting, writing, reading

### 56. A write to Timer 1 behind the tick waits for the next line's

**On the HBlank clock Timer 1 has no memory of the line. If MODE is switched to HBlanks, or the counter written, before the tick, that line still counts; one cycle later it doesn't. The place is the end of the display range, as for the tick itself, and the same on old and new consoles.**

Timer 0 is set to 0 at X1 and serves as the clock; the write goes out when it reads s, and s moves by one cycle a try:

| Range, width | First s at which the switch to HBlanks loses the line (`t1-first-edge2`) | Last s at which a counter written 0 still gets it (`t1-count-edge2`) |
|---|---|---|
| 260h to C60h, 320 | 1,594 - 1,595 | 1,593 - 1,594 |
| 260h to C60h, 256 | 1,594 - 1,595 | 1,593 - 1,594 |
| 260h to C60h, 640 | 1,594 - 1,595 | 1,593 - 1,594 |
| 260h to A60h, 320 | 1,271 - 1,272 | 1,270 - 1,271 |
| 260h to C60h, 320, SCPH-7502 | 1,609 | 1,608 - 1,609 |
| 260h to A60h, 320, SCPH-7502 | 1,283 | 1,282 - 1,283 |

The ranges are 1,614.8 and 1,291.8 cycles long, and 1,629.6 and 1,303.7 on the SCPH-7502. The steps lie 20.8, 20.8, 20.6 and 20.7 cycles before the ends, the same each time. We take that for the way from the read of Timer 0 that gave s to the write's arrival; nothing here measures that way. What is shown is that the step moves with the range's end, to a quarter of a cycle. That one step moves by a cycle between passes is the phase of the two clocks.
Extended 2026-12-25: new.
Sure: 10 units, 30 logs.
Noticed by: programs that set Timer 1 to 0 in each line's interrupt.
psx-spx: nothing on this in either text.
Evidence: t1-first-edge2 (1000 ×1, 1001 ×1, 5000 ×3, 5501 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×3, 7502 ×1, 9001 ×1, 101 ×1); t1-count-edge2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1).

### 60. A read of a timer can come out too low while the timer counts HBlanks or dots

**Now and then a read of Timer 1 on the HBlank clock is lower than the read before it, though the counter never went back. The wrong number is a mix of the bits of the old and the new one.** It happened on 9 of the 10 units that ran `pal-line`; the tenth, an SCPH-101, has a single log. Timer 0 on the dot clock does it too.

`pal-line` reads Timer 1 in a loop and adds 65,536 each time a read is lower than the last. The counter runs free, it can't wrap in 64 frames, so every 65,536 too many in the sum is one such read. Counted that way, over 384 frames a log:

| Console | Reads lower than the one before, all logs together | Logs that have any |
|---|---|---|
| 1000 | 5 | 1 of 1 |
| 1001 | 8 | 4 of 6 |
| 5501 | 11 | 4 of 6 |
| 5501 #2 | 19 | 3 of 3 |
| 7001 | 8 | 2 of 6 |
| 7501 | 53 | 6 of 8 |
| 7502 | 6 | 1 of 1 |
| 9001 | 22 | 5 of 6 |
| 9001 #2 | 13 | 1 of 2 |
| 101 | 0 | 0 of 1 |

The spread between runs of one console is as large as that between consoles. The console's crystals don't matter: the SCPH-7501 and 9001, whose two clocks come from one, have them as often as the others.

**What the wrong numbers look like.** `gpu-a0abort6` and `gpu-a0abort7` print Timer 1 at its changes: every count up to 14 and from 224 on, and between them only what isn't one more than the last or comes at an unusual place in the line (1,085 and 1,088 rows on these units). Six reads, on two units, are wrong, and the next read is right again:

| Unit | The count went | Read between | Both numbers' common bits |
|---|---|---|---|
| SCPH-5501 #2 | 29 to 30 | 28 | 28 |
| SCPH-5501 #2 | 117 to 118 | 116 | 116 |
| SCPH-7502 | 95 to 96 | 79 | 64 |
| SCPH-7502 | 191 to 192 | 128 | 128 |
| SCPH-7502 | 217 to 218 | 216 | 216 |
| SCPH-7502 | 103 to 104 | 96 | 96 |

In five of the six only the bits that are 1 in both numbers were seen: the bits that fall are gone before the bits that rise are there. In the third some that fall were still there. So the wrong number is low, never high, in these six.
Three logs of `t1-ticks` show such reads too, as a fall where nothing resets the counter.
**Timer 0.** `t0-edges` finds the place where the count goes down. On the dot clock in mode 1 it finds 54 lone ones away from HBlank's end, in 26 of 38 rows (each log has one row at 320 wide and one at 512), on the system clock 0 in 40. The SCPH-1001 has 9 more in its 2 rows, but there the mode itself comes and goes (see Open), so they may be something else. Most of them are near 4, 32, 64, 128 or 256 dots below what the line's count should be (`lowt0.js`). The other modes are not counted here.
Corrected 2026-12-25, after a second reader: our draft said that no test keeps the wrong values.
Sure: 10 units, 78 logs. How many reads were made isn't in the logs, so there is no rate.
Noticed by: anything that unwraps Timer 1 by "lower than before", as `pal-line` does. A frame of 1,287 lines isn't a frame of 1,287 lines.
psx-spx: both texts warn of it: "Reading the Current Counter Value can be a little unstable" when the clock is the dots or the HBlanks, and advise to read until two reads agree. That is what this is.
Evidence: pal-line (1000 ×1, 1001 ×6, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); gpu-a0abort6 (5501 #2 ×6, 7502 ×3); gpu-a0abort7 (7502 ×6); t0-edges (1001 ×1, 5501 #2 ×6, 7001 ×1, 7502 ×6, 101 ×6); t1-ticks (5501 #2 ×2, 7502 ×1).
Left out: t1-ticks 1000 ×1, 1001 ×1, 1001 #2 ×2, 5000 ×7, 5501 ×2, 5501 #2 ×4, 7001 ×6, 7501 ×5, 9001 ×2, 9001 #2 ×2, 101 ×1 (no such read shows; the test keeps only each step's tightest place, so most wrong reads leave no trace); gpu-a0abort6 1001 ×1, 101 ×6 (no such read).

### 63. On the dot clock a written counter starts as on the system clock, about a cycle later

**After a write to Timer 0's counter or to its MODE the dot clock's count starts about a cycle later than the system clock's would. MODE and counter do it alike, so a MODE write doesn't swallow the first dot.**

The tests read Timer 2, write 0 to the counter or 0100h to MODE, wait, and read Timer 0 and then Timer 2, at pseudo-random phases, 64 tries for each wait. The count is laid against the cycles between the two reads of Timer 2. A straight line through the mean counts of all waits of 24 cycles and more meets 0 here, by console:

| Console | Counter written, 320 wide | 256 wide | MODE written, 320 wide | 256 wide |
|---|---|---|---|---|
| 1000 | 11.1 | 11.3 | 11.2 | 11.2 |
| 1001 | 11.1 - 11.2 | 11.3 | 11.1 - 11.2 | 11.2 |
| 5501 #2 | 11.1 - 11.2 | 11.2 | 10.9 - 11.0 | 11.1 - 11.2 |
| 7001 | 10.9 | 11.1 | 11.2 | 11.2 |
| 7501 | 10.9 - 11.0 | 11.1 - 11.2 | 11.2 - 11.3 | 11.1 - 11.3 |
| 7502 | 10.9 - 11.0 | 11.2 - 11.3 | 10.9 - 11.0 | 11.2 |
| 101 | 11.0 | 11.1 | 11.3 | 11.4 |

Nearly all of the 11 cycles is the test's own: the way to the write, the write, and the read of Timer 2 behind that of Timer 0. `counter-store` has the same with the system clock. With three no-ops between write and read, which are the three instructions of this test's shortest wait, a counter reads 2 there. This test's shortest wait stands at 12 cycles, so on the system clock the line would meet 0 at 10. The dot clock is a cycle or a little more behind that. The figures differ by nothing that goes with the kind of write or the console.
Extended 2026-12-25: new.
Sure: 11 units, 66 logs. The dot clock itself: 7 units; the others ran `counter-store` alone.
Noticed by: short waits timed on the dot clock.
psx-spx: the dev text says that the counter stays 2 clock cycles at the written value, not which clock's; nocash's has nothing on it.
Evidence: t0-dot-write2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1); t0-dot-modewrite (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1); counter-store (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).
Left out: t0-dot-write 1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1 (the first version of t0-dot-write2, without its random wait between two tries).

### 44. Timer 2's divider by 8 runs on through every write

**Neither a write to the counter nor one to MODE restarts the divider of Timer 2's clock / 8.** After a write the first step comes 1 to 8 cycles later, wherever the divider stood.

`timer-sync` writes at 32 pseudo-random moments for each wait of K no-ops and counts how many reads give 1 or more:

| K | Counter written: median (range) of the logs | MODE written |
|---|---|---|
| 0 | 9 (2 - 9) | 0 (0) |
| 2 | 13 (9 - 15) | 5 (3 - 6) |
| 4 | 25 (23 - 30) | 18.50 (12 - 19) |
| 8 | 32 | 32 |

A divider that the write restarts would give 0 up to some K and 32 from there on. The slow rise is what a free one gives. The MODE row lies lower because one instruction less stands between that write and the read. The bumps in it are the 32 moments, which are the same in every log and no even sample; don't read a rule out of them.
Extended 2026-12-25: the SCPH-1000, the 101 and second units of two models.
Sure: 10 units, 54 logs.
Noticed by: music drivers that start Timer 2 / 8 anew for each note: up to 8 cycles of play.
psx-spx: both texts have the clock; nothing on the divider's phase.
Evidence: timer-sync (1000 ×1, 1001 ×6, 5501 ×10, 5501 #2 ×3, 7001 ×6, 7501 ×14, 7502 ×1, 9001 ×10, 9001 #2 ×2, 101 ×1).

### 51. With reset at target a lap is 8T on the system clock / 8, T + 2 on the system clock

**Timer 2 on the system clock / 8 with target T comes round every 8 x T cycles, exactly, whether somebody reads it or not. On the system clock itself it is T + 2.** Over a lap at / 8 the value T lasts one cycle and the value 0 seven.

| `timer2-lap` | Lap less the rule |
|---|---|
| / 8, T = 8000h, watched in every way | -0.25 to 0.54 |
| / 8, T = 1000h | -0.07 to 0.05 |
| / 8, T = 100h | -0.03 to 0.05 |
| / 8, T = 10h, all but the two rows that poll a flag | -0.23 to 0.03 |
| system clock, T = 1000h | 2 - 2.01 |
| wrap at FFFFh, system clock | -0.05 to 0 |
| / 8, T = 10h: cycles at value T | 0.93 - 1 |
| the same, at value 0 | 7 - 7.06 |

The two rows of T = 10h that poll a flag measure 12 laps only, and the poll at both ends makes them 0.45 to 0.75 short.
Extended 2026-12-25: rested on one SCPH-5501, now on 7 units.
Sure: 7 units, 11 logs.
Noticed by: music drivers. A target that is off by one count at / 8 is a wrong tempo.
psx-spx: nocash's text says that the counter goes "up to (including)" the target, which would be T + 1 counts. The dev text has T + 2 cycles and T x 8, as here.
Evidence: timer2-lap (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1).
Left out: two of the SCPH-1000's 28 laps are off. T = 10h with the flag in MODE polled came out 2.79 cycles too long. The one with T = 100h with the flag in MODE polled, came out 24.03 cycles too long, which is one and a half laps in 128: the test missed a flag there. That console's cycles at T and 0 are 1 - 1.40 and 6.59 - 7.

### 64. A counter written above its target runs on to FFFFh, and only MODE bit 5 makes the wrap an interrupt

**With reset at target set, a counter written to T + 1 or more doesn't go back to 0: it counts on past the target towards FFFFh. Written to T itself, it does reset. An interrupt at the wrap needs MODE bit 5; bit 4 or bit 3 alone gives none.** Timer 2, on both clocks.

`timer-edge` writes the counter to T - 1, T, T + 1, T + 2, T + 3 and T + 8 with T = 1000h, and looks 2T counts later. The first two were reset, the other four ran on, on the system clock and on / 8, in each log (8 rows run on). Then it writes FFF0h with the target far below, with eight settings of MODE's bits 3, 4 and 5: an interrupt came in the 8 rows that have bit 5 and in none of the 8 others.
The interrupt is seen in I_STAT with I_MASK at 0.
Extended 2026-12-25: new.
Sure: 7 units, 7 logs, one run each.
Noticed by: programs that write the counter by hand while a target is set: the next interrupt is then a whole wrap away.
psx-spx: the dev text says it for the counter above the target ("make the counter run until FFFFh and wrap around"); its bit list has the two interrupt bits. Both hold here. Neither says what a counter written equal to the target does.
Evidence: timer-edge (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).

### 65. A target can be raised over a count that was above it, and a counter write after the target's interrupt stays

**On two units, one run each: with the old target at 100h, writing the counter to 1000h and the target to 2000h gives the next interrupt at 2000h, in either order of the two writes. A counter written right after the interrupt at the target keeps what was written, though a read right behind the write can still give 0.**

- **Order (Timer 2):** the first of five interrupts comes 24 times out of as many after the FD3h to FFEh counts that are left from 1000h to 2000h, less what the writes themselves took. The next ones follow about 2000h counts apart; the loop looks only every 54 cycles or so, too seldom for the 2 of finding 51.
- **Keep (Timer 2 / 8, 0 to 12 no-ops behind the poll; Timer 1 on HBlanks, up to 1,500 cycles behind it):** in all 24 rows of each log the counter had gone on from 1234h at the second look. At the first look, right behind the write, 2 of the SCPH-5501's 8 rows with Timer 1 on HBlanks gave 0000h, and the test calls them LOST; three lines later they stood at 1237h like the others. The reset at the target doesn't come late and wipe a written value.
Extended 2026-12-25: new.
Sure: 2 units, 2 logs.
Noticed by: drivers that set the next target inside the interrupt.
psx-spx: nothing on the order in either text.
Evidence: timer-tgt2 (5501 #3 ×1, 7001 ×1).

## Open

- **Timer 0 on an SCPH-1001.** Two logs, one unit. In `t0-hreset` Timer 0 was set to 0103h, then to 0000h, and in all 300 lines behind it still went back to 0 at every HBlank; on the other four consoles it ran free. In `t0-edges` a new sync mode on the dot clock showed in a part of the 360 lines only: at 320 wide in 292 in mode 0, 259 in mode 1 and 122 in mode 3. In 13 to 15 lines of mode 1 the timer still stopped as in mode 0, the mode before. Finding 59 explains the first: from dots back to the system clock about one write in six leaves the old sync. It explains mode 3 too, which the test writes again on every line. Modes 0 and 1 are written once for all 360 lines, and there the lines still differ: that isn't explained. `t0-edges` on the other two consoles with the old CPU would be a start.
- **More of finding 59.** A kept mode 3 on Timer 1: does its wait begin anew, or go on as on Timer 0? A write that is not taken while VBlank already holds the timer; Timer 1 with a range that gives no HBlank at all; and where in the clock / 8 Timer 2's window lies.
- **A range three dots over a multiple of 4** (finding 55). The formula rounds it up; no test has one.
- **The place of the field bit's change** on more than one console, and with another Y2 (finding 53). `gpu-stat-field1` on more units would do the first; a test for the second has to set GP1(07h).
- **Tick 0 with the old CPU** (finding 58). When MODE brings Timer 1 from the system clock into mode 0 just behind the VBlank edge, the newer consoles lose tick 0. The three with the old CPU count it, and we don't know why.
- **How often a read is wrong** (finding 60), and whether a number can come out too high. A test that counts its reads and keeps the wrong ones would tell.
- **Four odd rounds in `pal-dots`** (finding 8), 7 to 16 dots off.
- **Crystals and warmth** (finding 52): one pair of consoles, from cold to an hour later.
- **The interrupt controller.** This chapter has no finding of its own for it. One-shot and toggle mode, MODE bit 10, two interrupts in one cycle, and the place of IRQ0 to the cycle aren't measured by any test with a public log. How many instructions run before an interrupt is taken is in [the CPU chapter](cpu.md).

One test on this chapter's subject, on byte writes to the timers and I_MASK, has no public log yet and isn't cited.

## What cost us the most time

**A frame that was a share of our own loop.** `pal-line` gave 566,108.23 cycles, the same in 23 logs on four models, and we took it for the frame. It is the frame and a 64th of the way our polling loop had moved between the first look and the last. That 23 logs agree says that the loop is the same, not that the number is right (finding 3).

**An alternation that was ours.** On the newer consoles lines read half a cycle long and half a cycle short by turns, clean over 10,000 frames. We looked for 3,412 and 3,413 video clocks. It is a clock that counts whole cycles against a line of 2,152.5 (finding 4).

**Two kinds of consoles that were two loaders.** Bit 31 led by 5.8% of a line in the first sessions and 8.7% in the later ones, on the same consoles. Nothing had changed but the program that loads the tests, and with it GP1(06h). A test must set every register that it depends on (findings 9 and 55).

**"The oldest consoles ignore the sync."** `timer-sync` showed it, seven logs, four modes. Then other tests used the same mode on the same console, and it worked. The difference is what MODE held before. And once it worked, it worked in another way than on the newer consoles, which we took for a failed forecast at first. Then the rule "a write that changes the clock is always taken" had one row against it, and we left that row standing apart. The row was right: a quarter of each line is HBlank, and there the write isn't taken. A test that writes at every place of a line settled in an evening what seven old logs couldn't. And "the oldest consoles" was two chips: the second SCPH-1001, which has one old and one new, says which (finding 59).

**Five dots on the wrong side.** The distance from Timer 1's tick to bit 31's change fits a rule with the 5 dots before the change as well as one with the 5 dots behind the range's end. Nearly all our tests measure only that distance, and at widths that are a multiple of 4 dots. We had a rule that fitted 583 rows and was wrong; the rows that didn't fit stood in the text as "we don't know why" (finding 55).

**Frames of 1,287 lines.** They come up now and then in tests that count lines, and look like a broken run. Each is one read of Timer 1 that was lower than the one before (finding 60).

**A second reset that was a wrap.** While writing this chapter we took the second fall in `t1-gate`'s SCPH-7502 log for the end of VBlank. It is the counter's own wrap: it comes 65,536 cycles after the first (finding 57).

## Against other emulators

What two emulators do differently from the consoles, read in their source, **by reading, not run**. Only points that stand in one place of the source and that software could notice. Both have much of this chapter right, partly from measurements on other consoles: the line lengths, the fields, the VBlank latch, GP1(00h)'s restart, bit 31 in VBlank, the lap of T + 2 and of 8T.


### PCSX-Redux

**Commit bcf5b3ea403926dd17688ab152bd28d552cd4efc, `src/core/psxcounters.cc` and `gpu.cc`.** What differs:

| Where | What it does | Consoles |
|---|---|---|
| `recalculateRate` | on the dot clock Timer 0 counts the exact share, 426.56 dots a line at 320 wide | finding 8: whole dots, 426 |
| `hblankEnd` | takes X1 and X2 as they are | findings 55 and 61: the begin on a whole dot, the width to 4 dots |
| `update`, `startLine` | HBlank begins with the line itself, whatever X2 is, so tick and bit 31 come together | finding 55: the tick is 5 dots behind X2, the change at the line's end |
| `calculateHsync` | one video clock for all NTSC consoles, 53.693175 MHz, a line of 2,152.55 cycles | findings 3 and 52: 2,152.5 on boards with one crystal |
| `blankingEnds` | on the HBlank clock too, mode 1 clears Timer 1 with VBlank's last line, and the next tick counts | finding 58: a tick later, and two ticks are lost; 59 for the old CPU |
| `writeMode` | takes the sync bits from every write | finding 59: not with the old CPU |

### DuckStation

**Commit b09d761f37907686ed7598c05eefd361e4cc29f0, `src/core/timers.cpp` and `gpu.cpp`.** What differs:

| Where | What it does | Consoles |
|---|---|---|
| `UpdateCRTCHBlankFlag` | HBlank is what lies outside 488 to 3,288 video clocks (3,300 in PAL mode), whatever GP1(06h) says | findings 55 and 61: outside the range. An empty range gives no tick |
| `SetGate` | in mode 2 Timer 1 keeps its count when VBlank ends; a comment there asks for a test | finding 57: it goes to 0 and stays there |
| `SetGate` | mode 3 clears MODE's bit 0 when the counter begins to run | findings 57 and 62: it stays 1 |
| `SetGate` | acts with VBlank's line on the HBlank clock too, and loses no tick | finding 58 |
| `GetCRTCSubTicksPerSystemTick` | 715909 to 451584 for every NTSC console, a frame of 566,120.8 cycles | finding 3: 566,107.5 on boards with one crystal |
| `WriteRegister` | takes the sync bits from every write | finding 59: not with the old CPU |

