# CD-ROM drive

What the drive does as the console sees it: answer times, sector delivery, the sector buffer, Pause, seeks, where the head sits, disc geometry, spin-up, speed changes, the lid, audio discs, an empty drive, the licence strings, and the CD side of DMA. Everything here was measured on real consoles, from outside, with test programs. Nothing is taken from an emulator or from the program inside the drive. Findings 3, 37, 38 and 42 read bytes of the drive's RAM with a test command that psx-spx documents (Test 19h,60h). They report what the bytes did, not what they mean. The choice of the byte in finding 37 did come from knowing the drive's program.

Each finding names its tests (`hwtests/<name>`) and its logs (`consoles/<model>/<session>/<name>-...txt`). Findings 1 to 42 keep the numbers they had on 2026-11-19. A finding changed since then says so in a line that starts with "Corrected" or "Extended". Without such a line the old claim stands, with more runs. New findings start at 43. A line "Left out" names the public logs of the same test that a finding does not use, and why.

`cd.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `check.js` opens the logs again and checks every number.

## How this page was checked

A program checks every number against its log (below). That does not check what a number is called. So on 2026-12-25 every one of the 71 findings was worked out again, from the logs and the tests' sources, by an AI that had never seen this work. Four of them did it. The first two drew 15 findings each by lot. The other two took the rest one by one. Nearly all the arithmetic held. What a number was said to measure often did not: a real fault was in 6 of the first 15, in 4 to 6 of the second 15, in 5 of the next 21 and in 13 of the last 20. (The last count takes in narrow ones, such as a wrong title.) All of these are corrected, and a changed claim says "Corrected". A few objections did not hold against the logs, and there the page stands. Then two of those readers, who had not written the corrections, checked them against the logs. They found faults in six of them, and those are corrected as well (findings 5, 28, 43, 50, 61 and 71). A reader checked these last ones too. So every correction has been checked by a reader who did not write it. No person has checked the page line by line.

## How to check

In a checkout of this repository, open a terminal in the folder this page is in. With Node.js 15 or newer and nothing else installed:

`node check.js`

It opens every log this chapter uses, takes each number out again and compares it with the one in `cd.json`. Every numeral on this page must be one of that finding's numbers there. It also counts the consoles and runs of every evidence line again. A number that does not fit is printed as WRONG, a missing log as MISSING. The last line says "everything OK" or how many are bad. NOTE marks a setting typed by hand that was not found in the test's source, and NEW counts runs added after this page was written. Neither is an error. With `--all` it prints the good ones too, each with its test and its recipe. `node recheck.js` works some of the findings out a second time, with code that shares nothing with the first.

## What an emulator should do

The fifteen rules that matter most. Each number is a finding with its table, its evidence and what is not known.

1. **Answer times have a floor and a tail.** A first response takes at least about 18,400 cycles, about 40,000 on average, and now and then more than 100,000. (2)
2. **One interrupt at a time.** While one is pending, the drive raises no other and does not look at a new command. A command written meanwhile is timed from the acknowledge. The work of an Init or a Pause goes on behind its held INT3, and its INT2 comes mostly 0.2 to 1.1 ms after the acknowledge. (9, 12, 13, 44)
3. **A command and a sector race.** A Getstat written 100,000 cycles before a sector is due is answered first, one written 20,000 before comes after the sector's INT1. Half win at about 46,000. (11)
4. **Eight sector slots.** After a silence INT1 shows the slot after the last one read, then the newest sector. GetlocL gives the newest. (14, 15)
5. **Sectors come on a steady clock.** Put the jitter on each sector's own time, not on the interval. (10)
6. **One turn holds sqrt(89.73 + 0.0012058 x LBA) sectors.** Seeks, Pause, Init and spin-up all move in turns. (43, 23, 32)
7. **The head never stands still.** After a SeekL it reads on to the target + 2, falls back one turn and repeats that. On about one spin-up in eight it falls back at the target. GetlocP shows it. (47, 24, 46)
8. **A short seek ends when the target comes round:** d - 1.2 sector times plus whole turns at 1x, where d is the distance from the head at the command. On a disc with the long lead (rule 13) take d - 0.2. If the head has to jump, it needs at least about 5.2 sector times, on the 1001 and 5501 about 6.2. A target that comes sooner costs one or two sectors more, or two turns. (48, 22)
9. **Up to about 790 tracks a seek is only hops of 100 to 125 tracks. From about 840 on it is one sled move, which lands off the target, then hops.** Outward from the start of the disc it mostly lands past, inward and outward from the middle mostly short, and beyond 15,700 tracks nearly always short. A hop takes about 34 ms at 1x and 25 ms at 2x. The sled's own time is not known; take the totals from the table. (50, 49, 26)
10. **A Pause takes one turn less 1 to 1.8 sectors,** less 3.5 or 4.6 right after a read's first INT1. It is longer farther out. Before a ReadN's first INT1 or a SeekL's INT2 it is refused with INT5, 80h. (19, 8)
11. **A command during a SeekL cancels the seek's INT2.** The seek itself goes on. (7)
12. **After a speed change the next move waits for the disc:** about 0.7 s after the Setmode to 2x, 0.62 s to 1x, counted from the Setmode, not from the move. That is near the start of the disc. Farther out the change is shorter. (35, 51)
13. **GetlocP runs ahead of the data** by about 1.5 or 2.6 sectors, by disc. Once a read has delivered a sector, GetlocL during a SeekL is refused with 80h, also after Pause and Init. After a restart of the disc it may be answered. (45, 29)
14. **Spin-up takes 1.2 to 2.2 s by console after a Stop at 1x, and ReadTOC up to 9.0 s by place.** After a Stop made at 2x the 1001 takes 2.25 s and the 5000 2.71 s. On a disc turning at its start, and if nothing moved the head in between, an Init ends at the next whole turn after its INT3, counted from the end of the Init before. After 1 s of rest 65 of 282 missed that turn and came about one later. From 10:00 it takes about 0.5 s, from 50:00 about 1.0 s. (30, 31, 27, 33, 34)
15. **With no disc in, Init completes in about 2.2 ms,** and GetID gives INT3, then INT5 with 08h 40h. (56)


## Contents

- **How this page was checked**
- **How to check**
- **What an emulator should do**
- **Conventions**
- **The drive and its clock**
  - 1: The controller reports a version date, a region and three chip names, and they separate the models
  - 3: The drive runs from its own oscillator, and on the oldest boards it is slower
  - 42: The drive's tick counter (RAM 60h) runs at 839 to 1,008 a second
- **Commands and their answers**
  - 2: A command's first response arrives 0.5 to 6.4 ms after the write, and the spread is wide
  - 4: Second responses come at fixed delays after the first
  - 9: A command written behind an unacknowledged interrupt waits for the acknowledge, then takes about its usual time
  - 44: A second response held behind a late acknowledge comes 0.16 to 5.7 ms after the acknowledge, not at once
  - 18: The interrupt flag can read half-set on early consoles
  - 5: Init written with parameters is refused: INT5, error byte 20h
  - 6: MotorOn sent during a read is refused, and the next sectors carry the error bit
  - 59: Register details that need no timing
  - 60: A store to a CD register costs the CPU nothing until the write queue is full
- **Sector delivery and the buffer**
  - 10: Sectors arrive on a steady clock with up to about ±34,000 cycles of jitter per interval, at both speeds
  - 11: A Getstat written just before a sector is due beats it only if it is early enough
  - 12: A sector that waited behind a command's INT3 is announced about 16,000 cycles later
  - 13: A sector that is already due follows a command's INT3 at once, if the INT3 is acknowledged within about 2,500 cycles
  - 17: After a long-held INT1 is acknowledged, the next one follows about 32,000 cycles later, with a wide spread
  - 14: The buffer holds eight sectors; INT1 shows the slot after the last one read, then the newest sector
  - 15: GetlocL after a delay reports the newest sector, not the one whose INT1 is pending
  - 16: How much of a sector is read, 3 bytes or most of it, does not change which sectors come next
  - 58: A sector left half-read stays in front of the next one, even across an Init
  - 64: A Setmode and a ReadS without waiting for the answer
- **Pause and the read after it**
  - 19: A Pause takes one turn of the disc less a fixed number of sectors, so it is longer farther out
  - 8: A Pause is refused until the read's first sector or the seek's INT2 has come: INT5, error 80h
  - 65: GetlocP is answered slowly at several moments after a Pause, before the head jumps back: up to 7.3 ms
  - 20: A ReadN after a Pause resumes one sector before the last one, except in one state after a hand start
  - 21: A new read started a few sectors ahead of a reading drive arrives when the sector comes round, or a turn later if it was just missed
- **The disc and the head**
  - 43: Sectors per turn: turn² = 89.73 + 0.0012058 x LBA
  - 45: The subchannel Q runs about 1.5 or 2.6 sectors ahead of the data, depending on how the disc was pressed
  - 24: The idle head plays a stretch of about one turn over and over
  - 47: The hold after a SeekL: the head reads to target + 2, or on some spin-ups only to the target, then jumps back one turn
  - 46: When a SeekL's INT2 comes, GetlocP is usually one sector before the target and GetlocL two
- **Seeks**
  - 48: A short seek ends when the disc brings the target round: a rule for its time
  - 22: A SeekL a few sectors ahead waits for the sector: INT2 comes about n - 0.2 sectors after the command
  - 23: The same seek takes one of a few separate times, sectors and disc turns apart
  - 49: SeekL times by distance, speed and place
  - 26: Long seeks take 0.2 to 1.6 s and repeat only loosely
  - 50: A seek of up to about 790 tracks is hops only, a longer one a sled move that lands short or past, then hops of 100 to 125 tracks
  - 25: Where the first jump of a medium seek lands depends on the unit and, on most units, on a long seek made before
  - 52: Where a 40-track jump lands swings by several tracks with the angle of the disc
  - 7: A command written during a SeekL cancels the SeekL's INT2
  - 29: Whether GetlocL is answered during a SeekL is a state of the drive: a read turns it off, some restarts of the disc turn it on
  - 28: The lead-out of pressed discs can be sought far past the end the table of contents gives
- **Speed changes**
  - 35: A read or seek sent soon after a speed change completes at a fixed time after the Setmode, not after its usual time
  - 51: After Setmode changes the speed, GetlocP stands still until the disc has reached it: 0.2 to 0.6 s
  - 63: A CD-R at double speed: some drives cannot
  - 30: Spin-up time differs by model, from 1.2 s to 2.2 s
  - 31: After a Stop made at double speed, the 1001 and 5000 take 1.7 to 1.8 times as long to spin up again
  - 32: Spin-up times fall in clusters one disc turn apart
  - 33: An Init sent right after another Init takes about 124 ms, right after a read or a seek longer, and after a Stop the spin-up time
  - 34: An Init's INT2 comes about a whole number of turns after the last Init's INT2; after one second idle that is either 5 - 9 ms or 107 - 161 ms
- **The lid**
  - 36: Lid open and shut: the motor stops within half a second, and the drive answers again 6.4 to 6.6 s after the lid shuts
  - 37: After the lid shuts the first position comes at 6.1 to 7.8 s, and a byte of the drive's RAM shows a stage before it
  - 38: A European console with an American disc took 14 to 15 s to answer after the lid shut
- **Table of contents, region, licence strings**
  - 27: ReadTOC takes 0.6 s from the start of the disc and up to 9.0 s from 90% of the way out, with a foreign disc more than 10 s
  - 53: A foreign disc costs the PAL console about 6 s nearly each time the table of contents is read, and GetID then refuses it
  - 39: The licence strings match only with the head near the start of the disc, and how near depends on the disc
  - 40: Test 19h,04h / 05h behave two ways, by drive family
  - 41: A European drive counts the strings of an American disc but matches none
  - 71: Asked in the middle of a disc, the counters match no licence string
  - 55: A lone 56h locks the drive again
- **Audio, XA, Play**
  - 54: A music disc: GetID says 0Ah 90h, data commands fail after 8.6 s with 06h 04h, and the motor stays on
  - 57: A Play's seek bit shows after about 2, 9 or 300 ms, and sending the Play again does not move it
  - 61: The XA filter bit alone keeps real-time audio from the host, and an XA sector is heard before the next INT1
  - 62: Leaving a movie stream: Pause, Setmode, Setloc, Setmode, ReadN always lands on the right sector, at 2x 0.08 to 0.35 s later
- **No disc**
  - 56: With no disc in, Init completes in about 2.2 ms and most commands fail with 80h
- **DMA3**
  - 66: DMA3 starts about four instructions after its CHCR store; a timer read before that goes first
  - 67: Turning the channel off in DPCR right after the CHCR store freezes the transfer
- **Whole sequences, to test a drive model against**
  - 68: A file search: Pause, SeekL one to four sectors on, ReadN, Pause
  - 69: Reading a few sectors back
  - 70: Doom's menu and level loads
- **Per-console summary**
- **Open**
- **Against other emulators**
- **What cost us the most time**

## Conventions

- An evidence line counts every log a finding uses. A single number can rest on fewer of them, where a run had no such case. That is so in findings 8, 10, 11, 13, 28, 29, 35, 47, 50, 57, 61, 62 and 65. For each number `cd.json` names the logs it was taken from.
- Times are CPU cycles at 33,868,800 Hz unless a unit is given. 1 ms = 33,869 cycles. One sector lasts 451,584 cycles at single speed (1x) and 225,792 at double speed (2x). "Sectors" as a time means that sector time.
- An LBA counts from 00:02:00. LBA 0 is 00:02:00, LBA 16 is 00:02:16.
- Disc: The X-Files (USA) Disc 1 (pressed, one data track, lead-out 57:59) unless a finding says otherwise. The SCPH-5000 (Japan) ran Final Fantasy VII (Japan) Disc 3 (pressed, lead-out 65:09). The SCPH-7502 (Europe) read American discs after psx-spx's "Secret Unlock Commands".
- Consoles: SCPH-1000, 1001, 5000, 5501 (two units), 7001, 7501 (two units), 7502 (PAL), 9001 (two units), and 101 (PSone). "#2" is the second unit of a model. The first 5501's seeks and speed changes have outliers the second unit does not. Some of its seeks end in an error. A third 5501 and a second 1001 have dead drives. They are left out. The one exception is finding 3, which reads the second 1001's clock.
- State, not trait: several things below change on one and the same console, from one spin-up or one run to the next (findings 29, 34, 47). A difference between two units is only called one where the units stay apart over all their runs.
- An evidence line lists logs as `model ×count`. A log is one complete run of the test. "Sure" gives the number of units and logs. "One unit" means that nobody has seen it on a second console yet.
- psx-spx here is nocash's text (no$psx 2.3) unless the finding says otherwise.
- Interrupts: INT1 sector, INT2 second response, INT3 first response, INT5 error.

## The drive and its clock

### 1. The controller reports a version date, a region and three chip names, and they separate the models

**Test 19h,20h gives a date and a version, 19h,22h the region, 19h,23h to 25h the chip names. The version C0 of the SCPH-1000 refuses 22h to 25h with INT5, 01h 10h.**

| Console | BIOS | Controller (19h,20h) | Region (19h,22h) | Servo / signal / decoder (19h,23h-25h) | Logs with this date |
|---|---|---|---|---|---|
| SCPH-1000 | (no version string) | 94/09/19 C0 | INT5 01h 10h | INT5 01h 10h | 4 |
| SCPH-1001 | 2.1 07/17/95 A | 95/07/24 C1 | for U/C | CXD1782BR / CXD2510Q / CXD1199BQ | 15 |
| SCPH-5000 | 2.2 12/04/95 J | 95/07/24 C1 | for Japan | same as the 1001 | 13 |
| SCPH-5501 | 3.0 11/18/96 A | 97/01/10 C2 | for U/C | CXD2545Q / CXD2545Q / CXD1815Q | 30 |
| SCPH-7001 | 4.1 12/16/97 A | 97/08/14 C2 | for U/C | CXD1817Q (all three) | 6 |
| SCPH-7501 | 4.1 12/16/97 A | 98/06/10 C3 | for U/C | CXD2940Q (all three) | 16 |
| SCPH-7502 | 4.1 12/16/97 E | 98/06/10 C3 | for Europe | CXD2940Q (all three) | 1 |
| SCPH-9001 | 4.1 12/16/97 A | 99/02/01 C3 | for U/C | CXD2940Q (all three) | 15 |
| SCPH-101 | 4.5 05/25/00 A | a1/03/06 C3 | for U/C | CXD2941R (all three) | 1 |

Many differences below follow the families: C0/C1 (1000, 1001, 5000), C2 (5501, 7001), C3 (7501, 7502, 9001, 101).
Extended 2026-12-25: the SCPH-1000 and the SCPH-101.
psx-spx: notes that some of these strings are not the real chip names (CXD1782BR is a CXA1782BR). They are what the drive answers.
Noticed by: a program that prints or tests the drive's version.
Sure: 12 units, 101 logs. The answers never changed between sessions.
Evidence: machine-id (1000 ×4, 1001 ×12, 1001 #2 ×3, 5000 ×13, 5501 ×27, 5501 #2 ×3, 7001 ×6, 7501 ×16, 7502 ×1, 9001 ×13, 9001 #2 ×2, 101 ×1).

### 3. The drive runs from its own oscillator, and on the oldest boards it is slower

**On the SCPH-1000, 1001 and 5000 the drive's controller has its own clock of about 4.00 MHz. It does not divide down from the CPU clock. Waits that the controller counts run about 5% longer there than on later consoles.** The controller's E clock (oscillator / 2), timed against the CPU clock through Test 19h,60h:

| Console | E clock, median, Hz | Lowest - highest | Oscillator, MHz |
|---|---|---|---|
| 1000 | 2,001,214 | 2,000,963 - 2,001,541 | 4.002 |
| 1001 | 2,012,925 | 2,012,765 - 2,013,149 | 4.026 |
| 1001 #2 | 2,005,548 | 2,005,234 - 2,005,718 | 4.011 |
| 5000 | 2,002,157 | 2,002,086 - 2,002,314 | 4.004 |

The two 1001s differ by 3,700 ppm, and the first runs 6,500 ppm fast for 4 MHz. One unit's readings lie within 290 ppm of each other, which is mostly the step of the counter that was read. Explanation: quartz crystals do not differ that much, so these are probably ceramic resonators. An emulator can take any value in this range.
The difference shows in the waits measured on the 1001 and the 5000; the 1000 ran none of those tests. Getstat's fastest answer is 19,328 / 19,474 on the 1001 / 5000 against 18,392 - 18,789 on the others. A sector held behind an INT3 follows after 16,648 / 16,768 or more, on the others after 15,872 or more (finding 12).
Extended 2026-12-25: this closes the old finding's open point. The oscillator had not been read then.
psx-spx: gives 4.0 MHz on early boards and 4.2336 MHz (CPU clock / 8) from PU-18 on. The first half is confirmed here. The second fits the ratio but was not read directly.
Noticed by: long timing tests only. An emulator that derives the old drive from the CPU clock keeps a fixed phase between the two that a console does not have.
Sure: 13 units, 154 logs. The E clock reading is from the four units of the table.
Evidence: cd-hc05-clock (1000 ×3, 1001 ×3, 1001 #2 ×3, 5000 ×3); cd-ack-times (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); cd-race (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2).

### 42. The drive's tick counter (RAM 60h) runs at 839 to 1,008 a second

**Read with Test 19h,60h every 20 ms against the console's timer: 5 s idle straight after an Init, then 5 s reading at 1x from 00:15:25:**

| Console | idle, a second | reading, a second |
|---|---|---|
| 1000 | 1,008.4 | - |
| 1001 | 897.6 | 853.8 |
| 5000 | 886.8 | 839.4 |
| 5501 | 906.5 | 864.7 |
| 5501 #2 | 910.7 | 864.4 |
| 7001 | 904.1 | 867.9 |
| 7501 | 894.9 | 868.2 |
| 7501 #2 | 898.4 | 868.8 |
| 7502 | 895.0 | 866.5 |
| 9001 | 895.1 | 867.9 |
| 101 | 893.9 | 870.3 |

Reading costs 3 to 5% of the ticks on every unit that read. The SCPH-1000 read no disc in this test and its motor was off, so its "idle" is another state than the others' (motor on, head holding), and it has no reading value.
Corrected 2026-12-25: the SCPH-1000's "reading" value is out. The test does not check that sectors come. On the same day the same console showed the motor off and refused ReadTOC and GetTN (cd-spinprobe).
Extended 2026-12-25: the SCPH-1000, the SCPH-101 and the second 7501.
psx-spx: says this counter "increments at circa 16Hz or so (or other rate when spinning)". It is about 56 times faster here. nocash may mean another byte of it.
Noticed by: nothing but a test that reads the drive's RAM.
Sure: 11 units, 41 logs.
Evidence: cd-hc05-tick (1000 ×3, 1001 ×3, 5000 ×2, 5501 ×4, 5501 #2 ×3, 7001 ×4, 7501 ×7, 7501 #2 ×6, 7502 ×4, 9001 ×3, 101 ×2).

## Commands and their answers

### 2. A command's first response arrives 0.5 to 6.4 ms after the write, and the spread is wide

**The answer has a fixed floor and a long tail. Model it as a floor of about 18,400 cycles for Getstat, a mean near 40,000, and now and then more than 100,000.** Of 71 runs of 64 Getstats, 54% were answered within 32,768 cycles, 80% within 49,152 and 96% within 98,304.

| Command | Fastest answer, by unit | Mean, by unit | Slowest of all |
|---|---|---|---|
| Pause (already paused) | 18,967 - 20,207 | 38,530 - 42,529 | 200,760 |
| Getstat | 18,392 - 19,474 | 38,039 - 42,857 | 207,298 |
| GetID | 18,959 - 20,379 | 39,385 - 42,617 | 202,175 |
| Setmode (no speed change) | 20,204 - 21,783 | 39,833 - 42,688 | 206,353 |
| Mute | 20,866 - 22,529 | 40,262 - 44,605 | 202,675 |
| Demute | 20,988 - 22,555 | 40,464 - 44,842 | 201,050 |
| GetTN | 21,666 - 23,640 | 40,494 - 43,625 | 205,251 |
| SeekL to where the head is | 21,114 - 22,903 | 30,368 - 38,602 | 205,365 |
| ReadN | 22,094 - 23,571 | 34,564 - 42,936 | 203,416 |
| Setfilter | 22,341 - 23,756 | 41,555 - 45,461 | 203,742 |
| GetTD | 23,687 - 25,174 | 41,849 - 46,458 | 206,778 |
| Test 20h | 25,645 - 27,313 | 44,756 - 48,726 | 218,022 |
| Getparam | 25,964 - 27,870 | 44,949 - 49,454 | 215,252 |
| Setloc | 27,636 - 29,648 | 46,838 - 52,167 | 212,681 |
| GetlocL | 32,469 - 34,815 | 53,007 - 58,017 | 216,484 |
| GetlocP | 32,486 - 34,759 | 53,010 - 57,823 | 217,775 |

ps1-tests' cdrom/timing (Jakub Czekanski) on the same consoles agrees: Nop fastest 18,952 - 23,856, mean 41,929 - 46,004. Init's first response takes longer: fastest 60,104 - 67,808, mean 71,550 - 81,265.
Extended 2026-12-25: four more units; the slowest answer seen is still 218,022 cycles.
psx-spx: Getstat 19,059 fastest and 50,401 on average, on a PAL PSone. The floor agrees. The mean is higher than on any console here.
Noticed by: code that sends a command and expects the answer within a fixed count, and any race between a command's answer and a sector's INT1 (finding 11).
Sure: 11 units, 130 logs.
Evidence: cd-ack-times (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); cdrom_timing (1001 ×7, 5000 ×4, 5501 ×9, 5501 #2 ×2, 7001 ×7, 7501 ×13, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); 64 trials a command a run, 0 to 2 ms apart.

### 4. Second responses come at fixed delays after the first

**GetID's INT2 follows its INT3 by about 19,850 cycles, a Pause on a paused drive by about 8,150, a Stop on a stopped drive by 8,035 to 8,435. On the 1001 and 5000 GetID and Pause take about 6% longer, the Stop 8,655 and 8,687.**

| Console | GetID, mean | fastest - slowest | Pause (paused), mean | Stop (stopped), mean |
|---|---|---|---|---|
| 1001 | 20,916 | 20,486 - 21,587 | 8,568 | 8,655 |
| 5000 | 21,036 | 20,600 - 21,716 | 8,645 | 8,687 |
| 5501 | 19,871 | 19,502 - 20,559 | 8,181 | 8,035 |
| 5501 #2 | 19,920 | 19,507 - 20,560 | 8,191 | 8,037 |
| 7001 | 19,895 | 19,498 - 20,600 | 8,170 | 8,070 |
| 7501 | 19,846 | 19,506 - 20,503 | 8,137 | 8,298 |
| 7501 #2 | 19,844 | 19,501 - 20,506 | 8,151 | 8,348 |
| 7502 | 20,068 | 19,737 - 20,722 | 8,152 | 8,435 |
| 9001 | 19,851 | 19,504 - 20,503 | 8,145 | 8,328 |
| 9001 #2 | 19,835 | 19,507 - 20,489 | 8,135 | 8,287 |
| 101 | 19,846 | 19,515 - 20,497 | 8,121 | 8,433 |

psx-spx: 18,944 for GetID, 7,666 for Pause and 7,547 for Stop. The consoles here take 5 to 15% longer.
The Stop is shorter on the 5501s and the 7001 (8,035 to 8,070) than on the later consoles (8,287 to 8,435).
Extended 2026-12-25: three more units.
Noticed by: timing tests; a program that polls with a short timeout.
Sure: 11 units, 118 logs.
Evidence: cd-ack-times (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); cd-init (1001 ×4, 5000 ×6, 5501 ×6, 5501 #2 ×2, 7001 ×4, 7501 ×8, 7501 #2 ×4, 7502 ×4, 9001 ×6, 9001 #2 ×2, 101 ×1).

### 9. A command written behind an unacknowledged interrupt waits for the acknowledge, then takes about its usual time

**The drive does not look at a new command while its last interrupt is pending. Its answer comes about as long after the acknowledge as it usually comes after the write, a few thousand cycles sooner.** Getparam written behind a Getstat's INT3 that was acknowledged 0.1, 1 or 5 ms later, counted from the acknowledge:

| Acknowledged after | fastest, by unit | mean, by unit | slowest |
|---|---|---|---|
| 0.1 ms | 28,468 - 36,571 | 41,047 - 49,324 | 111,537 |
| 1 ms | 21,023 - 28,283 | 38,353 - 47,451 | 191,100 |
| 5 ms | 20,483 - 23,246 | 36,909 - 48,597 | 190,000 |

A Getparam on a free drive takes 25,964 - 27,870 at fastest and 44,949 - 49,454 on average, by unit. Only this pair of commands was tried.
Corrected 2026-12-25: the old finding tabulated four units and gave a fastest range of 20,483 to 36,571. All units are in the table now, beside the free drive's times.
psx-spx: says the same (the command "won't be executed yet").
Noticed by: code that writes a command from an interrupt handler before it acknowledges.
Sure: 11 units, 71 logs.
Evidence: cd-ack-times (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2).

### 44. A second response held behind a late acknowledge comes 0.16 to 5.7 ms after the acknowledge, not at once

**The drive holds an INT2 (or the second INT5) while the INT3 is not acknowledged. After the acknowledge it takes at least 5,384 cycles more before the second response shows. After an Init the middle 80% took 7,525 to 37,764.** A Pause acknowledged after 50 ms once took 5,305. In the table the INT3 was acknowledged 200 or 500 ms late, long after the work was done:

| Console | Init, median (fastest - slowest) | GetID | Pause, paused |
|---|---|---|---|
| 1001 | 13,340 (6,779 - 33,014) | 25,814 (17,814 - 168,263) | 12,911 (5,818 - 60,436) |
| 5501 #2 | 20,344 (6,559 - 179,361) | 24,994 (17,116 - 193,809) | 13,786 (5,914 - 106,673) |
| 7001 | - | 24,827 (18,994 - 32,220) | - |
| 7501 #2 | 14,131 (5,384 - 82,397) | 29,096 (17,703 - 173,543) | 12,299 (6,083 - 89,332) |
| 7502 | 18,170 (6,135 - 46,012) | 26,647 (17,399 - 118,455) | 16,600 (5,819 - 82,305) |
| 9001 | 19,975 (7,840 - 134,982) | 27,599 (17,399 - 194,608) | 15,580 (5,874 - 136,757) |
| 101 | 19,044 (5,819 - 59,304) | 24,907 (17,765 - 120,167) | 12,592 (5,923 - 125,497) |

GetID never answered sooner than 17,116 cycles after the acknowledge, close to its ordinary 19,736 when acknowledged at once. So GetID's wait seems to start at the acknowledge. Init's and Pause's work goes on behind the held INT3 and only the delivery waits.
Noticed by: a game that takes the INT3 late, and nugget's `cdlInitDelayed` test, which allows 1,000 us after the acknowledge. 13% of the Inits here took longer than that at 500 ms.
Sure: 7 units, 19 logs. The 7001 had no disc in, so only its GetID is used.
Evidence: cd-lateack (1001 ×3, 5501 #2 ×3, 7001 ×1, 7501 #2 ×3, 7502 ×3, 9001 ×3, 101 ×3); six trials a delay a run.
Left out: the third 5501 ×3 (its drive is dead).

### 18. The interrupt flag can read half-set on early consoles

**A tight poll of the flag register can read one bit of a two-bit interrupt before the other. A program that acts on the first non-zero read then sees INT1 (or INT2) instead of INT3, or INT4 instead of INT5. Read the flag twice.** First reads that were wrong, of 3,000 Getstats (INT3) and 3,000 bad commands (INT5) a run:

| Console | 1 before 3 | 2 before 3 | 4 before 5 | Runs |
|---|---|---|---|---|
| SCPH-1000 | 0 | 2 | 1 | 1 |
| SCPH-1001 | 1 | 0 | 0 | 1 |
| SCPH-5000 | 2 | 0 | 1 | 1 |
| all others | 0 | 0 | 0 | 22 |

These are a handful of events, each in one run of its console. They show that it happens on these three, not how often, and not that a later console never does it.
Extended 2026-12-25: the SCPH-1000 does it too, with the other bit first (2 before 3).
psx-spx: ("Unstable IRQ Flag polling") gives about 0.1% for INT3 and 1% for INT5. These runs are too few to check that.
Noticed by: homebrew with interrupts off. One that acknowledges the 1 throws the INT3 away and waits for ever.
Sure: 12 units, 25 logs; the glitch itself in one run each on three units.
Evidence: cd-irq-glitch (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×2, 7001 ×2, 7501 ×4, 7501 #2 ×6, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

### 5. Init written with parameters is refused: INT5, error byte 20h

**Init with four parameters gives INT5 with 20h every time: 18,176 of 18,176 trials.** The INT5 came 26,624 - 28,440 cycles after the write at fastest. 429 of these INT5s took longer than 3.5 ms, which is 2.4%.
A Getstat sent at once after the INT5 took longer than 3.5 ms in 324 trials. No INT5 took longer than 6.9 ms.
Corrected 2026-12-25, after a fresh reading: nugget's limit for the two answers together is 5 ms in that version, not 3.5 ms. The share of failures follows from that.
Noticed by: nugget's `cdlInitWithArgs` test (`tests/cdrom/cdlinit.c`, version `2cc446f6`). It wants the INT5 within 7 ms and the INT3 of the Getstat after it within 5 ms (3.5 ms before the change `fce0152` of 2026-09-30). Both times count from the start of the test, so the two answers together have 5 ms. 95 to 140 of the INT5s here took longer than 5 ms by themselves (the test prints classes, not each time). So at least one attempt in 191 fails on a console. How many more fail through the sum cannot be read from this test, which prints the two answers apart.
Corrected 2026-12-25: the old text gave the 3.5 ms to the INT5.
Sure: 11 units, 71 logs.
Evidence: cd-init-args (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); 256 trials a run.

### 6. MotorOn sent during a read is refused, and the next sectors carry the error bit

**The answer is INT5, stat 23h, error 20h. The read goes on, and the eight INT1s the test takes after it all carry stat 23h. A Getstat after them reads 22h.** In 12 of 77 runs the stat was 33h / 32h instead: the shell-open bit was still set because nothing had read it with Getstat since the disc went in.
The sequence is rama's, from a bus log of a console (MiSTer issue 169). The logs here show it on every unit.
Extended 2026-12-25: 77 runs, 68 before.
Noticed by: a program that checks stat bit 0 on every sector.
Sure: 11 units, 77 logs.
Evidence: cd-cmds (1001 ×7, 5000 ×7, 5501 ×13, 5501 #2 ×3, 7001 ×7, 7501 ×16, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2), row R.

### 59. Register details that need no timing

**Every unit that ran a test gave the same. The FIFO was read on seven units, the enable register on six, the filter on four:**
- The parameter FIFO holds 16 bytes. Status bit 4 (not full) reads 1 after 15 writes and 0 after 16 (7 of 7 units).
- The interrupt enable register, written at 1F801802h.Index1 and read at 1F801803h.Index0, reads back its low 5 bits with the top three set: write 00h, read E0h.
- The enable bits mask the bits of the interrupt's number, not the number. INT5 (101b) raises an interrupt with the mask 1Fh, 07h, 05h, 04h or 01h, and none with 02h, 18h or 00h (6 of 6 units for 02h, 6 of 6 for 01h). The flag register shows the INT5 in every case.
- Getparam returns stat, mode, 00h, file, channel. Setmode, Stop and Init do not change the filter. After Init the mode is 20h.
psx-spx: agrees where it says something. Its Getparam text is the same.
Corrected 2026-12-25, after the random check: the number of units is given for each part.
Noticed by: programs that enable single bits.
Sure: 7 units, 21 logs.
Evidence: cd-param1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); cd-regs1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1, 101 ×1); cd-setfilter1 (1001 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1); cd-setfilter2 (1001 ×1, 7001 ×1, 7501 #2 ×1, 9001 ×1).
Left out: cd-setfilter1 5501 #2 ×1, 101 ×1 (no disc in, Setfilter is refused).

### 60. A store to a CD register costs the CPU nothing until the write queue is full

**One or two stores to 1F801800h cost 0.0 cycles. Four in a row cost 10.6 - 10.7, eight 26.7 - 26.8, counted above the same slots filled with nops.** All twelve units are alike.
Noticed by: tight loops of register writes, cycle-exact tests.
Sure: 12 units, 25 logs.
Evidence: cd-store (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×2, 7001 ×2, 7501 ×4, 7501 #2 ×6, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

## Sector delivery and the buffer

### 10. Sectors arrive on a steady clock with up to about ±34,000 cycles of jitter per interval, at both speeds

**The mean interval is the nominal sector time: 1x 451,567 - 451,589, 2x 225,736 - 225,808 (median run of each unit, runs with a lost sector left out). A single interval varies with a standard deviation of 8,640 cycles (median run).** The jitter does not add up: a long interval is followed by a short one. The correlation of neighbours is -0.56 at 1x and -0.45 at 2x (median run; the 48 intervals a run that the test prints). So put the jitter on each sector's time, not on the interval.
Shortest and longest interval over all runs without a lost sector: 1x 419,896 - 483,680, 2x 194,392 - 259,792. 4 of 69 runs at 2x and 0 of 67 at 1x had a longer gap: a sector missed and read again a turn or more later. All of them are the 5000's, which read another disc: 4 of its 7 runs at 2x and 0 of 7 at 1x, against none on the other units (62 runs at 2x, 60 at 1x). Whether that is this console or this disc is not known. The longest was 6,788,328 cycles.
Corrected 2026-12-25: the range at 1x and 2x now covers more units, and lost sectors are counted instead of being given for the 5000 alone.
psx-spx: gives means a little under nominal (it lists 451,021 at 1x) and narrower extremes.
Corrected 2026-12-25, after the second random check: the text did not say that all the lost sectors are the 5000's.
Noticed by: streaming code that expects sectors on a fixed grid.
Sure: 11 units, 70 logs.
Evidence: cd-int1-spread (1001 ×7, 5000 ×7, 5501 ×9, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); 300 intervals a speed a run, each sector acknowledged about 1,900 cycles after its interrupt shows.
Left out: cd-int1-spread 5501 ×1 (got no sectors); the 5501's logs that lack one speed count for the other.

### 11. A Getstat written just before a sector is due beats it only if it is early enough

**D is how long before the sector's due time the Getstat is written. Half of the commands win at a D of about 46,000 cycles (1.4 ms), on the 1001 and 5000 about 50,000. At 20,000 the sector always came first, at 100,000 the Getstat.** Other commands were not tried. Those that take longer to answer (finding 2) should need a longer start. Share of trials where the command's INT3 came before the sector's INT1, %, both speeds together:

| D (cycles) | all but the 1001 and 5000 | 1001 and 5000 |
|---|---|---|
| 20k | 0 | 0 |
| 30k | 4 | 0 |
| 35k | 12 | 10 |
| 40k | 31 | 20 |
| 45k | 44 | 26 |
| 50k | 69 | 49 |
| 55k | 88 | 73 |
| 60k | 90 | 88 |
| 65k | 97 | 92 |
| 70k | 99 | 98 |
| 100k | 100 | 100 |

1x and 2x are alike within the scatter (62 and 68% at 50,000, all units). The due time is the last INT1 plus one sector period. The real INT1 comes some thousand cycles sooner or later (finding 10), and that is part of the spread. A fixed order in either direction is wrong on one side of this.
One run of the first 5501 read no sectors at 1x, so a cell has 3 trials less there.
Extended 2026-12-25: the 1001 and 5000 stand apart, as their slower controller does (finding 3). 339 trials a cell on the others, 84 on these two.
Corrected 2026-12-25, after the second random check: the half-way point was typed as 47,000. It is now taken from the table.
Noticed by: games that send Getstat or GetlocP during a read.
Sure: 11 units, 71 logs.
Evidence: cd-race (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); 3 trials a D, speed and run.

### 12. A sector that waited behind a command's INT3 is announced about 16,000 cycles later

**When the sector is already due and the INT3 is acknowledged at once, its INT1 follows the INT3 by 15,928 - 16,432 cycles (median by unit), on the 1001 and 5000 by 16,712 - 16,808.** The shortest was 15,872. In 14 of 681 trials, all on the 1001 and the two 5501s, no sector was waiting and the INT1 came 2.1M cycles or more later, as if a sector had been lost and read again. Those are not in the figures of the clusters. On the newer consoles the values fall in two clusters, near 15,928 and 16,424. The 1001 and 5000 have two as well: near 16,712 and 17,280, and near 16,800 and 17,392.
Corrected 2026-12-25, after the second random check: the lost sectors are named.
Noticed by: games that send a command at every sector. It sets how late the sector's handler runs.
Sure: 11 units, 71 logs.
Evidence: cd-race (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2), the rows with the INT3 first and the sector due.

### 13. A sector that is already due follows a command's INT3 at once, if the INT3 is acknowledged within about 2,500 cycles

**When the command's INT3 comes at or after the sector's due time and the host acknowledges it soon, the INT1 follows 15,288 to 17,112 cycles after the INT3. This is certain for an acknowledge up to 2,500 cycles after the INT3. On most consoles half of the trials are lost at about 2,550 after a Setloc or Setmode and 2,850 after a Getstat. The 1001 and the 5000 allow 100 to 150 cycles more. Acknowledged later, the INT1 comes about 36,000 cycles after the INT3, never under 33,640.** Share of the trials whose sector was due in which it came at once, %, by the acknowledge's delay after the INT3:

| Acknowledged after, cycles | Getstat, 1001 and 5000 | Setloc, 1001 and 5000 | Setmode, 1001 and 5000 | Getstat, the others | Setloc, the others | Setmode, the others |
|---|---|---|---|---|---|---|
| under 2,400 | 100 | 100 | 100 | 100 | 100 | 100 |
| 2,400 to 2,500 | 100 | 100 | 100 | 100 | 100 | 100 |
| 2,500 to 2,600 | 100 | 100 | 100 | 100 | 62 | 68 |
| 2,600 to 2,700 | 100 | 81 | 80 | 100 | 17 | 8 |
| 2,700 to 2,800 | 100 | 23 | 31 | 100 | 11 | 16 |
| 2,800 to 2,900 | 98 | 5 | 2 | 54 | 12 | 14 |
| 2,900 to 3,000 | 75 | 2 | 5 | 22 | 11 | 14 |
| 3,000 to 3,100 | 0 | 4 | 11 | 9 | 9 | 3 |
| 3,100 to 3,600 | 2 | 1 | 2 | 7 | 0 | 0 |
| later | 0 | 0 | 0 | 0 | 0 | 0 |

In steps of 50 cycles, on all but the 1001 and 5000: after a Setloc 100% at 2,500 to 2,550 and 10% at 2,550 to 2,600, after a Setmode 100% and 24%, after a Getstat 75% at 2,800 to 2,850 and 20% at 2,850 to 2,900.
A sector that becomes due up to 20,000 cycles after the INT3 is announced at once too, if acknowledged within 2,000 cycles: 780 of 781 (Getstat), 125 of 133 (Setloc), 629 of 630 (Setmode). "Due" is the last INT1 plus one sector period, at 2x; the real time jitters around it (finding 10). If the sector is more than 25,000 cycles away, it simply comes when it is due: 0 of 833, 719 and 885.
Explanation: the longer limit on the 1001 and 5000 fits their slower controller (finding 3). Why about one trial in ten still succeeds at 2,700 to 3,000 cycles after a Setloc or Setmode on the others is not known.
Corrected 2026-12-25: the old finding gave shares by console (Setloc and Setmode 16 to 33% on all but the 1001 and 5000). Those shares counted trials in which no sector was waiting yet. The test's own "same pass" column also starts at 15,500 cycles, a little too late for Setloc and Setmode.
Corrected 2026-12-25, after the chapters were read side by side: the text had 2,580 and 2,860, read off a table in steps of 100 cycles. Steps of 50 give 2,550 and 2,850.
Noticed by: nothing known but timing tests. It decides how fast INT1 follows a command's answer when both are due.
Sure: 11 units, 62 logs.
Evidence: cd-ack-window (1001 ×7, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×7, 7501 ×10, 7501 #2 ×7, 7502 ×2, 9001 ×7, 9001 #2 ×3, 101 ×2); 8 trials a delay and command.
Left out: 4,991 of the 32,736 trials, whose sector's INT1 came before the command's INT3.

### 17. After a long-held INT1 is acknowledged, the next one follows about 32,000 cycles later, with a wide spread

**A read at 2x from 20:00:00 whose first INT1 is left alone until 500 ms after the ReadN's INT3: the next INT1 came 25,512 - 35,652 cycles after the acknowledge (median by unit). The middle 80% of all 1,488 trials lie between 16,632 and 79,040, the ends at 13,072 - 212,728.** A Pause written at once then answered INT3 44,808 - 139,784 cycles after its write and INT2 2.42M to 3.48M cycles after its write.
Corrected 2026-12-25: more units; the old text counted the INT2 from the INT3, it is from the write.
Noticed by: nugget's `simpleReadingWithoutAck`, which is this sequence.
Sure: 11 units, 62 logs.
Evidence: cd-reann (1001 ×7, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×7, 7501 ×10, 7501 #2 ×7, 7502 ×2, 9001 ×7, 9001 #2 ×3, 101 ×2); 24 trials a run.

### 14. The buffer holds eight sectors; INT1 shows the slot after the last one read, then the newest sector

**If the host does not acknowledge for a few sectors, the next INT1 shows the sector in the slot after the one it had. The INT1 after that jumps to the newest sector, and the sectors between are lost to the host. A new sector goes into the next of eight slots, whether the old one was read or not.** This is nocash's queueing test (psx-spx "Response/Data Queueing"): one read from 00:02:00 at 1x, whole-sector mode. Sectors shown by four INT1s in a row, counted from the first. The first was taken and acknowledged at once. Then the host did nothing for a while and took the next three:

| Host silent after the first INT1, sectors | sectors shown | in | else | in |
|---|---|---|---|---|
| 4.3 sectors | 0, 1, 4, 5 | 71 of 71 | | |
| 5.3 sectors | 0, 1, 5, 6 | 70 of 71 | 0, 1, 2, 3 | 1 |
| 6.3 sectors | 0, 1, 6, 7 | 59 of 71 | 0, 1, 2, 3 | 12 |
| 8.6 sectors | 0, 9, 8, 9 | 64 of 71 | 0, 1, 2, 3 | 7 |
| 10.6 sectors | 0, 9, 10, 11 | 71 of 71 | | |
| 12.6 sectors | 0, 9, 12, 13 | 60 of 71 | 0, 1, 4, 5 | 11 |

In slots, with sector n in slot n modulo 8: the host had slot 0, so slot 1 is next. Up to eight sectors it holds sector 1. After that it holds sector 9, written over it. Then the drive goes to the slot written last. After 8.6 sectors that is slot 0 with sector 8, so the third INT1 goes back by one, and the fourth shows sector 9 again.
Explanation for 8.6: sector 9 is still coming in then. Its header is already in the slot when the host reads it.
The other orders are what the same rule gives if the read lost its place after the first sector and went on about eight sectors late: nothing newer had come yet, or after 12.6 sectors only sector 4. This is an explanation, but some of the same runs show it: a GetlocL named a sector before the read's first one (finding 15). Those after 6.3 sectors come from one session each on the 1001, 5501, 7001 and 7501.
Extended 2026-12-25: more units, and the order after eight sectors.
Corrected 2026-12-25, after the random check: the first INT1 was taken at once and the silence came after it. The table's heading said that the first was left alone.
Noticed by: a loader with interrupts off for a long time. It loses sectors in the middle, not at the end, and must check the header.
Sure: 11 units, 71 logs.
Evidence: cd-queue (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2), cases B and C.

### 15. GetlocL after a delay reports the newest sector, not the one whose INT1 is pending

**GetlocL answers from the sector read last. After a silence of 4.3 to 6.3 sectors its header was the sector of one of the INT1s delivered around it, and newer than the oldest waiting sector, in 201 of 213 trials.** The rest returned a header from before the read's first sector. 11 of those 12 runs also show one of finding 14's exceptions.
psx-spx: says the same (GetlocL returns the "<newest>" sector).
Noticed by: streaming code that asks GetlocL where it is. The answer is ahead of the sector in the buffer.
Sure: 11 units, 71 logs.
Evidence: cd-queue (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2), case E.

### 16. How much of a sector is read, 3 bytes or most of it, does not change which sectors come next

**After a silence of 4.3 to 6.3 sectors the third INT1 is the newest sector (finding 14), whether the host had read 3 bytes of the second one or 2,060 of its 2,340, and whether it dropped the data request before the acknowledge or after it.** A sector read to its end was not tried. The newest sector came in:

| Host silent for | 3 bytes, request dropped before the acknowledge | 3 bytes, dropped after it | 2,060 bytes, dropped after it |
|---|---|---|---|
| 4.3 sectors | 71 of 71 | 70 of 71 | 65 of 71 |
| 5.3 sectors | 70 of 71 | 71 of 71 | 71 of 71 |
| 6.3 sectors | 59 of 71 | 71 of 71 | 71 of 71 |

The others showed 00:02:02, the next one. They are too few and too uneven to say that the part-read caused them. The unread rest stays in front of the next data: see finding 58.
Corrected 2026-12-25, after a fresh reading: the first column was called "read whole". No case of this test reads a whole sector.
Noticed by: loaders that read only a header.
Sure: 11 units, 71 logs.
Evidence: cd-queue (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2), cases B, O and P.

### 58. A sector left half-read stays in front of the next one, even across an Init

**Take one byte of a sector, leave the data request (1F801803h.Index0 bit 7) set, send Init and read another sector: the first bytes that come out are the rest of the old sector. Clear the bit and set it again and the new sector comes.** After one byte of LBA 40,000, what a read of 00:02:16 gave:

| Before the new read | the old sector went on | the new sector came |
|---|---|---|
| Init, bit written 1 again | 18 of 19 | 0 |
| no Init, bit written 1 again | 19 of 19 | 0 |
| Init, bit not written | 18 of 18 | 0 |
| Init, bit written 0, then 1 | 0 | 19 of 19 |

In the first three cases bit 6 of the status (data request) is already set when the new sector's INT1 is taken, before anything is written to the request bit (19 of 19 for the first).
psx-spx: says to write 0 and then 80h to the request register to reset the data FIFO. This shows what happens without it.
Noticed by: loaders that read a header and skip the rest. They work only if they clear the request.
Sure: 5 units, 20 logs. One trial of the 1001 gave neither sector's bytes. In five cases of the 1001 the first read brought no sector, and those are not counted.
Corrected 2026-12-25: one log of the 1001 was missing from the counts.
Evidence: cd-firstread2 (1001 ×4, 5501 #2 ×4, 7501 #2 ×6, 7502 ×4, 101 ×2).

### 64. A Setmode and a ReadS without waiting for the answer

**A ReadS written after a Setmode without looking for its answer: about 104,000 cycles after it if no interrupt had come by then, about 118,000 if one had and was acknowledged, as the game's timing has it. When the Setmode had been answered by then, the ReadS read in 951 of 951 trials. In 9 trials it had not. There the ReadS read in 6, and in 3 neither a sector nor an error came within 1.5 s.** An INT5 never came. So a ReadS written over an unanswered Setmode can be lost.
Corrected 2026-12-25, after the random check: the ReadS did not always go out after the same time.
Corrected 2026-12-25, after a fresh reading: the three failures were not told apart. All three are among the trials with an unanswered Setmode.
Noticed by: GameShark Lite, whose commands these are.
Sure: 4 units, 15 logs; 64 trials a run.
Evidence: cd-setmode-race (1001 ×2, 5501 #2 ×9, 7001 ×2, 101 ×2).

## Pause and the read after it

### 19. A Pause takes one turn of the disc less a fixed number of sectors, so it is longer farther out

**From the Pause's INT3 to its INT2, in sector times of the current speed: turn(LBA) - c, where turn(LBA) = sqrt(89.73 + 0.0012058 x LBA) sectors (finding 43). c depends on where in the sector the Pause is written and, right after the read's first INT1, on the disc.** The median count is the same at 1x and 2x, but for a Pause written a quarter of a sector after the INT1: there Doom gave 1.05 at 2x and 1.82 at 1x, and The X-Files gave a mix of the two at 2x. Explanation: the command's own answer time takes twice as many sectors at 2x, so this Pause already falls into the second half of the sector.

Later in a read (after 12 sectors), c in sectors by the wait after the last INT1. Median (middle 80%), all places on the disc, all units:

| Pause written after | The X-Files, 1x | The X-Files, 2x | Doom, 1x | Doom, 2x |
|---|---|---|---|---|
| 0 | 1.51 (1.48 to 1.55) | 1.52 (0.60 to 2.48) | 1.60 | 1.61 (1.55 to 1.67) |
| 1/4 sector | 1.73 (1.70 to 1.78) | 1.65 (0.98 to 1.96) | 1.82 | 1.05 (0.95 to 1.13) |
| 1/2 sector | 1.03 (1.00 to 1.05) | 1.06 (0.98 to 1.12) | 1.08 | 1.10 (1.02 to 1.15) |
| 3/4 sector | 1.23 (1.20 to 1.28) | 1.37 (1.17 to 1.53) | 1.33 | 1.46 (1.26 to 1.62) |

At 1x this is a rule: add the wait, and the INT2 comes turn - 1.5 (1.51, 1.48) sectors after the moment of the last INT1 if the Pause was written in the sector's first half, and turn - 0.5 (0.53, 0.48) if in its second half. So the Pause ends on the grid of the sectors. (Both counted with the command's answer time, which is not in the wait.)

Right after a read's first INT1 the Pause is shorter. c, median (middle 80%):

| Disc | 1x | 2x |
|---|---|---|
| The X-Files | 3.50 (2.51 to 3.54) | 3.12 (2.48 to 3.55) |
| NFL GameDay 2001 | 3.52 | 3.51 |
| a motocross game (lead-out 69:06) | 3.53 | 3.52 |
| Final Fantasy VII (Japan) Disc 3 | 4.65 | 4.61 |
| Final Fantasy VII (USA) Disc 1 | 4.61 | 4.61 |
| Doom (USA) | 4.62 | 4.59 |

So c is about 3.5 on the first three discs and 4.6 on the others. Which of the two goes with how the disc was pressed (finding 45). On The X-Files it is 2.5 in part of the trials: at 1x in 0 of 276 at LBA 16, in 137 at 130,462 and in 118 at 208,740. Another 3 of these Pauses were one or two whole turns longer and are not in those counts. What decides between the two is not known.

In plain sectors on The X-Files, all units at 1x:

| Head at LBA | after the first INT1, median (range) | later in the read, median (range) |
|---|---|---|
| 16 (near the start) | 6.0 (5.9 - 24.9) | 8.2 (5.7 - 9.0) |
| 130,462 (29:01) | 12.7 (12.1 - 28.9) | 14.4 (12.9 - 29.9) |
| 208,740 (46:23) | 15.0 (14.9 - 16.0) | 17.1 (16.0 - 17.5) |

The few very long ones are one or two whole turns longer. Explanation: the head holds its place by jumping back one turn, and the Pause ends when the wanted sector comes round. If the drive misses it, it goes round again.
Corrected 2026-12-25: the old finding had only one disc and gave a table. The rule and the second kind of disc are new.
psx-spx: gives 2,168,860 cycles at 1x, "about 5 sectors". That is 4.8 sectors, near the turn - 4.6 case at the start of a disc. It does not say that the time grows with position.
Corrected 2026-12-25, after the second random check: the count at LBA 16 was 2. Those two were Pauses a whole turn and two turns longer, not cases of 2.5. The exception at 2x is new.
Noticed by: Gundam Battle Assault 2 (Europe). Its loader waits for the Pause's INT2 beside its frame.
Sure: 11 units, 100 logs. The rule was found on part of these logs and holds on all of them; each disc beside The X-Files was read by one to three units.
Evidence: cd-pause (1001 ×13, 5000 ×7, 5501 ×12, 5501 #2 ×12, 7001 ×7, 7501 ×17, 7501 #2 ×7, 7502 ×2, 9001 ×14, 9001 #2 ×3, 101 ×6); 4 trials a cell a run.

### 8. A Pause is refused until the read's first sector or the seek's INT2 has come: INT5, error 80h

**After a ReadN or a SeekL a Pause gets INT5 with 80h as long as the move is not over: until the ReadN's first INT1 or the SeekL's INT2. After that it is accepted.** From 00:02:16 to 00:06:16, Pause sent 0 to 150 ms after the command's INT3. Accepted:

| First INT1 or INT2 | after ReadN | after SeekL |
|---|---|---|
| neither had come | 0 of 2,950 | 0 of 2,908 |
| it had come | 32 of 32 | 74 of 74 |

The accepted ones are from 14 and 20 logs. So the refusal lasts as long as the move does. In this test no move was over within 80 ms. The test stops at 150 ms. By then some moves were over on the 7001, 7501, 7502, 9001 and 101, not in every run, and none on the 1001, 5000 and 5501.
During other seeks the same: a Pause 0.2M or 2M cycles into a SeekL of 94,388 or of 6 sectors got INT5 in 344 of 344 trials, and it cancelled the seek's INT2 as well (finding 7).
Corrected 2026-12-25: the old finding gave a fixed time and called the difference between the consoles one of model. It is only whether the move was over.
psx-spx: says the same, "during certain phases of a seek operation", and that this holds for the seek at the beginning of a ReadN, ReadS or Play as well. Its development text says that the error stops when the drive has found the target. That fits these numbers.
Noticed by: a game that stops a read right after starting it. It must send the Pause again.
Sure: 11 units, 114 logs.
Evidence: cd-ack-times (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); cd-seek-pause (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); 3 trials a delay a run.

### 65. GetlocP is answered slowly at several moments after a Pause, before the head jumps back: up to 7.3 ms

**After a Pause's INT2 the drive jumps back a turn. At 2x GetlocP first shows it 677k cycles after the INT2 (median; 610k to 1,104k). Before that some GetlocPs wait long for their answer (no other command was tried). Sent back to back for 1.2M cycles after the INT2 of a Pause at 05:00:00, 14 to 17 fit in at 2x and 18 to 20 at 1x. Of these 6 waited more than 70,000 cycles at 2x and 4 at 1x (medians).**
The longest wait of a row was 157k to 246k cycles at 2x and 157k to 221k at 1x. Its answer came 340k cycles after the INT2 at 2x (median; 254k to 829k) and 544k at 1x (523k to 1,055k). That was before the first answer that shows the jump in 313 of the 313 rows that show one. The answer that shows it had itself waited 102k to 132k.
At 1x this test does not give the jump's time. It stops sending at 1.2M cycles, and where a jump shows (142 of 171 rows) it is in the very last answer. So at 1x the jump comes at about 1.2M cycles or later.
Corrected 2026-12-25, after the random check: only GetlocP was tried, not every command.
Corrected 2026-12-25, after a fresh reading: the text had the longest waits at the jump itself. They end well before the jump shows.
Noticed by: a program that measures or assumes a command's answer time right after a Pause.
Sure: 5 units, 57 logs. Discs: The X-Files and Doom; both are in the numbers. The jump at 1x shows in 55 logs.
Evidence: cd-pausewin (5501 #2 ×25, 7501 ×6, 7501 #2 ×6, 7502 ×4, 101 ×16).

### 20. A ReadN after a Pause resumes one sector before the last one, except in one state after a hand start

**nocash's DIAG has seven steps (Setloc 00:02:11 + ReadN; a second ReadN while reading; Setloc 00:03:01 memorised; Pause + ReadN; Pause + ReadN with nothing memorised; Setloc changed; two Setlocs). Six give the same sectors in all 77 runs: 11,12 / 13,14 / 15,16 / 01,02 / 11,12 / 22,23. The fifth, a Pause and a ReadN with no new Setloc, gives one of two answers.** After 00:03:02 was the last sector received:
- 01,02 (one sector before the last) in 62 runs, on every unit.
- 02,03 (the last sector again), as nocash recorded, in 15 runs: the ones of 2026-10-05 and 2026-10-06, on the 5501, 7501 and 9001, when each test was loaded by hand.
Open: what in the drive differs between the two kinds of start.
psx-spx: nocash's text and the published site (branch stable) say the last sector again. The development text (branch master) says one sector before. Both happen.
Noticed by: a program that pauses and goes on reading without a new Setloc. It must read the header, not count sectors.
Sure: 11 units, 77 logs.
Evidence: cd-cmds (1001 ×7, 5000 ×7, 5501 ×13, 5501 #2 ×3, 7001 ×7, 7501 ×16, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2), rows N.

### 21. A new read started a few sectors ahead of a reading drive arrives when the sector comes round, or a turn later if it was just missed

**Reading at 2x, Setloc to k sectors after the one just delivered, then ReadN. The first sector comes about k - 0.8 sector times later. For k = 1 the target has always passed and a whole turn is added. For k = 2 and 3 it depends on the moment and the unit. For k = 11 a part of the reads came 32 to 77 sectors after the command.**

| k | time less k, sectors, median | range | late (more than 3 sectors over k) |
|---|---|---|---|
| 1 | 10.4 | 9.9 to 32.8 | 142 of 142 |
| 2 | -0.5 | -1.1 to 10.9 | 37 of 142 |
| 3 | -0.7 | -1.2 to 10.9 | 26 of 142 |
| 4 | -0.8 | -1.3 to -0.3 | 0 of 142 |
| 5 | -0.8 | -1.3 to -0.3 | 0 of 141 |
| 6 | -0.8 | -1.2 to -0.3 | 0 of 142 |
| 7 | -0.8 | -1.2 to -0.3 | 0 of 142 |
| 8 | -0.8 | -1.2 to 10.8 | 1 of 142 |
| 9 | -0.8 | -1.2 to -0.3 | 0 of 142 |
| 10 | -0.8 | -1.3 to -0.3 | 0 of 142 |
| 11 | -0.6 | -1.3 to 66.4 | 26 of 142 |
| 12 | -0.7 | -1.3 to -0.2 | 0 of 142 |

Late trials at k = 2, 3 and 11, by unit:

| Console | k = 2 | k = 3 | k = 11 |
|---|---|---|---|
| 1001 | 7 of 14 | 6 of 14 | 3 of 14 |
| 5000 | 6 of 14 | 0 of 14 | 0 of 14 |
| 5501 | 3 of 20 | 2 of 20 | 7 of 20 |
| 5501 #2 | 0 of 6 | 0 of 6 | 1 of 6 |
| 7001 | 8 of 14 | 8 of 14 | 2 of 14 |
| 7501 | 9 of 26 | 8 of 26 | 2 of 26 |
| 7501 #2 | 0 of 14 | 0 of 14 | 8 of 14 |
| 7502 | 0 of 4 | 0 of 4 | 0 of 4 |
| 9001 | 2 of 20 | 2 of 20 | 2 of 20 |
| 9001 #2 | 2 of 6 | 0 of 6 | 0 of 6 |
| 101 | 0 of 4 | 0 of 4 | 1 of 4 |

The test reads from LBA 30,000, where a turn holds 11.2 sectors (finding 43). So the late reads at k = 1, 2 and 3 are about one turn late, but for 1 of the 142 at k = 1, which was three turns late. Those at k = 11 are two, four or six turns late. Why k = 11 does this and k = 10 and 12 never did is not known.
Corrected 2026-12-25: more units, and the rows k = 5 to 11. The late reads at k = 11 were not in the old text.
Corrected 2026-12-25, after the second random check: the text gave the turn at the start of the disc, 9.5 sectors, and explained the late reads at k = 11 with it. That explanation is withdrawn.
Noticed by: Lagnacure Legend (Japan), whose commands and spacing the test uses; any loader that reads a chain of small files.
Sure: 11 units, 71 logs.
Evidence: cd-small-reads (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); 2 phases a k a run.
Left out: one trial at k = 5 that gave no sector.

## The disc and the head

### 43. Sectors per turn: turn² = 89.73 + 0.0012058 x LBA

**One turn of the disc holds sqrt(89.73 + 0.0012058 x LBA) sectors: 9.5 at the start, 12.9 at LBA 64,000, 15.7 at 29:01, 20.1 at 57:47. It is not a whole number, and a table of whole numbers per minute is off by up to a sector.** Read from the idle head, which jumps back once a turn: the time between two passes of the same sector.

| Console | turns timed | at LBA 0, squared (A) | per LBA (B) | rms error, sectors |
|---|---|---|---|---|
| 1001 | 303 | 89.71 | 0.0012058 | 0.010 |
| 5000 | 64 | 89.51 | 0.0012066 | 0.007 |
| 5501 | 249 | 89.70 | 0.0012059 | 0.011 |
| 5501 #2 | 89 | 89.68 | 0.0012071 | 0.013 |
| 7001 | 190 | 89.71 | 0.0012058 | 0.013 |
| 7501 | 271 | 89.76 | 0.0012056 | 0.012 |
| 7501 #2 | 214 | 89.74 | 0.0012056 | 0.012 |
| 7502 | 269 | 89.72 | 0.0012060 | 0.012 |
| 9001 | 204 | 89.76 | 0.0012055 | 0.013 |
| 101 | 66 | 89.73 | 0.0012063 | 0.010 |

Other pressings give nearly the same line (cd-sled-edges, out to LBA 314,759, and cd-seek-coast):

| Disc | turns timed | A | B | turn at LBA 0 |
|---|---|---|---|---|
| The X-Files | 1,855 | 89.73 | 0.0012058 | 9.472 |
| Final Fantasy VII (Japan) Disc 3 | 64 | 89.51 | 0.0012066 | 9.461 |
| Final Fantasy VII (USA) Disc 1 | 115 | 89.78 | 0.0012068 | 9.475 |
| NFL GameDay 2001 | 30 | 89.75 | 0.0012039 | 9.474 |

Duke Nukem: Total Meltdown (cd-seek-long, one run) was timed at four places only: LBA 0, 130,414, 134,839 and 224,836. Its turns seem a little shorter. Counted over three turns or more in a row, 12 of 13 holds lie below the line above: -0.05 sectors in the median, -0.10 to 0.03, the lowest at LBA 0. The middle 90% of The X-Files' 386 in the same test lie -0.02 to 0.03 off it. One run at four places is too few for constants of its own.
"Turns timed" counts holds. Each is a mean over several turns at one place.
In the first table the 5000's row is Final Fantasy VII (Japan) Disc 3. The rest are The X-Files: pooled A = 89.73, B = 0.0012058, worst single error 0.075 sectors. A second test on the same disc gave 89.65 and 0.0012066 from 308 other turns, a third 89.73 and 0.0012059 from 1,355.
Tracks between two places: (2 / B) x (turn(b) - turn(a)). From the start to 57:47 that is about 17,600 tracks.
Explanation: a spiral with a constant pitch read at a constant linear speed gives exactly this shape. The four pressings of the table agree within 0.3% in A. Another disc may be pressed at another linear speed or pitch. A CD-R of 74 or 80 minutes will have other constants. This was not measured.
psx-spx: says the amount of data per turn grows outward and gives no numbers.
Corrected 2026-12-25, after a fresh reading: the constants given for Duke Nukem are out. One run at four places does not carry them.
Noticed by: the length of every Pause, of every wait after a jump, and the short seeks where a wait turns into a jump back (finding 22).
Sure: 10 units, 152 logs. Fitted to one test, then found again by others.
Evidence: cd-seek-coast (1001 ×7, 5000 ×2, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7501 #2 ×6, 7502 ×7, 9001 ×6, 101 ×2); cd-seek-long (1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×2, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×3); cd-seek-mid (1001 ×8, 5501 ×3, 5501 #2 ×3, 7001 ×7, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-sled-edges (7501 #2 ×2, 9001 ×6).
Left out: cd-seek-long 5000 ×2 (its disc is in the table from cd-seek-coast); cd-seek-mid 5000 ×2 (the same); cd-sled-edges 7502 ×2, 101 ×2 (The X-Files is timed by the three other tests); cd-sled-edges 5501 #2 ×2 (no turn was held long enough to time).

### 45. The subchannel Q runs about 1.5 or 2.6 sectors ahead of the data, depending on how the disc was pressed

**When a sector's INT1 comes, GetlocP already reports a position 1.3 to 2.6 sectors further on. The amount is a property of the disc: about 1.5 on The X-Files and 2.6 on Doom, on the same console.** How far the Q is ahead of the sector just announced, in sectors, from 64 GetlocPs a row, sent at 16 delays spread over a sector:

| Console | The X-Files, 1x | The X-Files, 2x | Doom, 1x | Doom, 2x |
|---|---|---|---|---|
| 5501 #2 | 1.48 (1.41 - 1.52) | 1.36 (1.25 - 1.45) | 2.60 (2.53 - 2.61) | 2.51 (2.43 - 2.60) |
| 7501 #2 | 1.47 (1.44 - 1.48) | 1.38 (1.27 - 1.44) | - | - |
| 7502 | 1.47 (1.43 - 1.51) | 1.40 (1.34 - 1.45) | - | - |
| 101 | 1.44 (1.39 - 1.49) | 1.37 (1.25 - 1.43) | - | - |

A second test (cd-lagdip) read the lead at 2x on more consoles and discs, in a new read that starts 3 s after a Pause. Median (range), sectors:

| Console | The X-Files | GameDay 2001 | Doom | Final Fantasy VII (USA) Disc 1 | Ridge Racer (USA) |
|---|---|---|---|---|---|
| 1001 | 1.38 (1.32 - 1.51) | - | 2.51 (2.43 - 2.59) | - | - |
| 5501 #2 | - | - | - | - | 2.44 (2.41 - 2.49) |
| 7501 #2 | - | 1.43 (1.35 - 1.50) | - | - | - |
| 7502 | 1.36 (1.27 - 1.49) | - | - | - | - |
| 9001 | - | - | - | 2.52 (2.50 - 2.63) | - |
| 101 | 1.43 (1.39 - 1.46) | - | 2.52 (2.50 - 2.55) | - | - |

Two more discs have the long lead. Median (range) at 1x and at 2x: Duke Nukem: Total Meltdown on the 101 2.61 (2.53 - 2.63) and 2.54 (2.52 - 2.59), Test Drive Off-Road on the second 7501 2.61 (2.60 - 2.61) and 2.55 (2.52 - 2.60).
So the 1001 and the 101 each show both leads, one with each kind of disc.
The Pause after a first INT1 tells the two kinds of disc apart without this test (finding 19): GameDay 2001 and the motocross disc behave like The X-Files, both Final Fantasy VII discs like Doom. At 2x the lead is 0.1 sector smaller: a fixed time in the console's decoder is a larger part of a shorter sector (explanation).
The two leads are 1.1 sectors apart, and so are the two Pauses.
psx-spx: does not mention it.
Corrected 2026-12-25, after the random check: cd-qlag uses 16 delays, not 64, and cd-lagdip starts a new read after a Pause.
Noticed by: games that watch GetlocP to catch a sector. An emulator that reports the Q of the sector it just delivered is one to three sectors behind a console.
Sure: 6 units, 53 logs, seven discs.
Evidence: cd-qlag (5501 #2 ×13, 7501 #2 ×8, 7502 ×4, 101 ×8); cd-lagdip (1001 ×4, 5501 #2 ×3, 7501 #2 ×3, 7502 ×3, 9001 ×3, 101 ×4).
Left out: cd-qlag 9001 ×1 (read no sector); cd-lagdip 1001 ×2, 7001 ×1 (read no sector); the third 5501 ×3 (its drive is dead).

### 24. The idle head plays a stretch of about one turn over and over

**After a seek, an Init or a Pause the drive does not stand still. It reads on past the target, jumps back one turn, reads up again, and so on. GetlocP climbs and falls back all the time.** Laps seen by GetlocP every 20 ms, first and last sector (median, as an offset) after three commands:

| After | lap starts at | lap ends at | sectors a lap |
|---|---|---|---|
| after Init (offset from 00:02:00) | -8 | -1 | 9 |
| after SeekL 00:30:00 (offset from 00:02:00) | 134,838 | 134,852 | 15 |
| after reading to 00:02:31 and a Pause (offset from 00:02:00) | 24 | 32 | 9 |

After Init the head circles from about 00:01:67 to 00:01:74, in the pregap of track 1, just before LBA 0. On the 5000, whose disc has the longer lead of finding 45, the laps after the SeekL and the Pause lie one sector farther on. At 20 ms a poll and 13 ms a sector the first or the last sector of a lap can be missed. Finding 47 polls every quarter sector and gives the exact rule after a SeekL.
Corrected 2026-12-25: the lap length was open. It is one turn less the time the jump takes, so it grows from 8 or 9 sectors at the start of the disc to 18 at 50:00 (finding 47). The 16-sector laps the old text found after SeekL 00:02:16 fit two jumps in a row.
Noticed by: any program that reads GetlocP while the drive is idle.
Sure: 11 units, 73 logs.
Evidence: cd-head (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×9, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2).

### 47. The hold after a SeekL: the head reads to target + 2, or on some spin-ups only to the target, then jumps back one turn

**A finished SeekL leaves the head reading. At a fixed place the head jumps back one turn, reads up to that place again, and repeats this for ever. The place is target + 2 as GetlocP shows it. After about one spin-up in eight it is the target itself (now and then target + 1), until the disc is stopped and started again.** A drive in the first state never turned early. In the second state about one seek in eight still turns at target + 2.
The sequence that shows it (cd-spinup-state): sixteen times Stop, 1 s, Init, then a SeekL to 10:00 and one to 29:01, each watched with GetlocP until the jump. Spin-ups by where the two seeks turned:

| Console | both at target + 2 or higher | both at target or + 1 | one of each |
|---|---|---|---|
| 1001 | 35 | 11 | 2 |
| 5000 | 32 | 0 | 0 |
| 5501 | 37 | 7 | 4 |
| 5501 #2 | 35 | 13 | 0 |
| 7001 | 33 | 12 | 3 |
| 7501 | 103 | 7 | 2 |
| 7501 #2 | 89 | 5 | 2 |
| 7502 | 97 | 12 | 3 |
| 9001 | 97 | 10 | 5 |
| 101 | 24 | 6 | 2 |

Without the 5000 that is 550, 83 and 23 of 656 spin-ups: the two seeks of one spin-up mostly agree. The 5000's disc has the longer subchannel lead of finding 45 and turns at target + 3.
The other two tests send one Init and never stop the disc, and a run of them keeps its kind too. The 1001 turned at 0 (median) in all three runs of cd-hold-after and at 2 in all three of cd-hold-loc. The 7001 did the opposite: 2 and 0. So it is a state, not a trait of a unit. On the other units single jumps of cd-hold-loc run from 0 to 2, on the 5000 always 3.
Either way the jump has the same length. Sectors from the highest one shown to the first one after the jump, median (middle 90%):

| Place | one turn holds | jump at 1x | jump at 2x |
|---|---|---|---|
| LBA 1,000 | 9.5 | 8 (8 to 8) | 7 (5 to 7) |
| LBA 130,462 | 15.7 | 14 (14 to 14) | 13 (13 to 14) |
| LBA 224,850 | 19.0 | 17 (17 to 18) | 17 (16 to 17) |

That is the turn less the 1 to 2 sectors the jump takes at 1x, and about 1 more at 2x at the two inner places. Sometimes the head jumps back twice in a row and shows a lap two turns down.
Corrected 2026-12-25, after a fresh reading: the jump at LBA 224,850 was read from only 14 of its jumps, and gave 18. The exceptions belong to the second state only.
Noticed by: a program that polls GetlocP after a seek. The value is within a turn below the target, not at the target.
Sure: 10 units, 129 logs. What in the spin-up sets the state is not known.
Evidence: cd-spinup-state (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-hold-after (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-hold-loc (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2).

### 46. When a SeekL's INT2 comes, GetlocP is usually one sector before the target and GetlocL two

**At the INT2 of a SeekL, GetlocP read target - 1 in 1,119 of 1,380 seeks and the target itself in 172. GetlocL read target - 2 in 1,168.** On the 5000, with the other kind of disc (finding 45), GetlocP read the target in 49 of 60 and GetlocL target - 2 in 49. Long seeks agree: after 3,528 seeks of 5 to 55 minutes GetlocP was at -1 in 2,563.
Explanation: a SeekL ends when the drive has read the header of the sector two before the target, and the next sector to be read is target - 1.
During the hold GetlocL goes on answering, one or two sectors behind GetlocP, and mostly two or three on the 5000's disc with the long lead. After each jump back it repeats the old header until the drive has read a new one, at 1x for up to about four sectors.
Corrected 2026-12-25, after the second random check: the lag of GetlocL behind GetlocP was given for The X-Files only.
Noticed by: code that checks the position after a seek and expects the target.
Sure: 10 units, 127 logs.
Evidence: cd-spinup-phase (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×6, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-sled (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×2, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-hold-locl (1001 ×4, 5000 ×2, 5501 ×4, 5501 #2 ×3, 7001 ×4, 7501 ×7, 7501 #2 ×6, 7502 ×2, 9001 ×5, 101 ×2).

## Seeks

### 48. A short seek ends when the disc brings the target round: a rule for its time

**A SeekL of up to 18 sectors takes d - 1.2 sector times plus a whole number of turns at 1x. d is the distance from the head to the target at the moment of the command. The head never stands still (finding 47), so the same seek from the same origin takes a different time at every moment. A seek with a jump has a least time: about 5.2 sector times on the 7001, 7501, 7502, 9001 and 101, about 6.2 on the 1001 and 5501. If the target comes sooner, the seek ends a sector or two past it, or two turns later.** SeekL sent at 20 moments, half a sector apart, after a seek to the origin; 12 distances, two places, both speeds.
To use the rule:

- The head is where GetlocP shows it. At the INT2 of a SeekL that is mostly the target - 1 (finding 46). It goes on one sector each sector time and falls back one turn when it has passed the origin by about 1.4.
- d counts in sectors and may be negative: the target lies behind the head. In both tests it is the target less the sector GetlocP showed just before (the Setloc for the SeekL stands between the two), plus the wait in cd-seek-phase.
- The turn at the origin is sqrt(89.73 + 0.0012058 x LBA) sectors (finding 43).
- The head needs time to jump. A seek with a jump lasts at least about 5.2 sector times on the 7001, both 7501s, the 7502, both 9001s and the 101. On the 1001 and both 5501s it is about 6.2, one sector more. If the target comes round sooner than that, the drive takes the target itself or the sector after it, when it can catch one of them. If it can't, the seek ends two turns later.

So the whole time at 1x, turns too, for targets up to 20 sectors away: take t = d - 1.2. If the target is ahead by at least 1.5 and by no more than a turn + 1.4, there is no jump and t is the time. Otherwise the head jumps. Add or take off whole turns until t lies between 0 and one turn. The time is the first of t, t + 1 and t + 2 that is not under the least time, and t + two turns if none is.
How the seeks ended, percent at t / t + 1 / t + 2 / t + one turn / t + two turns, and how many seeks. The rule and its two least times were made on cd-seek-map. cd-seek-phase is another test, whose head positions had set the 1.4 before:

| Case | 7001, 7501, 7502, 9001, 101: cd-seek-map | the same: cd-seek-phase | 1001, 5501: cd-seek-map | the same: cd-seek-phase |
|---|---|---|---|---|
| target ahead by up to a turn + 1.4: no jump, t = d - 1.2 | 100 / 0 / 0 / 0 / 0 (1,842) | 91 / 3 / 5 / 0 / 1 (2,541) | 97 / 3 / 0 / 0 / 0 (828) | 77 / 15 / 1 / 1 / 6 (1,170) |
| jump, t half a sector or more above the least time | 98 / 2 / 0 / 0 / 0 (1,867) | 85 / 13 / 1 / 0 / 0 (2,833) | 96 / 4 / 0 / 0 / 0 (711) | 83 / 12 / 4 / 0 / 1 (1,023) |
| jump, t up to half a sector above it | 98 / 2 / 0 / 0 / 0 (192) | 51 / 41 / 9 / 0 / 0 (350) | 71 / 12 / 17 / 0 / 0 (128) | 23 / 37 / 35 / 0 / 5 (115) |
| jump, t up to 1 sector too soon | 0 / 94 / 6 / 0 / 0 (310) | 1 / 55 / 43 / 0 / 1 (664) | 0 / 97 / 3 / 0 / 0 (112) | 1 / 48 / 47 / 0 / 4 (284) |
| jump, t 1 to 2 sectors too soon | 0 / 0 / 97 / 0 / 3 (369) | 1 / 0 / 55 / 0 / 43 (678) | 0 / 0 / 100 / 0 / 0 (75) | 0 / 1 / 55 / 0 / 44 (324) |
| jump, t more than 2 sectors too soon | 0 / 0 / 0 / 16 / 84 (1,348) | 0 / 0 / 0 / 22 / 76 (2,252) | 0 / 0 / 0 / 16 / 83 (798) | 0 / 0 / 0 / 21 / 75 (1,276) |

A target just passed or just ahead (d from -0.5 to 1.5) is a case of its own. In cd-seek-map 73% of these seeks ended without a jump, a sector or two past the target.
How many seeks the rule gets right to half a sector, turns included, with each of the two least times:

| Console | cd-seek-map, 5.2 | 6.2 | of | cd-seek-phase, 5.2 | 6.2 | of |
|---|---|---|---|---|---|---|
| 1001 | 848 | 991 | 1,120 | 891 | 1,103 | 1,440 |
| 5501 | 878 | 1,028 | 1,120 | 798 | 992 | 1,440 |
| 5501 #2 | 368 | 434 | 480 | 813 | 1,017 | 1,440 |
| 7001 | 996 | 846 | 1,120 | 1,076 | 1,068 | 1,440 |
| 7501 | 1,464 | 1,238 | 1,600 | 1,560 | 1,498 | 1,920 |
| 7501 #2 | 1,073 | 916 | 1,120 | 2,168 | 2,119 | 2,880 |
| 7502 | 309 | 263 | 320 | 766 | 741 | 960 |
| 9001 | 1,062 | 902 | 1,120 | 1,154 | 1,107 | 1,440 |
| 9001 #2 | 458 | 399 | 480 | - | - | - |
| 101 | 310 | 263 | 320 | 763 | 734 | 960 |

Each group with its own least time: 8,125 of 8,800 seeks of cd-seek-map and 10,599 of 13,920 of cd-seek-phase. With 5.2 for all of them it is 9,989 of cd-seek-phase. At 2x these numbers do not fit (2,408 of 8,800).
The 5000 is not in these counts. Its disc has the long lead (finding 45), and there a seek takes one sector more. With d - 0.2 in place of d - 1.2, and no jump from d = 0.5 on, the rule gives 883 of 1,120 seeks of cd-seek-map with the least time 6.2, and 790 with 5.2. So it goes with the 1001 and 5501, as far as one unit on another disc can show.
Corrected 2026-12-25: this finding first called the seeks that end one or two sectors late chance.
Explanation: a jump takes time, and the drive can end a seek on any of three sectors. The one turn or two after a miss are the next chances.

How well the first part holds by d, with the sectors of the last step added where GetlocP showed them. What is left between the rule and the console, in sectors (middle 90%), and how many whole turns are added, by d:

| | 1x, LBA 1,000 | 1x, LBA 130,462 | 2x, LBA 1,000 | 2x, LBA 130,462 |
|---|---|---|---|---|
| left over, median | -0.02 | -0.06 | -0.26 | -0.25 |
| middle 90% | -0.10 to 0.98 | -0.16 to 0.03 | -0.68 to 0.78 | -0.62 to -0.11 |
| the same without the seeks to LBA 1,006 | -0.10 to 0.04 | - | -0.70 to -0.08 | - |
| target ahead by less than about a turn: no turn added | d 2 to 11: 1,331 of 1,392 | d 2 to 18: 2,720 of 2,826 | d 3 to 12: 1,439 of 1,687 | d 3 to 18: 2,576 of 2,737 |
| just over a turn: one turn added | d 11 to 14: 1,137 of 1,297 | d 18 to 21: 1,045 of 1,173 | d 12 to 15: 836 of 1,298 | d 18 to 21: 905 of 1,082 |
| farther: the head jumps forward, one turn less | d 15 to 21: 1,684 of 1,751 | d 21 to 33: 1,875 of 1,988 | d 15 to 21: 897 of 1,755 | d 22 to 33: 1,621 of 1,681 |
| target just behind: one turn added | d -4 to 0: 634 of 646 | d -11 to 0: 1,063 of 1,081 | d -2 to 0: 269 of 286 | d -7 to 0: 906 of 908 |
| farther behind: two turns or more | d -15 to -7: 796 of 808 | d -15 to -13: 126 of 126 | d -15 to -5: 1,157 of 1,157 | d -15 to -10: 200 of 209 |

The 0.98 at 1x and the 0.78 at 2x come from the seeks to LBA 1,006. At their INT2 GetlocP mostly showed target - 2 where other seeks show target - 1, as LBA 1,005 is one of the sectors this copy of the disc does not show (finding 25). These seeks take the usual time. Only the reading is one short.
At 2x the seek ends about a quarter of a sector sooner than the rule, so take 1.45 there. For d between 0 and 2 the target may be caught or missed, and the count is mixed.
The 1.4 was set on these logs. The 1.2 comes from finding 22. Fastest and slowest of the 20 moments, in M cycles (median over the runs), and their difference in turns:

| Distance | 1x, LBA 1,000 | turns | 1x, LBA 130,462 | turns | 2x, LBA 1,000 | turns | 2x, LBA 130,462 | turns |
|---|---|---|---|---|---|---|---|---|
| 14 back | 2.64 - 10.12 | 1.7 | 3.45 - 14.86 | 1.6 | 1.60 - 5.36 | 1.7 | 1.69 - 7.30 | 1.6 |
| 10 back | 2.41 - 9.90 | 1.7 | 0.45 - 6.40 | 0.8 | 1.56 - 5.57 | 1.8 | 0.84 - 8.05 | 1.9 |
| 6 back | 2.40 - 9.88 | 1.7 | 0.41 - 4.29 | 0.5 | 1.47 - 5.25 | 1.7 | 0.18 - 2.09 | 0.5 |
| 2 back | 0.37 - 3.55 | 0.7 | 1.77 - 6.10 | 0.6 | 0.23 - 1.85 | 0.8 | 0.86 - 3.00 | 0.6 |
| 6 ahead | 1.72 - 10.03 | 1.9 | 1.71 - 15.64 | 2.0 | 0.89 - 5.13 | 2.0 | 0.88 - 7.90 | 2.0 |
| 8 ahead | 2.40 - 10.23 | 1.8 | 2.61 - 15.84 | 1.9 | 1.34 - 5.56 | 2.0 | 1.33 - 8.34 | 2.0 |
| 9 ahead | 2.39 - 9.87 | 1.7 | 2.85 - 15.86 | 1.8 | 1.55 - 5.92 | 1.9 | 1.37 - 7.91 | 1.8 |
| 10 ahead | 2.38 - 9.88 | 1.7 | 2.83 - 15.85 | 1.8 | 1.49 - 5.88 | 1.9 | 1.38 - 7.91 | 1.8 |
| 11 ahead | 2.38 - 9.87 | 1.7 | 2.83 - 15.86 | 1.8 | 1.48 - 6.11 | 2.1 | 1.38 - 7.91 | 1.8 |
| 12 ahead | 2.40 - 9.87 | 1.7 | 2.83 - 15.86 | 1.8 | 1.49 - 6.30 | 2.2 | 1.37 - 7.90 | 1.8 |
| 14 ahead | 2.38 - 10.06 | 1.7 | 2.80 - 6.02 | 0.5 | 1.44 - 5.92 | 2.1 | 1.38 - 8.00 | 1.8 |
| 18 ahead | 2.60 - 10.52 | 1.8 | 3.71 - 15.12 | 1.6 | 2.11 - 6.04 | 1.8 | 1.82 - 7.43 | 1.6 |

One turn is 4.31M cycles at LBA 1,000 and 7.10M at 130,462, at 1x.
Corrected 2026-12-25, after the random check: d is now defined by what the test read, the bound of the seek without a jump is given, and the row without LBA 1,006 is new.
Noticed by: games that sync to a seek. A fixed seek time makes loops that a console breaks.
Sure: 11 units, 93 logs. Fitted, tested on data not used for the fit.
Evidence: cd-seek-phase (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×4, 7501 #2 ×6, 7502 ×2, 9001 ×3, 101 ×2); cd-seek-map (1001 ×7, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×7, 7501 ×10, 7501 #2 ×7, 7502 ×2, 9001 ×7, 9001 #2 ×3, 101 ×2).

### 22. A SeekL a few sectors ahead waits for the sector: INT2 comes about n - 0.2 sectors after the command

**From a head one sector before the origin, a target n sectors after the origin costs about n - 0.2 sector times at 1x while n is less than a turn.** At the INT2 of the seek to the origin the test sends GetlocP, Setloc and the timed SeekL, one behind the other. The head is then at the origin - 1 as GetlocP shows it (1,372 of 1,984 seeks at LBA 1,000, 1,524 of 1,984 at 130,462) or up to three sectors further (all at 1x; at 2x much the same). This is one moment of the lap. Finding 48 has the rule for every moment, and there the same 6 sectors can cost 22 sector times. Sector times of the speed used, median (fastest - slowest):

| n | 1x, LBA 1,000 | 1x, LBA 130,462 | 2x, LBA 1,000 | 2x, LBA 130,462 |
|---|---|---|---|---|
| 1 | 0.8 (0.7 - 1.8) | 0.8 (0.7 - 0.8) | 1.6 (0.9 - 10.6) | 1.6 (0.9 - 18.3) |
| 2 | 1.8 (0.8 - 1.8) | 1.8 (1.7 - 1.8) | 1.6 (0.9 - 30.1) | 1.6 (0.9 - 18.3) |
| 3 | 2.8 (2.7 - 2.8) | 2.8 (2.7 - 2.8) | 2.4 (0.9 - 14.2) | 2.5 (1.9 - 18.4) |
| 4 | 3.8 (1.8 - 3.9) | 3.8 (3.7 - 3.8) | 3.2 (2.0 - 29.2) | 3.5 (2.9 - 19.3) |
| 6 | 3.8 (3.7 - 5.8) | 5.8 (5.7 - 5.8) | 5.3 (4.9 - 15.2) | 5.5 (4.9 - 68.4) |
| 8 | 7.8 (7.7 - 8.7) | 7.8 (7.7 - 7.8) | 9.5 (7.2 - 26.7) | 7.2 (6.2 - 38.0) |
| 10 | 19.3 (9.7 - 19.4) | 9.8 (7.8 - 9.8) | 9.5 (8.6 - 27.6) | 8.5 (6.6 - 38.1) |
| 12 | 21.3 (20.3 - 21.4) | 10.8 (9.7 - 11.8) | 12.6 (9.6 - 30.0) | 11.6 (9.0 - 12.6) |
| 14 | 21.3 (5.2 - 22.3) | 13.8 (13.7 - 13.8) | 22.7 (10.6 - 23.8) | 13.2 (10.7 - 13.7) |
| 16 | 7.2 (5.2 - 8.3) | 15.8 (15.7 - 31.5) | 7.6 (6.4 - 25.2) | 15.2 (14.6 - 77.8) |

Near the start of the disc (9.5 sectors a turn) a target just over a turn ahead costs a turn more: n = 10 and 11 in 91 and 94 of 124 seeks, n = 12 always. By 16 the drive jumps forward and gets there sooner again. In the middle (15.7 sectors a turn) the long times had not begun at n = 16. n = 6 at LBA 1,000 is short because most of those seeks began with the head two sectors further on. At 2x single seeks take a turn or several more, and n = 1 costs as much as n = 2.
Corrected 2026-12-25: the old text split each n by console. The split goes with the place of the head (finding 48), so the table now gives the spread over all units, at two places and both speeds.
Noticed by: loaders that skip a few sectors. A short skip forward is cheap; a skip of a turn is not.
Sure: 11 units, 62 logs.
Evidence: cd-seek-map (1001 ×7, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×7, 7501 ×10, 7501 #2 ×7, 7502 ×2, 9001 ×7, 9001 #2 ×3, 101 ×2); two seeks a cell a run.
Left out: the seeks back and those over 16 sectors; finding 48 checks its rule on them.

### 23. The same seek takes one of a few separate times, sectors and disc turns apart

**The same seek from the same place does not spread smoothly. Its times fall into groups about a disc turn apart, and inside a group they crowd at steps of one sector.** A 640-sector SeekL from LBA 19 at 1x, with the drive idle for 0, 1 or 2 s before it. In half of the rows the head had come back to LBA 19 from far out, in half from near by (finding 25). INT2 in M cycles, all units that read The X-Files:

| Idle before | first group (under 9M) | its median | a turn later (9M to 13M) | its median | longer |
|---|---|---|---|---|---|
| 0 s | 98 | 6.02 | 46 | 10.32 | 0 |
| 1 s | 84 | 6.32 | 58 | 10.66 | 2 |
| 2 s | 65 | 6.69 | 76 | 11.02 | 3 |

One turn at that place is 4.30M. How long the drive was idle moves the times from one group to another: with no wait after the seek back to LBA 19, two seeks in three were in the first group, after 2 s fewer than half. Each group also comes a little later the longer the drive was idle, about 0.3M cycles for a second.
The 5000 read another disc, whose turn is the same there (finding 43). It shows the same groups about one sector later. 16 seeks for each wait:

| Idle before | under 7.5M | 7.5M to 11.7M | longer |
|---|---|---|---|
| 0 s | 5 | 10 | 1 |
| 1 s | 6 | 8 | 2 |
| 2 s | 8 | 7 | 1 |

Corrected 2026-12-25: more units and all three waits. The old text had single values.
Corrected 2026-12-25, after a fresh reading: the table cut the first group in two at 6.6M cycles, so the text said that only one seek in five was in it after 2 s. One seek was counted twice.
Noticed by: a game that needs a seek to vary. Some games only get out of a retry loop because it does.
Sure: 10 units, 80 logs.
Evidence: cd-seek-path6 (1001 ×8, 5000 ×8, 5501 ×8, 5501 #2 ×8, 7001 ×14, 7501 ×8, 7501 #2 ×6, 7502 ×10, 9001 ×8, 101 ×2), the seek timed without polling.
Left out: the test's other distances.

### 49. SeekL times by distance, speed and place

**A table to test a seek model against.** Each SeekL is sent at once after the seek to the origin, so this is one moment of the head's lap. INT2 from the SeekL's write, in ms. Median (fastest - slowest) over 41 runs with The X-Files, three seeks each. The last two columns are the 5000 with its own disc, 6 runs. Near the start a turn is the same on both discs (finding 43). The spread is real: findings 23 and 48.

| Sectors | 1x from LBA 1,000 | 2x from LBA 1,000 | 1x from LBA 130,462 | 2x from LBA 130,462 | 5000, 1x from LBA 1,000 | 5000, 2x from LBA 1,000 |
|---|---|---|---|---|---|---|
| +1 | 12 (11 - 13) | 6 (6 - 18) | 12 (12 - 12) | 6 (5 - 96) | 12 (11 - 12) | 12 (6 - 55) |
| -1 | 13 (11 - 112) | 40 (6 - 56) | 12 (12 - 195) | 90 (5 - 97) | 49 (12 - 225) | 49 (6 - 55) |
| +2 | 25 (12 - 26) | 12 (6 - 13) | 25 (12 - 26) | 12 (11 - 110) | 25 (12 - 26) | 13 (6 - 189) |
| -2 | 99 (72 - 99) | 49 (42 - 55) | 181 (155 - 194) | 90 (77 - 96) | 226 (199 - 227) | 55 (48 - 162) |
| +4 | 52 (38 - 53) | 25 (18 - 26) | 52 (52 - 53) | 25 (25 - 116) | 52 (51 - 52) | 26 (18 - 82) |
| -4 | 73 (72 - 86) | 48 (42 - 162) | 155 (154 - 155) | 77 (64 - 77) | 199 (199 - 200) | 162 (148 - 163) |
| +8 | 105 (104 - 106) | 65 (52 - 179) | 105 (105 - 106) | 52 (39 - 53) | 105 (105 - 105) | 179 (45 - 179) |
| -8 | 273 (146 - 273) | 73 (66 - 136) | 102 (101 - 102) | 50 (49 - 51) | 146 (145 - 146) | 72 (72 - 73) |
| +16 | 98 (85 - 112) | 168 (48 - 170) | 212 (212 - 421) | 105 (105 - 118) | 112 (98 - 112) | 55 (55 - 169) |
| -16 | 293 (267 - 294) | 146 (70 - 147) | 204 (204 - 205) | 101 (101 - 116) | 266 (266 - 293) | 69 (69 - 146) |
| +32 | 285 (144 - 299) | 92 (84 - 149) | 216 (215 - 425) | 107 (107 - 108) | 285 (158 - 299) | 148 (85 - 149) |
| -32 | 94 (93 - 308) | 160 (53 - 167) | 200 (200 - 201) | 99 (86 - 100) | 107 (93 - 320) | 166 (89 - 166) |
| +64 | 343 (116 - 344) | 108 (107 - 115) | 223 (223 - 433) | 111 (110 - 119) | 344 (117 - 344) | 108 (107 - 115) |
| -64 | 289 (135 - 290) | 80 (80 - 94) | 193 (193 - 193) | 96 (83 - 97) | 288 (134 - 288) | 79 (79 - 80) |
| +128 | 306 (179 - 307) | 89 (88 - 209) | 238 (237 - 238) | 118 (105 - 125) | 308 (295 - 309) | 96 (89 - 203) |
| -128 | 325 (184 - 325) | 98 (93 - 218) | 178 (177 - 178) | 89 (88 - 284) | 322 (321 - 323) | 97 (90 - 160) |
| +256 | 131 (104 - 359) | 172 (65 - 179) | 477 (267 - 477) | 133 (120 - 237) | 362 (121 - 363) | 174 (60 - 181) |
| -256 | 141 (115 - 268) | 83 (70 - 197) | 147 (146 - 148) | 73 (72 - 80) | 137 (124 - 390) | 75 (68 - 181) |
| +512 | 205 (103 - 332) | 108 (95 - 229) | 534 (115 - 535) | 162 (70 - 267) | 219 (212 - 467) | 169 (99 - 226) |
| -512 | 151 (137 - 391) | 89 (74 - 202) | 502 (110 - 503) | 146 (133 - 251) | 143 (142 - 395) | 165 (70 - 197) |
| +1,024 | 160 (132 - 389) | 136 (72 - 257) | 222 (196 - 223) | 111 (104 - 307) | 334 (150 - 788) | 202 (75 - 258) |
| +2,048 | 407 (176 - 561) | 158 (145 - 281) | 203 (202 - 412) | 206 (101 - 311) | 223 (183 - 968) | 200 (161 - 489) |
| +4,096 | 383 (253 - 635) | 313 (190 - 513) | 273 (272 - 485) | 242 (136 - 452) | 326 (318 - 580) | 281 (216 - 353) |
| +8,192 | 401 (253 - 678) | 283 (200 - 1,027) | 439 (252 - 654) | 219 (217 - 536) | 306 (159 - 548) | 307 (205 - 405) |
| +16,384 | 430 (287 - 850) | 283 (211 - 704) | 306 (280 - 717) | 258 (238 - 469) | 545 (265 - 965) | 272 (201 - 412) |
| +32,768 | 506 (368 - 692) | 414 (328 - 798) | 310 (307 - 760) | 269 (168 - 480) | 430 (284 - 728) | 432 (288 - 510) |
| +65,536 | 530 (493 - 710) | 431 (338 - 759) | 345 (327 - 824) | 293 (278 - 517) | 748 (400 - 753) | 453 (360 - 621) |
| +131,072 | 657 (611 - 1,062) | 616 (505 - 800) | - | - | 977 (611 - 1,019) | 679 (578 - 884) |

The ranges of the first four columns leave out the 5% fastest and slowest; those of the 5000 are whole, as there are too few seeks. Five seeks that gave no INT2 are left out (three on the first 5501, one each on the 7001 and the first 7501). Three things to copy: a seek to a sector just ahead costs only the wait. A seek of a few sectors back costs from about half a turn to two turns, and which it is changes with the distance and the place, not steadily. From about 1,000 sectors on, the time grows slowly: 131,072 sectors cost about four times what 1,024 cost.
Noticed by: everything that loads.
Sure: 11 units, 47 logs.
Evidence: cd-seek (1001 ×4, 5000 ×6, 5501 ×6, 5501 #2 ×2, 7001 ×4, 7501 ×8, 7501 #2 ×4, 7502 ×4, 9001 ×6, 9001 #2 ×2, 101 ×1).
Left out: the 5000's seeks from the middle of its own disc.

### 26. Long seeks take 0.2 to 1.6 s and repeat only loosely

**SeekL from 00:02 out to a place and back in, at 1x, median seconds:**

| Console | 05:00 out / in | 30:00 out / in | 55:00 out / in | 55:00 out, range |
|---|---|---|---|---|
| 1001 | 0.34 / 0.29 | 0.82 / 0.77 | 1.01 / 1.05 | 0.96 - 1.06 |
| 5000 | 0.45 / 0.34 | 0.78 / 0.89 | 1.19 / 1.06 | 0.88 - 1.33 |
| 5501 | 0.76 / 0.39 | 0.81 / 1.03 | 1.02 / 0.95 | 1.00 - 1.03 |
| 5501 #2 | 0.36 / 0.40 | 0.60 / 0.77 | 1.04 / 1.07 | 1.01 - 1.06 |
| 7001 | 0.32 / 0.40 | 0.60 / 0.88 | 1.06 / 1.05 | 1.03 - 1.07 |
| 7501 | 0.34 / 0.39 | 0.63 / 0.74 | 1.31 / 0.88 | 0.79 - 1.32 |
| 7501 #2 | 0.33 / 0.41 | 0.61 / 0.81 | 1.08 / 1.02 | 1.05 - 1.37 |
| 7502 | 0.34 / 0.40 | 0.62 / 0.61 | 0.86 / 1.00 | 0.81 - 1.35 |
| 9001 | 0.33 / 0.40 | 0.62 / 0.64 | 1.07 / 0.91 | 0.84 - 1.36 |
| 101 | 0.33 / 0.39 | 0.61 / 0.62 | 1.33 / 0.95 | 1.06 - 1.36 |

Near the end of a disc it takes hardly longer. To 57:19 it took 1.01 s (median; 0.85 - 1.35 on the 1001, 7001 and 7502), and to 69:59 on a longer disc 1.09 to 1.63 s, four seeks on the 9001.
The first 5501 is left out of the title's range. Single seeks on it took up to 2.83 s, and three gave no INT2.
Extended 2026-12-25: more units and the seek to the disc's end.
Corrected 2026-12-25, after a fresh reading: the text said that seeks to the end of a full disc take longer still. They do not.
Noticed by: load times.
Sure: 10 units, 50 logs.
Evidence: cd-sled (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×2, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-seek-far (1001 ×2, 7001 ×2, 7502 ×2, 9001 ×2).

### 50. A seek of up to about 790 tracks is hops only, a longer one a sled move that lands short or past, then hops of 100 to 125 tracks

**Up to about 790 tracks the head goes all the way in hops of 100 to 125 tracks. From about 840 tracks on the sled moves first, once. It lands off the target, and on which side depends on the seek: outward from the start of the disc mostly past it, inward and outward from the middle mostly short of it, and in the longest seeks short. Hops close the gap.** No polled seek had a distance between the two. The first hop shows 1.4M cycles after the command at 1x and 1.2M at 2x. After that a hop comes every 1.14M cycles at 1x (middle 80%: 0.95M to 1.34M) and every 0.83M at 2x (0.71M to 1.03M). On the way out it moves the head about 102 tracks, on the way in about 111. Back in after an outward move that went past, it is about 125.

In sectors: from LBA 1,000 outward 7,168 sectors went in hops and 8,192 with the sled, from LBA 130,462 up to 12,288 sectors either way in hops. Of the seeks of up to 800 tracks the first place GetlocP showed was more than 200 tracks away in 25 of 1,378 (cd-seek-coast) and 1 of 624 (cd-seek-mid), often far outside the seek, so the head had slipped there. Of the longer ones it was in 1,479 of 1,484 and 1,245 of 1,248.

The sled's own time is not known: no test timed it, and there is no rule for it here. Where the sled landed, in tracks (positive: short of the target), and the tracks a hop moved the head, median (middle 80%), from GetlocP polled during the seek and the geometry of finding 43. The first three columns are only from seeks with a sled move:

| Test | landed: median (middle 80%) | short by over 20 | past by over 20 | hop outward | hop inward | back after going past, outward seek |
|---|---|---|---|---|---|---|
| cd-seek-coast | -58 (-346 to 263) | 587 of 1,479 | 820 | 102 (89 to 128), 2,183 hops | 111 (92 to 136), 1,777 hops | 125 (103 to 144), 505 hops |
| cd-seek-mid | 1 (-314 to 279) | 585 of 1,245 | 590 | 104 (85 to 128), 983 hops | 107 (92 to 129), 808 hops | 123 (103 to 139), 437 hops |
| cd-seek-long | 138 (-133 to 469) | 584 of 851 | 210 | 106 (96 to 117), 184 hops | 108 (96 to 122), 531 hops | 119 (105 to 136), 67 hops |
| cd-seek-far | 472 (302 to 640) | 114 of 114 | 0 | 102 (92 to 119), 255 hops | 106 (95 to 124), 119 hops | - |

The side it lands on, short by over 20 tracks / past by over 20 / all, by seek:

| Test | outward from LBA 0 or 1,000, up to 10,700 tracks | outward from LBA 130,462 or farther | inward, up to 10,700 tracks | 15,700 tracks and more, both ways |
|---|---|---|---|---|
| cd-seek-coast | 106 / 701 / 843 | 98 / 3 / 106 | 383 / 116 / 530 | - |
| cd-seek-mid | 91 / 508 / 622 | 310 / 61 / 416 | 184 / 21 / 207 | - |
| cd-seek-long | 24 / 130 / 172 | - | 161 / 0 / 172 | 329 / 0 / 335 |
| cd-seek-far | - | 8 / 0 / 8 | - | 106 / 0 / 106 |

One seek of cd-seek-long, outward from LBA 44,850 to 130,425, was about even: 70 short and 80 past of 172. No seek of 10,700 to 15,700 tracks was polled.
By unit the outward hop's median runs from 90 to 116 tracks in cd-seek-coast. After an inward move that went past there are too few hops to say (55 and 16).
One such seek, on a 9001 (M cycles : sectors from the target): 24.85 : -13,732, then -11,705, -9,715, -7,548, -5,203, -2,872, -946, -316, -97, -7.
So the time of a long seek is the sled's time, plus about 34 ms at 1x or 25 ms at 2x for every hop the sled was off by, plus the wait for the sector.
Corrected 2026-12-25, after a fresh reading: seeks without any sled move were counted in the landing columns, which made two of three land short. And the time between hops was only the one at 1x. After a second reading: the side is given by seek. Over all of them it looks even, and that is only the mix of seeks tried.
Noticed by: the shape of the seek-time table (finding 49), and a program that polls GetlocP during a seek: it sees these places.
Sure: 10 units, 156 logs. The tracks are computed through finding 43. One log of cd-seek-long, on the 101, ran on Duke Nukem: Total Meltdown. Counted as hops: moves of 40 to 170 tracks, 0.6M to 1.6M cycles after the last one, from a place more than 180 tracks from the target, and towards it.
Evidence: cd-seek-coast (1001 ×7, 5000 ×2, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7501 #2 ×6, 7502 ×7, 9001 ×6, 101 ×2); cd-seek-mid (1001 ×8, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×7, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-seek-long (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×2, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×3); cd-seek-far (1001 ×2, 7001 ×2, 7502 ×2, 9001 ×2).

### 25. Where the first jump of a medium seek lands depends on the unit and, on most units, on a long seek made before

**A 640-sector SeekL from LBA 19 at 1x first lands off the target, up to 132 sectors past it or 78 short of it on The X-Files, then corrects. The error differs by unit. On six of nine units it lands farther out when the head had come back from far out three seeks earlier, instead of from near by; on the other three the two are alike.** The order in the test: a seek back to LBA 19 (from 200,400 or from 639), a control seek to 659, a seek back to 19, then the seek shown here. So the seek just before it is the same in both columns, and the effect of the far one lasts through two short ones. First sector shown after the jump, relative to the target, median (range):

| Console | came back from LBA 200,400 | came back from LBA 639 | seeks of each |
|---|---|---|---|
| 1001 | -21 (-68 to 17) | -35 (-40 to -30) | 8 |
| 5000 | -49 (-162 to 56) | 37 (-29 to 65) | 8 |
| 5501 | 5 (-30 to 56) | 4 (-40 to 46) | 8 |
| 5501 #2 | 46 (27 to 74) | 27 (17 to 27) | 8 |
| 7001 | 60 (17 to 132) | 27 (-2 to 46) | 14 |
| 7501 | -2 (-57 to 17) | -66 (-67 to -48) | 8 |
| 7501 #2 | 103 (-30 to 113) | 17 (-30 to 65) | 6 |
| 7502 | -59 (-78 to -30) | -54 (-77 to -30) | 10 |
| 9001 | 9 (-49 to 36) | -11 (-30 to 9) | 8 |
| 101 | 18 (8 to 27) | 18 (17 to 19) | 2 |

The disc has a part in this. GetlocP does not show some sectors of a disc on every pass, and which ones depends on the copy. On the older copy of The X-Files LBA 653, just short of this target, is one of them. It was skipped in 32 to 93% of the passes, by unit. The 7001 was also run with another copy. That one shows 653 and skips others: LBA 630 in 64 of 74 passes of this test, against 0 of 88 on the older copy. After a far seek the 7001's median was 94 past the target with the older copy (8 seeks) and 55 with the other (6 seeks). That is a hint and no more: the seeks are few and the two ranges overlap. All other American consoles and the 7502 used the older copy.
The shift runs from 14 sectors (1001) to 86 (second 7501). The 5000 read another disc, and there the far seek is the shorter one. So there is no single value to copy.
Corrected 2026-12-25: more units and all logs; the claim stands.
Corrected 2026-12-25, after the second random check: the text called the far seek the one just before, and said that LBA 653 is never or seldom shown on any console.
Noticed by: nothing directly. It is one source of the spread in finding 49.
Sure: 10 units, 80 logs.
Evidence: cd-seek-path6 (1001 ×8, 5000 ×8, 5501 ×8, 5501 #2 ×8, 7001 ×14, 7501 ×8, 7501 #2 ×6, 7502 ×10, 9001 ×8, 101 ×2), 1x, no idle time before the seek.
Left out: the test's cells with 1 or 2 s idle, and its other distances.

### 52. Where a 40-track jump lands swings by several tracks with the angle of the disc

**The same jump of 40 tracks, by Setloc and ReadN out of a running read, started at twelve angles over one turn, landed up to 7 tracks apart (median spread 5.7 tracks at 1x, 4.6 at 2x).** That is part of why the same seek does not take the same time twice.
Explanation: a disc is never quite centred, so its tracks move under the head once a turn.
Corrected 2026-12-25, after the random check: the jump is a ReadN out of a running read, not a seek from rest.
Noticed by: nobody directly. A model without it repeats seek times too exactly.
Sure: one unit (SCPH-7001), 4 logs.
Evidence: cd-jump-angle (7001 ×2); cd-jump-angle2x (7001 ×2).

### 7. A command written during a SeekL cancels the SeekL's INT2

**The command gets its own answer. The seek's INT2 never comes, although the head goes on and holds at the target.** This held for 1,892 of 1,892 trials: Getstat, Setloc, Mute, Demute, Setmode, Setfilter, GetlocL, GetlocP, GetTN, GetTD and Test 20h, each 172 times, sent 0.2M and 2M cycles into a seek at 1x. A Pause does the same, though it is itself refused with INT5: no INT2 in 344 of 344 trials of another test (finding 8). 172 of 172 seeks without a command gave their INT2. A second test sent Getstat 5 to 300 ms into a seek and GetlocP at 50 ms, then waited 3 s: no INT2 in 126 of 126 trials.
GetID gives its own INT3 and its own second response (144 INT2, 28 INT5). The seek's INT2 does not come. The INT5s are all the 7502's: it refuses the American disc (finding 53).
Not tried: Play, ReadN, ReadS, SeekL, SeekP, Stop, Init, MotorOn and ReadTOC during a SeekL, and any command during a SeekP.
Extended 2026-12-25: a second test, more units, and the 7502's INT5 explained.
psx-spx: says only that GetlocP "does work during Seek". It does, but the seek then never answers.
Corrected 2026-12-25, after a fresh reading: the 1,892 trials hold no Pause. Its trials come from cd-seek-pause and are counted by themselves.
Noticed by: any program that polls Getstat or GetlocP while it waits for a seek. On a console it has to watch the seek bit, not wait for the INT2. It must first see the bit set: of 21 Getstats sent 5 ms after the SeekL, the 3 answered at once still read 02h, the 18 answered 10 to 14 ms after the SeekL read 42h.
Sure: 10 units, 150 logs.
Evidence: cd-seek-cmd (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-seek-cancel (1001 ×3, 5501 ×1, 7501 ×6, 7501 #2 ×6, 7502 ×3, 101 ×2); cd-seek-path (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-seek-pause (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2) (cd-seek-path polls GetlocP during a seek, at both speeds: no INT2 comes, and the head reaches the target).

### 29. Whether GetlocL is answered during a SeekL is a state of the drive: a read turns it off, some restarts of the disc turn it on

**Once a ReadN or ReadS has delivered a sector, a GetlocL sent during a later SeekL is refused with INT5, 80h. Pause and Init do not change that. A Stop, 1 s and Init can make it answer again (INT3, the header of about the place the head left). In cd-locl-arm2 that depended on where the head stood at the Stop, and the places differed by console. Until the next read delivers a sector, it goes on answering.**
Three tests of 2026-12-25 show it on five consoles, each with a disc of its own: the 7001 with The X-Files (USA) Disc 1, the second 5501 with The X-Files (USA) Disc 4, the second 7501 with Test Drive Off-Road, the 9001 with Final Fantasy VII (USA) Disc 1, the 101 with Duke Nukem: Total Meltdown. A row is one sequence of commands, then SeekLs with eight GetlocLs each, 0.15M cycles apart. No row mixed answers and refusals.

What turns the answers off: a read that delivers a sector. After one, the later SeekLs answered in 0 of 300 rows (cd-locl-arm: ReadN, two ReadNs, ReadS, ReadN and Pause, ReadN and Pause and Init), 60 on each console.

What leaves them on. The drive answered first, then came one of these, then it was asked again. Rows still answered:

| Between the two | 101, 9001, second 5501 (cd-locl-arm2) | 7001, second 5501, second 7501 (cd-locl-arm3) |
|---|---|---|
| nothing | 26 of 26 | 24 of 24 |
| a ReadN cut off by a SeekL after 0.3M cycles, before its first sector | 26 of 26 | 24 of 24 |
| two such ReadNs | 28 of 28 | 24 of 24 |
| a SeekP | 29 of 29 | 24 of 24 |
| Setmode to the other speed and back | 29 of 29 | 24 of 24 |
| three SeekLs | 29 of 29 | 24 of 24 |
| a ReadN that delivers a sector | 0 of 29 | 0 of 24 |

None of these turns the answers on. Where cd-locl-arm2 found the drive refusing before them, it still refused after them in 224 of 224 rows (7001, second 5501, second 7501).

What turns them on. The drive was refusing after a read. Then a SeekL to a place, Stop, 1 s, Init (cd-locl-arm2). Tries that answered afterwards:

| Stopped at | 9001 | 101 | 7001 | second 5501 | second 7501 |
|---|---|---|---|---|---|
| 00:02:10 | 12 of 12 | 12 of 12 | 12 of 12 | 12 of 12 | 12 of 12 |
| 01:00:00 | 12 of 12 | 0 of 12 | 12 of 12 | 12 of 12 | 12 of 12 |
| 04:00:00 | 12 of 12 | 12 of 12 | 12 of 12 | 12 of 12 | 0 of 12 |
| 08:00:00 | 12 of 12 | 12 of 12 | 12 of 12 | 12 of 12 | 0 of 12 |
| 15:00:00 | 12 of 12 | 12 of 12 | 0 of 12 | 0 of 12 | 0 of 12 |

Init without a Stop, at the same five places: 0 of 300.
At 15:00 the second 5501 is not all one way. Other rows of the two tests also stop there while the drive refuses. In those it answered afterwards in 9 of 60 and 5 of 61 tries. The 7001 never did (0 of 69 and 0 of 84), nor did the second 7501 (0 of 69 and 0 of 84). The 9001 and the 101 answered in all.
A Stop at a place that does not turn the answers on does not turn them off either. In cd-locl-arm nearly every row begins with a Stop at 15:00, 1 s, Init. On the 7001, the second 5501 and the second 7501 a row without a read that followed an answering row answered in 45 of 45 cases. The 9001 and the 101 show nothing about this, since a Stop at 15:00 turns the answers on there. Rows with a second Stop near the start of the disc are not counted.
The header given in the first SeekL from 04:00:00 was 2 sectors before that place to 2 after it (339 rows).

Older runs. In cd-getlocl-seek (six SeekLs, six SeekPs and six ReadNs from 29:01, no Stop) a run answers or refuses from its first SeekL on, and the reads end the answers:

| GetlocL answered during | runs that start with answers (19) | runs that start refused (24) |
|---|---|---|
| the six SeekLs | 114 of 114 | 0 of 144 |
| the six SeekPs | 0 of 114 | 0 of 144 |
| the first ReadN | 19 of 19 | 0 of 24 |
| the later ReadNs | 0 of 95 | 0 of 120 |

So during a SeekP it was never answered. In cd-spinup-phase, which stops the disc ten times and reads nothing, 456 of 460 GetlocLs were answered, on all ten units. The 4 refusals are in three runs: the second 7501's run 3, the 1001's run 2 and the 9001's run 6. All three refused after their first Stop, which comes right behind the Init that opens the test, with no seek between them. That is an exception to the first row of the table above, if the head was at the start of the disc then; the test did not read it out. The 9001 refused after its second Stop too, which came with the head at 50:00.
What ran before a run should decide how it starts. The session folders have a `lock.json` that lists the logs, taken here as the order of the runs. All runs of cd-getlocl-seek and cd-seek-cmd (which reads nothing), by the last program before them that read or stopped the disc:

| Last program | cd-getlocl-seek starts with answers | cd-seek-cmd answers |
|---|---|---|
| cd-spinup-state or cd-spinup-trend (Stop and restart) | 14 of 18 | 14 of 18 |
| cd-getlocl-seek (reads) | 0 of 2 | - |
| cd-boot-steps (reads) | 0 of 9 | 0 of 9 |
| cd-boot-read (reads) | 4 of 7 | 4 of 7 |
| cd-ramdump (reads and then restarts) | 0 of 6 | 0 of 6 |
| none in the session | 1 of 1 | 3 of 3 |

Three groups, 28 runs, are not explained:

- After cd-ramdump all 12 runs were refused, on the second 7501. That test stops the disc with the head at 30:00, which the new tests did not try. The refusals from 04:00, 08:00 and 15:00 do not settle it: in run 3 of cd-spinup-phase this 7501 refused, was stopped at 50:00, and answered.
- After a restart, 8 runs were refused, all on the 7502. But in cd-spinup-phase the 7502 answered 70 of 70 times after a Stop. It has not run the new tests.
- After cd-boot-read, which reads, 8 runs were answered: on the 5501, 7501 and 9001. Other runs on the 5501 and 9001 after the same program were refused.

One unit of each model ran the new tests, and each had another disc. So the places cannot be given to a model, a unit or a disc. Why the place matters is not known.
Corrected 2026-12-25: the old finding took the state for a difference between units and models. That was wrong.
psx-spx: says GetlocL "fails (with error code 80h)" in the seek phase. That holds for SeekP, and for SeekL and the seek of a ReadN once something has been read.
Noticed by: a program that polls GetlocL during a seek. A game has read before it seeks, so the refusal is the usual case.
Sure: 10 units, 168 logs. The three tests of 2026-12-25 ran on one unit each of five models.
Evidence: cd-locl-arm (5501 #2 ×3, 7001 ×3, 7501 #2 ×3, 9001 ×3, 101 ×3); cd-locl-arm2 (5501 #2 ×3, 7001 ×3, 7501 #2 ×3, 9001 ×3, 101 ×3); cd-locl-arm3 (5501 #2 ×2, 7001 ×2, 7501 #2 ×2); cd-getlocl-seek (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-spinup-phase (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×6, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-seek-cmd (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2).

### 28. The lead-out of pressed discs can be sought far past the end the table of contents gives

**SeekP into the lead-out completed with INT2 in 185 of 186 steps, on five discs, from 30 s to 15 minutes past the end but never beyond 74:00:00. The one failure was 74:00:00 on Championship Motocross, whose lead-out starts at 69:06: INT5, 16h 10h.** These are from cd-leadout. The SeekPs past the end in cd-pastend completed too (18 of 18). Steps by disc in cd-leadout: The X-Files 117, Moto Racer World Tour 32, NFL GameDay 2001 27, Final Fantasy VII (Japan) Disc 3 6, Championship Motocross 4. GetlocP reports track AAh, index 01 there.
SeekL into the lead-out needs data sectors. On The X-Files and Final Fantasy VII, which are data to the end, it completed every time (84 rows). On Moto Racer World Tour, which ends in audio tracks, it failed every time after 8.40 to 8.60 s: INT5 with 06h 04h (20 rows) or 16h 04h (4 rows: the first SeekL of a run, one each on the 1001, 5501, 7501 and 9001). In those the INT3 already had stat 12h, so the shell-open bit (10h) was still set from before. These 24 rows come from 4 logs.
Corrected 2026-12-25: the discs are counted and named, and the second form of the error is new.
Corrected 2026-12-25, after a fresh reading: the 16h 04h rows were said to be all of one run on the 1001.
Noticed by: copy protections and disc tests that look past the end. Known cases: none.
Sure: 10 units, 40 logs.
Evidence: cd-leadout (1001 ×4, 5000 ×1, 5501 ×4, 5501 #2 ×1, 7001 ×1, 7501 ×5, 7501 #2 ×1, 7502 ×1, 9001 ×3, 101 ×1); cd-pastend (1001 ×2, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×1, 7501 ×4, 7501 #2 ×1, 7502 ×1, 9001 ×3, 101 ×1).

## Speed changes

### 35. A read or seek sent soon after a speed change completes at a fixed time after the Setmode, not after its usual time

**The move waits for the disc. A SeekL or ReadN sent up to 400 ms after a Setmode that changes speed completes about 0.7 s after that Setmode going to 2x and about 0.62 s going to 1x, however late it was sent. Sent after a second, it takes its usual time.** That is near the start of the disc: the head goes 300 sectors on from 00:02:16. Completion after the Setmode's INT3 (the SeekL's INT2, the ReadN's first INT1), ms, median of all and lowest - highest median of a unit:

| Sent after, ms | SeekL, 1x to 2x | SeekL, 2x to 1x | ReadN, 1x to 2x | ReadN, 2x to 1x |
|---|---|---|---|---|
| 50 | 697 (572 - 807) | 621 (536 - 779) | 725 (596 - 807) | 632 (546 - 933) |
| 100 | 685 (573 - 806) | 623 (535 - 858) | - | - |
| 150 | 700 (569 - 805) | 617 (531 - 1,132) | - | - |
| 200 | 700 (583 - 1,427) | 621 (541 - 780) | 715 (598 - 826) | 633 (555 - 797) |
| 300 | 676 (576 - 804) | 632 (536 - 774) | - | - |
| 400 | 698 (591 - 898) | 610 (541 - 771) | 722 (587 - 820) | 667 (561 - 811) |
| 500 | 701 (587 - 904) | 665 (624 - 1,170) | - | - |
| 600 | 766 (700 - 951) | 906 (746 - 965) | - | - |
| 700 | 817 (763 - 895) | 1,016 (798 - 1,280) | 812 (776 - 909) | 1,027 (800 - 1,063) |
| 800 | 930 (880 - 983) | 958 (910 - 1,154) | - | - |
| 1,000 | 1,097 (1,055 - 1,297) | 1,165 (1,109 - 1,293) | - | - |
| 1,500 | 1,602 (1,570 - 1,791) | 1,670 (1,609 - 1,808) | - | - |

Farther out the change itself is shorter (finding 51), and a move after it was not timed there.
Most of the highest medians are the first 5501's. 35 of its SeekLs and 10 of its ReadNs ended in INT5, 6 and 1 had no answer within 5 s. Those are not in the medians. No other unit had one. Without it a SeekL sent after 200 ms completes at 583 - 811 ms (to 2x) and 541 - 776 ms (to 1x) by unit.
The same seek without a speed change took 0.24 s at 1x and 0.07 s at 2x (median of the units).
The BIOS does this at every boot. In a test that repeats its commands a ReadN right after Setmode 80h gave its first sector after 0.74 s (median, 0.51 - 3.55), against 0.03 s without the change. 7 of the 306 ReadNs after the change gave no sector within the 4 s the test waits and are not in this.
Worms Armageddon (Europe) sends Setmode 80h, a Pause 55 ms later, then Setmode A0h, Setloc 00:02:16 and ReadN. In a test that repeats this (Pause 50 or 55 ms after the Setmode) the first sector came 0.62 s after the ReadN (median, 0.45 - 2.67) and came at all in 1,407 of 1,410 tries.
The disc is at its final speed when the first sector comes. In cd-spinramp the sectors after a change to 2x came 223,296 to 227,313 cycles apart (means over 0.1 s, one unit), from the first 0.1 s on.
Corrected 2026-12-25: more units and delays, and the boot sequence.
Corrected 2026-12-25, after the random check: Worms sends its Pause 50 to 55 ms after the Setmode, not at once.
Corrected 2026-12-25, after a fresh reading: the text did not say that all of this is near the start of the disc. And where one try of a pair failed, the other had been left out, which changed medians of the first 5501.
Noticed by: every boot; any game that switches speed before it loads, such as Worms Armageddon.
Sure: 11 units, 133 logs.
Evidence: cd-speed (1001 ×4, 5000 ×6, 5501 ×6, 5501 #2 ×5, 7001 ×4, 7501 ×8, 7501 #2 ×4, 7502 ×4, 9001 ×6, 9001 #2 ×2, 101 ×1); cd-boot-read (1001 ×4, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×6, 7501 #2 ×6, 7502 ×2, 9001 ×3, 101 ×2); cd-speedpause (1001 ×4, 5000 ×6, 5501 ×6, 5501 #2 ×2, 7001 ×4, 7501 ×8, 7501 #2 ×4, 7502 ×4, 9001 ×6, 9001 #2 ×2, 101 ×1); cd-spinramp (5501 #2 ×2).

### 51. After Setmode changes the speed, GetlocP stands still until the disc has reached it: 0.2 to 0.6 s

**During a speed change the drive reads nothing. GetlocP answers with the last position until the disc turns at the new speed, then shows a place many sectors on, because the head kept following the track.** When the longest stretch without a new position ended, seconds after the Setmode's INT3, median:

| Console | 00:02 to 1x / 2x | 14:00 to 1x / 2x | 26:30 to 1x / 2x | 42:00 to 1x / 2x | 56:00 to 1x / 2x |
|---|---|---|---|---|---|
| 1001 | 0.44 / 0.59 | 0.36 / 0.42 | 0.31 / 0.35 | - | - |
| 5501 #2 | 0.40 / 0.55 | 0.31 / 0.40 | 0.28 / 0.33 | 0.25 / 0.29 | 0.23 / 0.27 |
| 7501 | 0.50 / 0.59 | 0.39 / 0.42 | 0.34 / 0.35 | 0.29 / 0.31 | 0.27 / 0.27 |
| 7501 #2 | 0.38 / 0.51 | 0.30 / 0.33 | 0.27 / 0.28 | 0.24 / 0.24 | 0.22 / 0.22 |
| 7502 | 0.39 / 0.48 | 0.30 / 0.34 | 0.27 / 0.29 | - | - |
| 9001 | 0.38 / 0.47 | 0.30 / 0.35 | 0.27 / 0.28 | - | - |
| 101 | 0.42 / 0.52 | 0.33 / 0.37 | 0.30 / 0.31 | 0.26 / 0.28 | 0.25 / 0.26 |

Discs: The X-Files, but 17 of the 61 logs are Doom's (all of the 9001's among them) and 5, on the second 5501, an audio disc's of 76 minutes. On that one it was 0.23 s to 1x and 0.29 s to 2x at 70:00.
It gets shorter outward because the disc turns more slowly there and has less speed to gain or lose (explanation).
Noticed by: every read after a Setmode that changes speed (finding 35).
Sure: 7 units, 61 logs.
Evidence: cd-spindown (1001 ×4, 5501 #2 ×8, 7501 ×8, 7501 #2 ×6, 7502 ×4, 9001 ×4, 101 ×6); cd-spindown2 (5501 #2 ×9, 7501 ×4, 7501 #2 ×6, 101 ×2); the disc is held at the place, not reading.

### 63. A CD-R at double speed: some drives cannot

**The same double-speed CD-R, read at ten places: 20 sectors at 1x, then 3 s at 2x, which gives about 440 sectors when all goes well. The first tries of a run are six short reads of 5 sectors at 2x.** Counted from the table each run prints at its end:

| Console | 1x: places with all 20 sectors | 2x: places with 340 sectors or more | 2x: fewest and most sectors at a place | first tries at 2x with all 5 sectors |
|---|---|---|---|---|
| 5501 | 10 of 10 | 0 of 10 | 1 - 213 | 3 of 6 |
| 7001 | 1 of 3 | 0 of 3 | 0 - 3 | 0 of 6 |
| 7501 | 10 of 10 | 8 of 10 | 1 - 441 | 4 of 6 |
| 7502 | 16 of 20 | 16 of 20 | 2 - 443 | 12 of 12 |
| 9001 | 8 of 10 | - | - | 0 of 6 |

- The 9001 got no sector at 2x in its six first tries, so the test did not go on at 2x. In two of the six it gave INT5 with error 10h, in four nothing came, and the Pause after those was refused with 80h. At 1x it read 12 and 2 sectors at the two outermost places.
- The 5501 found its sectors at 2x but nowhere kept reading for the 3 s.
- The 7001 stopped the test early: at two places in a row it read nothing at either speed.
- The 7502 stopped after 11 sectors at 20:00 and after 2 at 30:00, at both speeds and in both runs. That looks like the disc, not the speed.

It is one unit a model and one brand of disc, so this is about these lasers, not about the models.
Corrected 2026-12-25: the table counted a read as good when its first interrupt was a sector. That hid the reads that stopped after a few sectors, and the text said that the 7502 read everything.
Corrected 2026-12-25, after the second random check: the evidence line counted the three left-out logs too.
Noticed by: people who test homebrew on CD-Rs. A game that hangs at 2x on one console may be the disc.
Sure: 5 units, 6 logs.
Evidence: cd-2x-burned (5501 ×1, 7001 ×1, 7501 ×1, 7502 ×2, 9001 ×1).
Left out: cd-2x-burned 1001 ×1, 7001 ×1, 7502 ×2 (the test's own disc check failed: not the double-speed disc, or the drive refused it).

### 30. Spin-up time differs by model, from 1.2 s to 2.2 s

**MotorOn from a stopped disc to its INT2. The 1001 and 5000 are fastest, all later models take about two seconds. Two units of the 5501 and two of the 7501 are alike.** Everything starts with the head at the start of the disc. Stop is from an idle disc, Init from a stopped one. The first column is a mean of all spin-ups; the Stop and Init columns are medians of a few values each.

| Console | Spin-up, mean ± sd, s | range, s | Stop from 1x, s | Stop from 2x, s | Init after a 1x stop, s | Init after a 2x stop, s |
|---|---|---|---|---|---|---|
| 1001 | 1.24 ± 0.062 | 1.12 - 1.45 | 0.44 | 0.82 | 1.22 | 2.25 |
| 5000 | 1.55 ± 0.084 | 1.46 - 1.82 | 0.44 | 0.82 | 1.59 | 2.71 |
| 5501 | 2.23 ± 0.121 | 2.01 - 2.60 | 0.43 | 0.78 | 2.18 | 2.15 |
| 5501 #2 | 2.20 ± 0.109 | 1.99 - 2.39 | 0.42 | 0.78 | 2.03 | 2.16 |
| 7001 | 2.03 ± 0.093 | 1.84 - 2.24 | 0.39 | 0.74 | 1.92 | 2.00 |
| 7501 | 2.07 ± 0.165 | 1.68 - 2.39 | 0.49 | 0.94 | 2.11 | 2.12 |
| 7501 #2 | 2.01 ± 0.104 | 1.80 - 2.23 | 0.37 | 0.68 | 1.99 | 2.05 |
| 7502 | 2.05 ± 0.118 | 1.83 - 2.27 | 0.37 | 0.71 | 1.92 | 1.93 |
| 9001 | 2.01 ± 0.111 | 1.66 - 2.27 | 0.39 | 0.72 | 1.96 | 1.98 |
| 9001 #2 | - | - | 0.37 | 0.68 | 1.94 | 2.02 |
| 101 | 1.97 ± 0.147 | 1.79 - 2.88 | 0.42 | 0.78 | 1.96 | 1.92 |

Extended 2026-12-25: more units and runs. The old remark that later runs average a little above the first is dropped: it did not hold on enough units.
psx-spx: gives Stop as 13,863,626 cycles at 1x and 25,845,878 at 2x: 0.41 and 0.76 s. That fits.
Noticed by: a game that stops the motor, and the wait after every disc change.
Sure: 11 units, 85 logs.
Evidence: cd-spinup-trend (1001 ×3, 5000 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×3, 9001 ×5, 101 ×2); cd-init (1001 ×4, 5000 ×6, 5501 ×6, 5501 #2 ×2, 7001 ×4, 7501 ×8, 7501 #2 ×4, 7502 ×4, 9001 ×6, 9001 #2 ×2, 101 ×1); 24 spin-ups a run.

### 31. After a Stop made at double speed, the 1001 and 5000 take 1.7 to 1.8 times as long to spin up again

**Init after a stop made at 2x: 2.25 s (1001) and 2.71 s (5000), against 1.22 and 1.59 s after a stop made at 1x. On the other units the two are within 0.13 s of each other (finding 30's table).** The mode is still A0h when that Init is written, so the test cannot tell the speed at the Stop from the speed set at the start.
Noticed by: a game that stops a disc running at 2x and starts it again.
Sure: two units, 10 logs, against 9 units that do not do it.
Evidence: cd-init (1001 ×4, 5000 ×6, 5501 ×6, 5501 #2 ×2, 7001 ×4, 7501 ×8, 7501 #2 ×4, 7502 ×4, 9001 ×6, 9001 #2 ×2, 101 ×1).

### 32. Spin-up times fall in clusters one disc turn apart

**On every unit the spin-up times crowd around values one turn apart (4.28M cycles at the start of the disc).** Each time is a MotorOn at 1x after a Stop and 2 s of rest. Each unit has its own grid. Share of its spin-ups that lie within a quarter of a turn of it, where chance gives about half, and how strongly the times share one grid (0 none, 1 perfect; chance about 0.1):

| Console | spin-ups | median, M cycles | within a quarter turn, % | strength |
|---|---|---|---|---|
| 1001 | 72 | 42.0 | 79 | 0.42 |
| 5000 | 72 | 51.0 | 93 | 0.65 |
| 5501 | 72 | 73.9 | 76 | 0.43 |
| 5501 #2 | 72 | 72.5 | 85 | 0.58 |
| 7001 | 72 | 67.9 | 83 | 0.54 |
| 7501 | 168 | 71.0 | 76 | 0.38 |
| 7501 #2 | 144 | 66.5 | 90 | 0.64 |
| 7502 | 72 | 69.0 | 90 | 0.67 |
| 9001 | 120 | 68.0 | 88 | 0.66 |
| 101 | 48 | 65.7 | 73 | 0.37 |

On the 9001, 29 of 120 lie within 63.0M to 64.5M (median 63.71M), 45 within 67.0M to 69.5M (67.96M) and 23 within 71.5M to 73.0M (72.07M). The clusters are weakest on the 101 and the first 7501.
Explanation: a base time plus a whole number of turns.
Extended 2026-12-25: all units.
Noticed by: nothing known. A model needs it to get the spread right.
Sure: 10 units, 38 logs.
Evidence: cd-spinup-trend (1001 ×3, 5000 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×3, 7501 ×7, 7501 #2 ×6, 7502 ×3, 9001 ×5, 101 ×2).

### 33. An Init sent right after another Init takes about 124 ms, right after a read or a seek longer, and after a Stop the spin-up time

| Console | straight after another Init, ms: median (range) | after reading 8 sectors, ms: median (range) | Init's INT3, mean, cycles |
|---|---|---|---|
| 1001 | 124 (110 - 151) | 151 (150 - 164) | 76,067 |
| 5000 | 124 (123 - 125) | 135 (135 - 136) | 77,174 |
| 5501 | 124 (110 - 151) | 164 (151 - 164) | 73,676 |
| 5501 #2 | 124 (109 - 139) | 164 (151 - 165) | 76,963 |
| 7001 | 124 (110 - 151) | 164 (163 - 178) | 73,162 |
| 7501 | 124 (111 - 125) | 151 (150 - 164) | 70,560 |
| 7501 #2 | 124 (123 - 125) | 151 (151 - 164) | 70,361 |
| 7502 | 124 (110 - 151) | 151 (151 - 165) | 72,774 |
| 9001 | 124 (110 - 125) | 151 (151 - 165) | 71,326 |
| 9001 #2 | 124 (124 - 125) | 151 (151 - 165) | 68,746 |
| 101 | 124 (111 - 137) | 151 (151) | 72,882 |

**Straight after another Init the median is 124 ms on every unit, about one turn of the disc, and single ones lie a sector time (13 ms) or two away. After a short read near the start 135 to 164 ms.** The table counts from the INT3 to the INT2. Each of these Inits was written at once after the interrupt before it. After 1 s of rest most units are much faster: a median of 7 - 8 ms on 8 of 11 units (finding 34).
From farther out the head has to come back first. An Init written at once after the INT2 of a SeekL to the place, disc turning, from its write to its INT2, s, median (fastest - slowest):

| Head at | Init |
|---|---|
| 00:02 | 0.11 (0.05 - 0.12) |
| 10:00 | 0.46 (0.41 - 0.96) |
| 20:00 | 0.63 (0.50 - 0.92) |
| 30:00 | 0.78 (0.64 - 1.33) |
| 40:00 | 0.87 (0.72 - 1.80) |
| 50:00 | 1.02 (0.76 - 1.72) |

From a stopped disc the place does not matter: 2.05 s (median, 1.12 - 2.49).
Corrected 2026-12-25: the text called these Inits "idle". The second table is new.
psx-spx: gives Init's first response as 81,102 cycles on average and 63,520 at fastest.
Noticed by: the length of a boot. Famitsu Wave's discs send an Init after a Pause at 09:02:55 at 2x; that Init took 0.69 s (median of 420), a second one 0.2 s after it 38 ms.
Sure: 11 units, 163 logs.
Evidence: cd-init (1001 ×4, 5000 ×6, 5501 ×6, 5501 #2 ×2, 7001 ×4, 7501 ×8, 7501 #2 ×4, 7502 ×4, 9001 ×6, 9001 #2 ×2, 101 ×1); cd-init-far (1001 ×3, 5000 ×2, 5501 ×3, 5501 #2 ×3, 7001 ×5, 7501 ×7, 7501 #2 ×6, 7502 ×7, 9001 ×7, 101 ×2); cd-init-after (1001 ×7, 5000 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2).

### 34. An Init's INT2 comes about a whole number of turns after the last Init's INT2; after one second idle that is either 5 - 9 ms or 107 - 161 ms

**On a disc that turns at the start, count from the INT2 of the Init before. The next Init's INT2 comes at the next whole turn after its INT3 (one turn is 126 ms there), or about one turn after that.** One turn after another Init (finding 33). After 1 s idle the INT3 comes at 7.93 to 7.95 turns. 217 of 282 INT2s then came at 7.98 to 8.00 turns, after a few ms. The other 65 came at 8.8 to 9.2.
Explanation of the second case: the drive misses the first chance by a little. Most runs keep to one of the two. A run sends six, each after 1 s idle. Runs by how many of the six were fast (under 1M cycles):

| Console | all six | some | none | fast, ms | slow, ms |
|---|---|---|---|---|---|
| 1001 | 2 | 2 | 0 | 6.8 - 8.3 | 121 - 148 |
| 5000 | 6 | - | 0 | 5.1 - 7.6 | - |
| 5501 | 0 | 3 | 3 | 6.4 - 8.6 | 107 - 161 |
| 5501 #2 | 0 | - | 2 | - | 108 - 148 |
| 7001 | 0 | 1 | 3 | 7.8 - 8.5 | 107 - 161 |
| 7501 | 8 | - | 0 | 6.7 - 8.6 | - |
| 7501 #2 | 3 | 1 | 0 | 6.4 - 8.4 | 134 |
| 7502 | 4 | - | 0 | 6.7 - 8.5 | - |
| 9001 | 6 | - | 0 | 6.4 - 8.4 | - |
| 9001 #2 | 2 | - | 0 | 7.6 - 8.8 | - |
| 101 | 0 | 1 | 0 | 7.0 - 8.2 | 135 |

On the 1001, the first 5501 and the 7001 it changes between runs and inside a run. So there it is a state of the drive. The other units were fast nearly every time and the second 5501 never, but in few runs each, which does not prove a trait of theirs.
cd-init-getid shows the turns between, on the 7001. It sends Init, waits 10 ms, sends Setmode, in half of the rows also GetID and GetTN, and waits 0 to 750 ms before the next Init. INT2 at, in turns after the INT2 before (the answers of the commands between, about 1 to 4 ms, are not printed and not counted):

| Idle | the Init's INT3 | its INT2 | INT2 - INT3, median, ms, with GetID / GetTN |
|---|---|---|---|
| 0 ms | 0.10 | 0.92 to 0.99 | 105 |
| 100 ms | 0.89 | 0.92 to 1.00 | 6 |
| 300 ms | 2.47 | 2.92 to 3.00 | 58 |
| 500 ms | 4.06 | 4.92 to 5.00 | 108 |
| 580 ms | 4.69 | 4.92 to 4.99 | 31 |
| 750 ms | 6.04 | 6.92 to 6.99 | 109 |

So all 144 of 144 came at the next whole turn.
Explanation: Init ends at a fixed place of the disc, and the drive waits for it to come round.
Corrected 2026-12-25: more units and the shares by run. The old text gave the shares as a trait of each unit.
Corrected 2026-12-25, after a fresh reading: the times were counted from the last command, which gave a grid of two turns. Counted from the INT2 of the last Init they lie on whole turns.
Noticed by: nugget's `cdlInit` test (version `2cc446f6`). It wants 50 to 150 ms from the INT3 to the INT2, so a fast Init fails it.
Sure: 11 units, 49 logs.
Evidence: cd-init (1001 ×4, 5000 ×6, 5501 ×6, 5501 #2 ×2, 7001 ×4, 7501 ×8, 7501 #2 ×4, 7502 ×4, 9001 ×6, 9001 #2 ×2, 101 ×1); cd-init-getid (7001 ×2).

## The lid

### 36. Lid open and shut: the motor stops within half a second, and the drive answers again 6.4 to 6.6 s after the lid shuts

**Opening: the next GetlocP gives INT5, 13h 80h, at once, and 11h 80h (motor off) from 0.47 to 0.50 s on. Shutting: 11h 80h until 1.64 to 1.65 s, then 13h 80h until GetlocP answers INT3 at 6.37 to 6.58 s.** ReadN gives error 40h instead of 80h once the lid is shut and is answered with INT3 again from 6.43 to 6.55 s. Opening the lid under a turning disc also raises an INT5 nobody asked for, stat 16h (seen at 5 of the 6 openings).
The test does not wait for a sector after that INT3.
The first GetlocP answer is a place in track 1, index 1, in 3 of 3 runs. From 14 to 15 ms later come places in the lead-in (track 00) with table of contents entries (01h, A0h to A2h) in the index byte, the last of them 245 to 256 ms after the first answer.
Corrected 2026-12-25, after a fresh reading: the first GetlocP answer was said to be in the lead-in already.
Noticed by: disc-swap code, and boot loaders that ask for a swap.
Sure: one unit (SCPH-7501), 3 logs. The next finding has the shut on four units.
Evidence: cd-lid (7501 ×3).

### 37. After the lid shuts the first position comes at 6.1 to 7.8 s, and a byte of the drive's RAM shows a stage before it

**In the drive's RAM, read with Test 19h,60h, bit 3 of byte 49h goes up about 2.2 s after the shut and comes down at 4.4 to 5.9 s. GetlocP answers with a position 1.56 to 1.85 s after that on an American console with its own disc, and 9.3 - 9.5 s after it on the 7502 with an American one.** Seconds after the shut:

| Console | Test | Bit goes up | Bit comes down | First position answer | From bit down to position |
|---|---|---|---|---|---|
| 7501 | cd-lid-sweep | 2.22 - 2.24 | 5.28 - 5.32 | 7.03 - 7.13 | 1.71 - 1.81 |
| 7501 | cd-lid-sweep2 | 2.26 - 2.28 | 5.90 - 5.92 | 7.63 - 7.75 | 1.71 - 1.85 |
| 7501 | cd-lid-sweep3 | 2.26 - 2.28 | 5.66 - 5.90 | 7.31 - 7.70 | 1.61 - 1.80 |
| 7001 | cd-lid-sweep3 | 2.18 | 4.82 - 4.84 | 6.46 - 6.59 | 1.62 - 1.77 |
| 7001 | cd-lid-sweep4 | 2.14 - 2.36 | 4.38 - 4.50 | 6.10 - 6.33 | 1.64 - 1.83 |
| 9001 | cd-lid-sweep3 | 2.12 | 5.06 - 5.24 | 6.72 - 7.07 | 1.56 - 1.82 |
| 7502 | cd-lid-sweep3 | 2.16 | 4.94 - 5.88 | 14.28 - 15.37 | 9.34 - 9.51 |

What the bit stands for cannot be seen from outside. The old text gave it a meaning that was not measured. That is withdrawn.
The same 7501 is ready later here than with the plain GetlocP poll of finding 36. Explanation: the polling slows the drive.
Corrected 2026-12-25: the meaning of the bit is taken out; the times of the table stand. The time from the bit to the position was given as 1.5 to 2.5 s, typed by hand. It is now taken from the logs.
Noticed by: nothing beyond the wait of finding 36.
Sure: 4 units, 21 logs, one lid cycle a log.
Evidence: cd-lid-sweep (7501 ×3); cd-lid-sweep2 (7501 ×3); cd-lid-sweep3 (7001 ×3, 7501 ×3, 7502 ×3, 9001 ×3); cd-lid-sweep4 (7001 ×3).

### 38. A European console with an American disc took 14 to 15 s to answer after the lid shut

**The 7502's first position came 14.28 - 15.37 s after the shut. In the same test the American consoles took 6.46 - 7.70 s.** The RAM bit of finding 37 came down 4.94 - 5.88 s after the shut on the 7502 and 4.82 - 5.90 s on the others, so the extra time lies after that stage.
Extended 2026-12-25: the cause was open. The same console needs about 6 s more for nearly every reading of the table of contents of a foreign disc (finding 53), which is most of the difference. Whether it is all of it was not measured.
Noticed by: a PAL user who changes to a foreign disc.
Sure: one unit (the 7502) for the slow case; 4 units, 12 logs in all.
Evidence: cd-lid-sweep3 (7001 ×3, 7501 ×3, 7502 ×3, 9001 ×3).

## Table of contents, region, licence strings

### 27. ReadTOC takes 0.6 s from the start of the disc and up to 9.0 s from 90% of the way out, with a foreign disc more than 10 s

**The time grows with the distance to the lead-in. The first quarter of the disc costs 1.3 to 2.7 s by unit, each quarter after that 1.0 to 1.5 s.** INT2 after INT3, mean (fastest - slowest), s, at 1x; the last column was sent at 2x:

| Console | LBA 0 | 65,231 (25%) | 130,462 (50%) | 234,832 (90%) | again, straight after another ReadTOC (head at about 00:01:73) |
|---|---|---|---|---|---|
| 1001 | 0.81 (0.61 - 1.08) | 2.53 (2.28 - 2.93) | 3.79 (3.39 - 4.11) | 5.30 (4.99 - 5.63) | 0.80 (0.62 - 1.00) |
| 5000 | 1.07 (0.60 - 1.46) | - | - | - | 1.00 (0.64 - 1.25) |
| 5501 | 0.80 (0.60 - 1.35) | 3.51 (2.38 - 5.72) | 4.88 (3.98 - 7.25) | 6.83 (5.95 - 8.08) | 0.74 (0.62 - 1.00) |
| 5501 #2 | 0.69 (0.58 - 0.74) | 2.30 (2.09 - 2.59) | 3.40 (3.18 - 3.65) | 5.05 (4.90 - 5.16) | 0.84 (0.75 - 1.01) |
| 7001 | 0.74 (0.57 - 1.00) | 2.85 (2.34 - 4.00) | 4.33 (3.67 - 5.61) | 6.68 (5.36 - 9.04) | 0.71 (0.60 - 0.85) |
| 7501 | 0.88 (0.60 - 1.35) | 2.17 (1.89 - 2.55) | 3.37 (3.02 - 3.96) | 4.75 (4.38 - 5.61) | 0.88 (0.64 - 1.14) |
| 7501 #2 | 0.81 (0.60 - 1.20) | 2.74 (2.36 - 3.08) | 4.28 (3.80 - 4.65) | 6.31 (5.76 - 7.33) | 0.75 (0.61 - 1.01) |
| 7502 | 5.54 (1.38 - 7.00) | 8.65 (8.49 - 8.90) | 9.74 (9.64 - 9.87) | - | 6.93 (6.88 - 6.97) |
| 9001 | 0.83 (0.60 - 1.09) | 2.47 (2.19 - 2.97) | 3.74 (3.23 - 4.44) | 5.27 (4.95 - 5.78) | 0.87 (0.62 - 1.25) |
| 9001 #2 | 0.89 (0.61 - 1.07) | 2.58 (2.36 - 2.87) | 3.69 (3.28 - 4.19) | 5.39 (4.86 - 5.89) | 0.95 (0.76 - 1.24) |
| 101 | 0.85 (0.74 - 0.98) | 2.42 (2.30 - 2.60) | 3.54 (3.20 - 3.98) | 5.34 (5.15 - 5.62) | 0.82 (0.75 - 0.89) |

The 7502's dash at 90% is not a gap in the test. 12 of its 32 ReadTOCs, all with the American disc, had given no INT2 when the test stopped waiting after 10 s: all four from 90% at 1x, three of the four rows sent there at 2x, and five from places between 63 and 88% of the way out. After 11 of the 12 GetlocP still gave the place where the ReadTOC had been sent.
The 5000's disc has its own middle places, so only the first and last columns hold for it.
GetlocP reads 00:01:72 to 00:01:74 afterwards, now and then 00:02:00.
Corrected 2026-12-25: the 7502 row is new, and it does not fit the others: about 6 s more, even straight after another ReadTOC, with one exception (1.38 s). That goes with the foreign disc (finding 53). Its mean at LBA 0 mixes the two.
psx-spx: says "about 1 second", which holds only near the start.
Corrected 2026-12-25, after the random check: the far end is 90% of the disc's data, not the outer edge.
Corrected 2026-12-25, after a fresh reading: the 7502's ReadTOCs without an answer were not named, and the cost of a quarter of the disc was one mean for all four.
Noticed by: the BIOS and any program that sends ReadTOC after a disc change.
Sure: 11 units, 77 logs.
Evidence: cd-readtoc (1001 ×7, 5000 ×7, 5501 ×13, 5501 #2 ×3, 7001 ×7, 7501 ×16, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2).
Left out: the other rows sent at 2x; the single rows from five more places; the 5000's rows from its own middle places.

### 53. A foreign disc costs the PAL console about 6 s nearly each time the table of contents is read, and GetID then refuses it

**The 7502 with an American disc: ReadTOC takes 6.93 s with the head already at 00:01:73, where the other units take 0.71 to 1.00 s. GetID answers INT3, then INT5 with 0Ah 80h 20h 00h and the letters SCE. On the American consoles the same disc gives INT2 with 02h 00h 20h 00h and SCEA.** (2 of 2 GetIDs on the 7502, 8 of 8 on four other units.) After psx-spx's unlock commands it reads the disc normally.
Of its 32 ReadTOCs from all places 12, all from LBA 163,078 or farther out, gave no INT2 within the 10 s the test waits (finding 27). Of the 20 that it did answer, 1 took 1.38 s, as an American disc's does elsewhere, and the rest 6.88 - 9.91 s. What was different that time is not known.
The BIOS sends ReadTOC at boot. In a test that repeats its commands that takes this console 7.43 s from a 2x read, against 1.59 s or less elsewhere (medians; single ones took up to 7.47 s, on the first 5501).
Explanation: the drive looks for its own region's string and gives up only after a time. It counts the foreign strings but none matches (finding 41).
psx-spx: gives 0Ah 80h for an unlicensed or foreign disc.
Noticed by: how long a PAL console with a foreign disc needs to show anything.
Sure: one unit (the 7502) for the slow case; 11 units, 145 logs in all.
Evidence: cd-readtoc (1001 ×7, 5000 ×7, 5501 ×13, 5501 #2 ×3, 7001 ×7, 7501 ×16, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); cd-getid1 (1001 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1); cd-boot-steps (1001 ×7, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×8, 7501 ×10, 7501 #2 ×7, 7502 ×2, 9001 ×7, 9001 #2 ×3, 101 ×2).
Left out: cd-getid1 5501 #2 ×1, 101 ×1 (no disc in).

### 39. The licence strings match only with the head near the start of the disc, and how near depends on the disc

**Test 19h,04h starts counting SCEx strings. 2 s later Test 19h,05h returns the total and how many matched. With the head sent to 00:02:00, an American drive finds matching strings on some discs and never on others. With the head at 00:03:00 or beyond nothing matches on any disc, once the head has arrived.** Runs with a match, American discs on American consoles:

| Disc | Subchannel lead (finding 45) | 00:00:10 | 00:02:00 | 00:03:00 |
|---|---|---|---|---|
| The X-Files | short | 61 of 62 | 62 of 62 | 0 of 62 |
| NFL GameDay 2001 | short | 2 of 6 | 6 of 6 | 0 of 6 |
| a motocross game (lead-out 69:06) | short | 4 of 4 | 4 of 4 | 0 of 4 |
| Doom (USA) | long | 0 of 13 | 0 of 13 | 0 of 13 |
| Final Fantasy VII (USA) Disc 1 | long | 0 of 3 | 0 of 3 | 0 of 3 |
| Ridge Racer (USA) | long | 0 of 3 | 0 of 3 | 0 of 3 |

The 5000 with its own Japanese disc (Final Fantasy VII Disc 3, long lead) matched at 00:02:00 in 0 of 7 runs. But the counters its boot leaves held matches in 7 of 7 runs of cd-cmds (Test 19h,05h before anything else). So drive and disc do match, only not with the head at 00:02:00.
On The X-Files the last place that matched was 00:02:45 on a 9001 (in 6 of 6 runs; at 00:02:46 0) and 00:02:56 on a 1001 (6 of 6; at 00:02:57 0). The idle head circles less than ten sectors below its target there (finding 47), so on this disc the strings can be read some turns into the data area.
At 40:00:00 6 of 79 runs of cd-scex had a match, all on the first 9001. Explanation: the count began while the head was still on its way out.
One run with a long-lead disc did match, far out: Ridge Racer on the 1001, in the row for 20:00:00, total 5, matched 4. Its Test 19h,04h had answered stat 00h, motor off, so the head was probably not at 20:00:00.
That the long-lead discs do not match at 00:02:00 is what these six discs show, not a rule.
Corrected 2026-12-25: the old text had one American disc and gave the position as a trait of the consoles.
psx-spx: says the strings are "only in the Lead-In area". On three of the discs they are still read a little past it.
Noticed by: protection checks that expect no match in the middle of a disc: a match there means a modchip. NFL GameDay 2001 plays at 22:14:00 and checks.
Sure: 10 units, 117 logs.
Evidence: cd-scex (1001 ×11, 5000 ×7, 5501 ×12, 5501 #2 ×3, 7001 ×7, 7501 ×17, 7501 #2 ×7, 9001 ×10, 9001 #2 ×3, 101 ×2); cd-scex-short (1001 ×9, 7001 ×3, 9001 ×4, 101 ×3); cd-scex-edge1w (1001 ×6, 9001 ×6); cd-cmds (5000 ×7).
Left out: cd-scex 7502 ×2 (a European drive with an American disc, finding 41); cd-scex-short 7502 ×9 (the same); cd-scex-short 9001 ×1 (the lid was open); cd-cmds 1001 ×7, 5501 ×13, 5501 #2 ×3, 7001 ×7, 7501 ×16, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2 (only the 5000's boot counters are needed here); the third 5501 ×1 (its drive is dead).

### 40. Test 19h,04h / 05h behave two ways, by drive family

- **C3 (7501, 7502, 9001, 101): counting stops by itself.** With the head at 00:02:00 on a disc whose strings can be read there, the total was 0 - 1 after 0.5 s and 3 - 4 after 8 s. The 7502, with a foreign disc, counted 3 after 8 s. Sectors follow Test 05's INT3.
- **C1 and C2 (1001, 5000, 5501, 7001): counting goes on and a data read starts by itself.** After 8 s the total was 4 - 45 and the matches 1 - 4 (the 5000's disc has none there, finding 39). INT1s (stat 22h) arrive before Test 05's INT3: 37 of 37 runs, against 0 of 40 on C3.
Noticed by: a protection check that takes the first interrupt after Test 05 for its answer. On C1 and C2 that can be a sector.
Sure: 11 units, 158 logs.
Evidence: cd-scex (1001 ×11, 5000 ×7, 5501 ×12, 5501 #2 ×3, 7001 ×7, 7501 ×17, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2); cd-cmds (1001 ×7, 5000 ×7, 5501 ×13, 5501 #2 ×3, 7001 ×7, 7501 ×16, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2).
Left out: the third 5501 ×1 (its drive is dead).

### 41. A European drive counts the strings of an American disc but matches none

**Head at 00:02:00, 2 s between Test 19h,04h and 05h. The 7502 with The X-Files at 00:02:00: total 3, matched 0. With NFL GameDay 2001 at the same place: total 2, matched 0 in 6 runs.** The total grows with the wait: 1 after 0.5 s and 3 from 1 to 8 s on The X-Files, 2 after 2 s and 3 after 4 and 8 s on NFL GameDay 2001. The matches stay 0. With Final Fantasy VII (USA) Disc 1 it counted 0, but there an American drive matches none either (finding 39).
Corrected 2026-12-25: the 5000 is taken out. It read a disc of its own region, and that it matched none at 00:02:00 goes with the disc (finding 39).
Noticed by: modchip and region tests.
Sure: one unit (SCPH-7502), 11 logs, three discs.
Evidence: cd-scex (7502 ×2); cd-scex-short (7502 ×9).
Left out: cd-scex 1001 ×11, 5000 ×7, 5501 ×12, 5501 #2 ×3, 7001 ×7, 7501 ×17, 7501 #2 ×7, 9001 ×10, 9001 #2 ×3, 101 ×2 (discs of the drive's own region, finding 39); cd-scex-short 1001 ×9, 7001 ×3, 9001 ×5, 101 ×3 (the same (and one 9001 run had the lid open)); the third 5501 ×1 (its drive is dead).

### 71. Asked in the middle of a disc, the counters match no licence string

**NFL GameDay 2001 plays its data area at 22:14:00 as muted audio, sends Test 19h,04h, waits 200 frames and sends Test 19h,05h. The number of matched strings was 0 in 24 of 24 tries on six consoles.** The total is another matter: 00h in all tries on the 7501, 7502 and 9001 (12 of 12), above zero in most on the 1001, 5501 and 7001 (zero in 1 of 12). Inside the disc's audio track the matches were 0 too (12 of 12).
What the Play does goes by drive family. On the 1001, 5501 and 7001 it goes on: 162 of the 168 Getstats sent in the 200 frames read 82h, and GetlocP moves. On the 7501, 7502 and 9001 the Test 19h,04h, written 57,000 cycles after the Play, holds it: 0 of 168 read 82h (the others 02h), and GetlocP stays at one place, 22:13:74. In the audio track it is the same: 162 of 168 and 0 of 168. Without the 19h,04h the Play goes on there too (162 of 168). A total of 0 does not mean that the drive had stopped: the 1001 gave 2 of 2 zero totals in the audio track while it played.
Corrected 2026-12-25, after a fresh reading: the page said that the Play goes on through all of it, and `cd.json` that the 7001 had another disc in. All six had NFL GameDay 2001.
Noticed by: this game and others with the same check. An emulator that answers with a match, or that counts a match at any position, looks like a modchip.
Sure: 6 units, 12 logs, all on NFL GameDay 2001.
Evidence: cd-gameday (1001 ×2, 5501 ×2, 7001 ×2, 7501 ×2, 7502 ×2, 9001 ×2).

### 55. A lone 56h locks the drive again

**On an unlocked drive a music disc's ReadN tries for some seconds and gives 06h 04h. After a single command 56h, ReadN gives INT5 03h 40h at once (6 of 6 runs), and stays so until the unlock is sent again.** (The 56h itself answers INT5 03h 40h.) As the test found the drive, unlocked, the ReadN failed after 8.54 to 8.60 s. Unlocked again after the 56h, it took 10.24 to 10.31 s.
The drive was found unlocked at the start of all 6 runs, one of them after a console RESET: a RESET does not lock it.
Noticed by: a loader that sends the unlock commands and stops halfway, or sends 56h alone.
Sure: one unit (SCPH-5501 #2), 6 logs.
Evidence: cd-lockstate (5501 #2 ×6).
Left out: cd-lockstate 7501 #2 ×6 (a data disc was in).

## Audio, XA, Play

### 54. A music disc: GetID says 0Ah 90h, data commands fail after 8.6 s with 06h 04h, and the motor stays on

**With a pressed music CD (13 tracks):**
- GetID: INT3 02h, then INT5 0Ah 90h and six zeros (28 of 28).
- ReadN with Setmode bit 0 clear, and SeekL: INT3, then INT5 06h 04h after 8.57 - 8.60 s and 8.53 - 8.58 s. Getstat then reads 02h: the motor is still on. The ReadN's INT5 is from 3 of the 7 logs. In the other four the test stopped waiting sooner.
- SeekP to 20:00:00, where the SeekL failed, works, but takes 2.89 - 3.13 s.
- GetlocL while playing: INT5 83h 80h (7 of 7). GetlocP works.
psx-spx: gives the same GetID answer and the same GetlocL error.
Noticed by: CD players and games that ask for a music disc.
Sure: one unit (SCPH-5501 #2), 7 logs.
Evidence: cd-audiodisc (5501 #2 ×7).
Left out: cd-audiodisc 7501 #2 ×6 (a data disc was in).

### 57. A Play's seek bit shows after about 2, 9 or 300 ms, and sending the Play again does not move it

**After Setmode, Setloc and Play from a paused 2x read, Getstat shows stat bit 6 (seek) after about 2 ms or about 9 ms from the Play's write, and sometimes only after 267 to 352 ms. After a 1x read the usual value is 20 to 31 ms on the newer consoles.** Median (fastest - slowest), ms, from cd-playagain2; the Play itself is at 1x (Setmode 05h):

| Console | paused after a 2x read | paused after a 1x read |
|---|---|---|
| 1001 | 2.2 (1.9 - 5.0) | 2.4 (1.9 - 9.0) |
| 5501 #2 | 9.6 (1.8 - 328.6) | 29.9 (1.8 - 505.7) |
| 7501 | 9.3 (9.2 - 351.8) | 29.9 (15.9 - 31.2) |
| 7501 #2 | 9.3 (9.2 - 274.0) | 29.9 (15.9 - 31.2) |
| 7502 | 3.4 (1.9 - 335.6) | 20.8 (19.1 - 30.1) |
| 101 | 9.3 (1.9 - 299.3) | 29.8 (16.2 - 31.1) |

The 9 ms is a late answer, not a bit that appears in answers that come all the while. cd-playagain sends Play again as soon as an INT3 without the bit comes more than 146,000 cycles (4.3 ms) after the last Play. In 41 tries the bit came later than that (9.3 ms in the median) and still only one Play was sent. So between 4.3 ms and that moment no command was answered at all, and the first answer had the bit.
K-1 Grand Prix sends Setmode, Setloc and Play again after every 146,000 cycles in which it sees neither the seek nor the play bit. In 13 tries it sent 38 to 90 Plays. In 12 of them the bit came 278 - 346 ms after the first Play, inside the range of a single one (up to 352 ms), whether the repeats went to the same place or another. So a repeat does not start the wait again. In the other one the bit did not come in 0.74 s. That happens with a single Play too (1 of 129 in one test, 2 of 360 in the other). The play bit (80h) showed within the 0.74 s that the test watches in 27 of the 48 tries that repeat the Play to the same place, 0.69 s after the last Play (median of those).
Corrected 2026-12-25, after the random check: the time of the play bit is only from the tries in which it came while the test watched.
Corrected 2026-12-25, after a fresh reading: that the 9 ms is the time of the first answer is new.
Noticed by: K-1 Grand Prix (USA). Its loading screen repeats Play until it sees one of the two bits.
Sure: 6 units, 54 logs.
Evidence: cd-playagain (1001 ×4, 5501 #2 ×4, 7501 ×4, 7501 #2 ×6, 7502 ×4, 101 ×2); cd-playagain2 (1001 ×4, 5501 #2 ×10, 7501 ×4, 7501 #2 ×6, 7502 ×4, 101 ×2).

### 61. The XA filter bit alone keeps real-time audio from the host, and an XA sector is heard before the next INT1

**LBA 1,000 to 1,039 of a test disc hold audio (real-time) and data sectors in turn, filter 1,0. With Setmode 00h every sector gives an INT1. With 08h (filter) and with 48h (filter and XA) the first INT1 is LBA 1,001, and only the data sectors come.** So the filter bit alone, without the XA bit, already holds real-time audio back, even audio the filter selects.
psx-spx: has the same rule in its description of how a sector is delivered.
The sound starts early. At 1x the first sample reaches the SPU's capture ring about 100,000 cycles before the INT1 of the sector after it (97,331 - 104,053 in 7 rows of cd-adpbusy), about 0.8 sector after its own sector ended. That is worked out, not timed: ADPBUSY (1F801800h bit 2) rises 107,627 - 114,358 cycles before that INT1, stays up for as long as the sector plays (SPU finding 39), and falls 10,291 - 10,987 cycles before the last sample. So the first sample must follow the rise by as much.
cd-xa prints a smaller figure, 90,667 (median of 83; range 83,935 - 115,802), and sees the sound late. It notes the time of each half of the capture ring only after it has read that half out by DMA: 8 blocks of 16 words at about 1,153 cycles each (SPU finding 69), about 10,000 cycles with the code around it. With that added the middle values of the two tests agree. cd-xa, with many more rows, has the wider spread.
The drive's volume matrix scales it: a peak of 27,152 at 80h is 13,575 at 40h, and in the runs whose peak was lower, 23,199 - 23,204 is 11,599 - 11,601. See the SPU findings 38 to 40 for the sample-rate conversion, ADPBUSY and overlapping sectors.
Corrected 2026-12-25, after the chapters were read side by side: cd-xa's own figure stood here as the start of the sound. It is about 10,000 cycles too small.
Noticed by: games with speech between data sectors. If the filter alone does not hold the audio back, they get sectors they do not expect.
Sure: 6 units, 20 logs, a CD-R for all. The 1001, one run of the 7501 and one of the 9001 could not read parts of it; the sectors of the filter rows are from 11 logs (08h) and 12 (48h).
Evidence: cd-xa (1001 ×1, 5501 ×2, 7001 ×2, 7501 ×3, 7502 ×2, 9001 ×3); cd-adpbusy (5501 ×1, 7001 ×2, 7501 ×1, 7502 ×2, 9001 ×1).
Left out: cd-adpbusy 1001 ×1 (the disc did not read).

### 62. Leaving a movie stream: Pause, Setmode, Setloc, Setmode, ReadN always lands on the right sector, at 2x 0.08 to 0.35 s later

**The X-Files' own way out of an XA movie. The first INT1 after the new ReadN was the sector asked for in 512 of 512 tries. No old sector slips through after a Pause's INT2.** The game does this at 2x. 55 logs ran it so: the Pause took 4.09M cycles (medians by unit 4.08 - 4.09M) and the first sector came 2.57 - 11.91M cycles after the ReadN (median 7.15M). In 9 logs of the two 5501s the drive could not read the disc at 2x, so the test ran at 1x: the Pause took 8.09M, about twice as long, as at 1x it must, and the first sector came up to 0.69 s after the ReadN.
Corrected 2026-12-25, after the random check: the title gave the longest time of the runs at 1x as if it were one at 2x.
Noticed by: The X-Files; any game that lets the player skip a film.
Sure: 10 units, 64 logs.
Evidence: cd-xa-switch2x (1001 ×7, 5501 ×10, 5501 #2 ×3, 7001 ×7, 7501 ×13, 7501 #2 ×7, 7502 ×2, 9001 ×10, 9001 #2 ×3, 101 ×2).

## No disc

### 56. With no disc in, Init completes in about 2.2 ms and most commands fail with 80h

**Closed lid, empty drive:**

| Command | Answer |
|---|---|
| Init | INT3 00h, then INT2 00h, about 2.2 ms after the write |
| Getstat, Setmode, Getparam | INT3 00h (Getparam 00h 20h 00h 00h 00h) |
| GetID | INT3 00h, then INT5 08h 40h 00h 00h and four more bytes: 53h 43h 45h 41h on the 101, zeros on the 5501 #2 |
| Setloc, Mute, Demute, Setfilter, GetlocL, GetlocP, GetTN, GetTD | INT5 01h 80h |
| Setloc with one parameter, Setfilter with none, GetlocL with one | INT5 01h 20h |

The parameter count is checked before the disc, the disc before the parameters' values: Setloc FFh FFh FFh and GetTD FFh give 80h, not 10h. Timed in lines of the picture (63.5 us each): Init's INT3 after 20 - 25 lines, its INT2 after 32 - 38.
Noticed by: a program started without a disc, over a serial cable or from a cartridge. An emulator that waits for a spin-up here hangs or stalls it.
Sure: 2 units, 4 logs; one run of each test a unit. Both units answer alike but for the last four bytes of GetID.
Evidence: cd-nodisc1 (5501 #2 ×1, 101 ×1); cd-nodisc2 (5501 #2 ×1, 101 ×1).

## DMA3

### 66. DMA3 starts about four instructions after its CHCR store; a timer read before that goes first

**With CHCR = 11000000h (32 words, not chopped) a read of Timer 2 placed 0 to 3 nops after the CHCR store finishes before the transfer. From 4 nops on it waits for the whole transfer, about 790 cycles.** One access N nops after the CHCR store, then a Timer 2 read. Cycles from before the store to after that timer read, cached code, from cd-dma3grid-ea6b4692 (the first column has no other access):

| nops after the store | Timer 2 read | load of DMA3's BCR | CD status read | load from uncached RAM | store to uncached RAM | store to GP0 |
|---|---|---|---|---|---|---|
| 0 | 6 | 784 - 800 | 791 - 803 | 785 - 800 | 6 | 6 |
| 1 | 6 | 786 - 799 | 791 - 801 | 786 - 799 | 784 - 798 | 8 |
| 2 | 7 - 8 | 784 - 792 | 789 - 802 | 791 - 801 | 787 - 799 | 784 - 798 |
| 3 | 8 | 785 - 800 | 790 - 804 | 788 - 802 | 786 - 798 | 785 - 800 |
| 4 | 784 - 802 | 788 - 801 | 794 - 808 | 792 - 806 | 784 - 801 | 784 - 798 |
| 8 | 784 - 799 | 788 - 802 | 794 - 803 | 792 - 813 | 784 - 798 | 784 - 795 |

So the timer read gets in at 0 to 3 nops, a RAM store at 0, a GP0 store at 0 and 1. Loads wait, even of a DMA register, which is on the chip as the timer is. The two other tests ran some of the same rows and stay within 5 cycles of the table: a CD status read at 0 nops took 788 - 800 and 792 - 799, a store to GP0 at 8 nops 784 - 791 and 785 - 799. One CD status read of 21 at 0 nops got in (15 cycles), so with a load right behind the store it is close. Uncached code never gets in: the timer read then ends after 798 - 800 cycles even at 0 nops.
With CHCR = 11000100h (chopped) the late timer reads do not wait for the end: a timer read placed 4 or more nops after the store took 37 cycles. With CHCR = 11430100h (chopped, 8 words a piece) it took 205 cycles, and it waits from the same 4 nops on.
Noticed by: cycle-exact tests. The rule "DMA stops the CPU at once" is wrong by a few instructions.
Sure: one unit (SCPH-7001), 9 logs.
Evidence: cd-dma3grid-ea6b4692 (7001 ×3); cd-dma3grid2-d9fcd226 (7001 ×3); cd-dma3grid3-eedcefb2 (7001 ×3).
Left out: the probes with a GTE command first, the other probes beside a chopped transfer and in uncached code.

### 67. Turning the channel off in DPCR right after the CHCR store freezes the transfer

**CHCR written, then DPCR's channel 3 enable cleared g nops later. For g of 0 to 2 no word moves: CHCR keeps bit 24 (busy) set, MADR and BCR do not change, until DPCR turns the channel on again. Then all 32 words move. For g of 3 or more the transfer runs to its end. If one of the g instructions is a store to an on-chip timer instead of a nop, the transfer runs even at g = 1 and 2.**

| g | nothing moved, all nops | one of them a Timer 1 store | two |
|---|---|---|---|
| 0 | 12 of 12 | - | - |
| 1 | 12 of 12 | 0 of 12 | - |
| 2 | 12 of 12 | 0 of 12 | 0 of 12 |
| 3 | 0 of 12 | 0 of 12 | 0 of 12 |
| 4 | 0 of 12 | 0 of 12 | 0 of 12 |
| 6 | 0 of 12 | 0 of 12 | 0 of 12 |

36 of 36 frozen transfers moved their 32 words after the channel came back on. The rows are the same cold and warm, on both units.
Explanation: what counts is the time between the two stores' arrival at the DMA unit, not the number of instructions. The timer store goes the same way and holds the DPCR store up.
Noticed by: code that rewrites DPCR as a whole while a CD transfer starts. It gets a transfer that waits, not one that is lost.
Sure: 2 units, 6 logs.
Evidence: cd-dma3dpcr10 (7001 ×3, 7502 ×3).

## Whole sequences, to test a drive model against

### 68. A file search: Pause, SeekL one to four sectors on, ReadN, Pause

**Nightmare Creatures' library code reads 00:02:16 at 2x and pauses, then three times seeks, reads one sector and pauses: to 00:02:18, :22 and :23. Each step has its own time, and most have two values a disc turn (about 2.1M cycles) apart.** Medians in M cycles:

| Console | Pause | SeekL to :18 | SeekL to :22 (fastest - slowest) | SeekL to :23 (fastest - slowest) | ReadN to INT1, short | long | share of short |
|---|---|---|---|---|---|---|---|
| 1001 | 1.34 | 0.67 | 2.81 (0.75 - 6.59) | 2.32 (0.25 - 6.59) | 0.40 | 2.54 | 54 of 126 |
| 5000 | 1.98 | 0.27 | 2.25 (2.19 - 5.30) | 2.08 (1.60 - 4.70) | 0.41 | 2.30 | 79 of 126 |
| 5501 | 1.34 | 0.68 | 4.93 (2.40 - 7.00) | 2.74 (2.25 - 6.58) | 0.40 | 2.54 | 106 of 126 |
| 5501 #2 | 1.34 | 0.68 | 4.91 (2.63 - 4.96) | 2.31 (2.26 - 6.57) | 0.40 | 2.10 | 49 of 54 |
| 7001 | 1.34 | 0.67 | 2.73 (0.75 - 5.03) | 2.29 (0.28 - 6.56) | 0.40 | 2.54 | 50 of 126 |
| 7501 | 1.34 | 0.66 | 4.87 (2.72 - 5.04) | 2.27 (2.23 - 2.31) | 0.40 | 2.54 | 108 of 180 |
| 7501 #2 | 1.35 | 0.66 | 4.92 (0.71 - 5.04) | 2.27 (0.22 - 2.71) | 0.40 | 2.09 | 123 of 126 |
| 7502 | 1.34 | 0.65 | 5.01 (4.86 - 5.04) | 2.27 (2.24 - 2.70) | 0.40 | 2.08 | 35 of 36 |
| 9001 | 1.34 | 0.66 | 4.99 (1.06 - 5.06) | 2.27 (0.27 - 2.54) | 0.40 | 2.53 | 102 of 126 |
| 9001 #2 | 1.34 | 0.66 | 4.95 (4.77 - 5.04) | 2.28 (2.24 - 2.31) | 0.40 | 2.52 | 53 of 54 |
| 101 | 1.35 | 0.66 | 4.86 (2.39 - 5.04) | 2.28 (2.24 - 2.53) | 0.40 | 2.29 | 35 of 36 |

The 5000's row is another disc, with the longer lead of finding 45.
The first SeekL is short because the head is just before its target after the Pause. A model that lets the head stand past the last sector read gets this wrong by a turn. The ReadN after a finished SeekL is short on most tries (the head is still before the sector) and a turn longer when the sector has just gone by; on the 1001 and the 7001 that is more than half of them.
Noticed by: every game that uses Sony's file search.
Sure: 11 units, 62 logs.
Evidence: cd-game-steps (1001 ×7, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×7, 7501 ×10, 7501 #2 ×7, 7502 ×2, 9001 ×7, 9001 #2 ×3, 101 ×2).

### 69. Reading a few sectors back

**At 2x: five sectors read, Pause, Setloc b sectors back from the last, ReadN. The first INT1, median in M cycles (fastest - slowest):**

| b | at 00:08:00 | at 30:00:00 |
|---|---|---|
| 1 | 2.02 (1.81 - 2.29) | 3.48 (3.29 - 32.21) |
| 2 | 1.80 (1.58 - 2.06) | 3.25 (3.08 - 3.29) |
| 3 | 1.58 (1.36 - 5.65) | 3.04 (2.85 - 10.06) |
| 5 | 5.41 (1.59 - 5.66) | 2.58 (2.40 - 2.61) |
| 8 | 2.59 (2.37 - 3.09) | 1.90 (1.73 - 1.93) |
| 12 | 5.92 (1.91 - 6.00) | 8.17 (7.98 - 8.21) |

The ranges leave out the 5% fastest and slowest. One sector back at 30:00 is two behaviours. On the 101, 5000, 7001, 7502, both 7501s and both 9001s it takes 3.47M (middle 80%: 3.33 to 3.50), but for 2 of 90 tries with two turns more. On the 1001 it took 10.69M to 60.88M, on the second 5501 3.48M to 39.36M. There, and on the first 5501, some tries gave no sector within 3 s and are not in the table: 6 of 14 on the 1001, 14 of 14 on the first 5501 and 1 of 6 on the second. After a Pause the head is about a turn behind, so going back a few sectors costs less than it seems: 1 back costs more than 3 back. Where the head has to go farther back, most tries take two turns more, not one: 5 back at 00:08 and 12 back at 30:00. A turn at 2x is 2.1M cycles at 00:08 and 3.6M at 30:00. 8 back at 00:08 takes one turn.
Corrected 2026-12-25, after the random check: the text did not say that this is at 2x.
Corrected 2026-12-25, after a fresh reading: one back at 30:00 was told as one behaviour, and the step as one turn.
Noticed by: Lagnacure Legend (Japan), and every loader that reads a file's header and goes back.
Sure: 11 units, 62 logs.
Evidence: cd-game-steps (1001 ×7, 5000 ×7, 5501 ×7, 5501 #2 ×3, 7001 ×7, 7501 ×10, 7501 #2 ×7, 7502 ×2, 9001 ×7, 9001 #2 ×3, 101 ×2).

### 70. Doom's menu and level loads

**Doom (USA)'s own CD commands for the menu and for E1M1. From the first command's write to the last interrupt: menu 2.55 s (2.18 - 3.06), level 6.80 s (6.42 - 8.32).** These times hold the game's own pauses between the commands, which the test keeps fixed. The waits alone, summed (each Pause and the SeekP to its INT2, each ReadN to its first INT1): menu 2.27 s (1.90 - 2.78), level 2.74 s (2.36 - 4.27). The sectors after the first one took 0.18 and 3.02 s.
1 of the 48 repeats is left out of the level's numbers: nine steps of that run failed.
Corrected 2026-12-25: the text called the first pair of times the sum of the waits.
A drive model that is right finding by finding should land in these ranges. It takes in every kind of short move.
Noticed by: players of Doom.
Sure: 2 units, 8 logs.
Evidence: cd-doom-load (5501 #2 ×6, 7501 ×2); 6 repeats a run.

## Per-console summary

| Console | Spin-up, s | Getstat, fastest | Licence strings matched at 00:02:00, The X-Files | INT1 before Test 05's INT3 |
|---|---|---|---|---|
| 1001 | 1.24 | 19,328 | 7 of 7 | 7 of 7 |
| 5000 | 1.55 | 19,474 | - | 7 of 7 |
| 5501 | 2.23 | 18,491 | 10 of 10 | 13 of 13 |
| 5501 #2 | 2.20 | 18,472 | 3 of 3 | 3 of 3 |
| 7001 | 2.03 | 18,593 | 7 of 7 | 7 of 7 |
| 7501 | 2.07 | 18,392 | 13 of 13 | 0 of 16 |
| 7501 #2 | 2.01 | 18,779 | 7 of 7 | 0 of 7 |
| 7502 | 2.05 | 18,533 | 0 of 2 | 0 of 2 |
| 9001 | 2.01 | 18,443 | 10 of 10 | 0 of 10 |
| 9001 #2 | - | 18,789 | 3 of 3 | 0 of 3 |
| 101 | 1.97 | 18,593 | 2 of 2 | 0 of 2 |

## Open

- Finding 14: whether the runs with another order really are reads that lost their place. cd-queue with the time of every INT1 printed would tell.
- Finding 20: what differs in the drive between a test started by hand and one started by the runner. Same test, the fifth row only, after different last commands.
- Finding 29: where the head must stand at the Stop for GetlocL to be answered again, where that changes along the disc, and why it matters. Unit and disc are not separated: cd-locl-arm2 with one disc on every console, and with two discs on one console. The 28 old runs that are not explained: the 7502's 8 refusals after a restart, though it answered after every Stop in cd-spinup-phase (the same test on the 7502); the second 7501's 12 refusals after a Stop at 30:00, though it answered after one at 50:00 (cd-locl-arm2 with those two places); and the 8 answered runs after cd-boot-read: cd-locl-arm's kind of row with that test's reads in it. Not tried: Play, the lid, waits other than 1 s, and the SeekP rows in both states.
- Finding 48: the least time of a seek with a jump at 2x, and what decides a seek whose target comes round just at that time.
- Finding 50: the time of the sled's own move by distance, and what sets the side it lands on.
- Findings 25 and 50, the sled's lean: a short jump made soon after a long seek lands some tracks off, and how far depends on that long seek. The likely picture is a lens that is still leaning toward one side after the sled has parked. No rule for it fits all consoles. Already tried, in the project's own fits, which `check.js` does not repeat: (a) the last hops of the long seek alone do not set it (cd-seek-lean2 on the 7001, the second 5501 and the 9001); (b) the way the long seek came in explains part of it, not all (cd-seek-lean); (c) where the sled itself stops is off by an amount of its own at each place and on each console, and the disc does not change it (cd-sled-saw on the 101 with two discs); (d) no regular spacing of preferred stopping places held up on new data. Next: the same place reached by long seeks of several lengths, then one short jump at once and one after 2 s.
- Finding 13: the one trial in ten that still succeeds late.
- Finding 34: what makes some drives miss the first chance after 1 s of rest and others not. cd-init-getid on more units, with waits just short of a whole turn.
- Finding 39: why some discs show no matching string at 00:02:00. cd-scex with the head at 00:00:00 and in the lead-in, on more discs, with cd-qlag on the same disc.
- Finding 47: what in a spin-up decides whether the hold turns at target + 2 or at the target.
- Finding 65: when the head jumps after a Pause at 1x. cd-pausewin with a longer window.
- Finding 19: what makes a Pause after a first INT1 on The X-Files one sector longer in some trials.
- Finding 21: what sends a read 11 sectors ahead round for several turns.
- Finding 43: the constants for a CD-R, and for a pressed disc cut at another linear speed. cd-seek-coast on such a disc gives them.
- Finding 45: which pressing plants or years give a lead of about 1.5 sectors and which 2.6. cd-qlag, or the Pause of finding 19, on more discs.
- Finding 57: what makes a Play's seek bit wait 250 ms and more.
- Finding 35: the same moves farther out on the disc. cd-speed with its two places moved out.
- Finding 69: why one sector back at 30:00 goes wrong on the 1001 and both 5501s. cd-game-steps with GetlocP polled after the ReadN.
- Finding 71: whether a Test 19h,04h sent later into a Play also stops it on the 7501, 7502 and 9001. cd-gameday sends it 57,000 cycles after the Play.
- Findings 54 and 55 rest on one unit and one music disc. Findings 34 (the grid), 52 and 66 rest on one unit.
- The oscillator of the later boards (finding 3) was not read directly.

## Against other emulators

All of this is by reading, not run: PCSX-Redux at commit bcf5b3ea4039 (2026-12-25), `src/core/cdrom.cc`. DuckStation at commit b09d761f3790 (2026-12-25), `src/core/cdrom.cpp`. Only differences that software could notice, and only where a finding above gives the console's side. Both have choices (speed-ups, seek settings) that were left at their normal path.

### PCSX-Redux

- **Seek time** (`computeSeekDelay`). 3 us a sector plus 167 ms, or plus 1 ms for a read, ±10%, the same in both directions and everywhere on the disc. Consoles: 1 sector ahead takes 12 ms, 256 back 141 ms, 131,072 ahead 657 ms, with steps of a turn (findings 22, 23, 48, 49). A SeekL pays 15 ms on top. A read pays 20 ms, the 3 us a sector and one sector time, so a read 256 sectors away starts after about 35 ms at 1x.
- **Speed change** (`cdlSeekL`, `cdlSeekP`, `readScheduledCallback`). 650 ms are added to the next move after a Setmode, however long ago the Setmode was. On consoles the wait counts from the Setmode, and after about a second nothing is left of it (finding 35).
- **Pause** (`cdlPause`). 8 sector times after its INT3, 5 when one sector had come, at every place on the disc. That is close at the start of a disc. It is accepted at any moment of a read or seek, but for a drive stuck on an unreadable sector. Consoles refuse it with INT5, 80h, until the first sector or the seek's end has come (finding 8). Consoles need 14.4 at 29:01 and 17.1 at 46:23 (finding 19).
- **GetlocP** (`cdlGetLocP`, `readScheduledCallback`). It returns the Q of the current position. While the drive is idle that position does not move. During a read it steps to the next sector as each one is delivered, so the Q is always exactly one sector ahead of the last INT1. Consoles show a moving head after a seek or a Pause, and a Q 1.5 or 2.6 sectors ahead during a read: one sector further on in the first half of a sector and two in the second, or two and three, by disc (findings 24, 45, 47).
- **GetlocL after a seek** (`cdlSeekL`, `cdlPause`). It fails with 80h from a SeekL's INT2, or from the moment a Pause is taken, until the next sector is read. Consoles answer with a header near the target after a SeekL (finding 46).
- **A command during a SeekL** (`maybeStartCommand` and the command handlers). A Getstat or GetlocP leaves the seek's INT2 to come. Only a read, or a command with a second answer of its own, takes it away. Consoles dropped it for every command tried (finding 7).
- **One sector of buffer** (`readScheduledCallback`, `maybeEnqueueResponse`). There is one data FIFO, and every sector read overwrites it, except a real-time audio sector that is held back. Two interrupts can wait. While both places are taken, a further INT1 is dropped. So after a silence the second INT1 still comes, but the data behind it is the sector read last. On consoles that INT1 brings the oldest waiting sector, out of eight (finding 14).
- **ReadTOC** (`cdlReadTOC`). 760 ms from everywhere. Consoles: 2 to 7 s from farther out (finding 27).
- **XA filter bit alone**: the same as the consoles. Real-time audio is held back with either bit (finding 61).

### DuckStation

- **Answer time** (`GetAckDelayForCommand`). 25,000 cycles with a disc and 15,000 without, 80,000 for Init, with no spread. Consoles: a floor of about 18,400, a mean near 40,000 and a long tail (finding 2). So for a given moment of the command the race of finding 11 always ends the same way.
- **No disc** (`ExecuteCommand`'s GetID and ReadTOC, `SoftReset`). GetID gives an INT5 with 80h as its first answer. Consoles give INT3, then INT5 08h 40h. Init takes 4,000,000 cycles without a disc. Consoles take about 2.2 ms (finding 56).
- **Sectors per turn** (`GetSectorsPerTrack`). A table of whole numbers by the minute: 8 at the start, 15 at 29:00, 19 at 57:00. The discs measured hold 9.5, 15.7 and 20.0 (finding 43).
- **Pause** (`GetTicksForPause`). It has the right idea, a jump of a turn back: the table above less 2 sectors, less the time since the last sector. It never goes below 2,000,000 cycles at 1x and 1,000,000 at 2x. Against a console it is 1 to 2 sectors short later in a read, where consoles take the turn less 1 to 1.7, and close to one right after a read's first INT1 (finding 19).
- **The hold after a SeekL** (`UpdateSubQPosition`). The constant is 2, but the highest sector GetlocP shows is the target + 1, then it falls back one turn. On most spin-ups of a console it is the target + 2, on the others the target (finding 47). The turn is the whole number of the table above, and the jump itself takes no time, so a lap is a different length. There is one state, not two. GetlocL gives the header of the sector GetlocP would show, unless a GetlocP has just moved the position to that sector: then it gives the header read before. On consoles GetlocL is one or two sectors behind (finding 46).
- **GetlocP during a read** (`DoSectorRead`). The Q of the sector just read. The lead of 2 is there as a setting for one game (Captain Commando). On consoles every disc has a lead (finding 45).
- **Speed change** (`GetTicksForSpeedChange`). Counted from the Setmode, as on consoles: 0.55 s to 2x and 0.83 s to 1x, at every place on the disc. Near the start of a disc a console's next move was done about 0.7 s after a Setmode to 2x and 0.62 s after one to 1x (finding 35), and farther out the change is shorter (finding 51).
- **XA filter bit alone** (`ProcessDataSector`). Real-time audio is held back only with the XA bit. Consoles hold it back with the filter bit alone too (finding 61).
- **ReadTOC** (`GetTicksForTOCRead`). Half a second from everywhere (finding 27).
- **Spin-up** (`GetTicksForSpinUp`). 1 s for a read or seek on a stopped disc. Consoles take 1.2 to 2.2 s (finding 30).

Neither shows a half-set interrupt flag (finding 18). Only a program that polls the flag tightly could notice.

## What cost us the most time

What we believed first, the measurement that showed something else, and the answer. Nobody has to walk into these again.

- **GetlocL during a seek: a difference between consoles that was none** (finding 29). The page of 2026-11-19 said that some units answer it, some refuse it, and three change from run to run. It looked right, because on most units every run agreed. But the test stops nothing before it starts, so each run began in whatever state the program before it had left. cd-locl-arm sets that state itself: after a read all five consoles refuse, 300 of 300.
- **A refused Pause: again no difference between consoles** (finding 8). Only the 7001, 7501, 7502, 9001 and 101 ever accepted a Pause within 150 ms, so it looked like a trait of the later models. The same logs print how many interrupts had come before the Pause. Counted that way, every accepted one came after the read's first sector or the seek's end, and every refused one before. The consoles differ only in how soon the head is there.
- **The time of a short seek: it looked like chance** (findings 48 and 22). The same seek from the same place took times whole turns apart, and we first gave shares by console. The head is never still, so "the same place" was a different place each time. cd-seek-phase sends the seek at 20 moments, half a sector apart, and the time follows the moment. For the seeks that ended a sector or two late we still had no cause, until we sorted them by the time the head had left: too soon, and it cannot make the jump. Even then one least time for all consoles was a mistake: it got 9,989 of 13,920 seeks of cd-seek-phase right. Two of them, one sector apart by console, get 10,599.
- **Two kinds of disc, taken for two kinds of console** (findings 45, 19 and 39). The 5000's positions, Pauses and licence strings all differed from the others', and in the first weeks it was the only console with another disc. The lead of the subchannel is the disc's: the 1001 and the 101 show both values, one with each kind of disc (cd-lagdip, cd-qlag). Before two consoles are compared, they need the same disc, and the lead is the first thing to measure on a new one.
- **Every copy of a disc has its own sectors that GetlocP skips** (finding 25). At a few sectors the head seemed to land farther out, and at the same ones on every console. A pass is counted when the head read upward through the sector, and as skipped when GetlocP went from a sector before it to one after it, up to three sectors on, without showing it. On the older copy of The X-Files GetlocP skipped four of the many it skips, LBA 653, 199,592, 199,595 and 200,393, in 250 of 491 passes on the 7001. With another copy it skipped these four in 0 of 387, and others instead: LBA 352 in 84 of 92, 478 in 97 of 104 and 630 in 64 of 74. A sector that misbehaves on every console belongs to the copy. A second copy shows it, and is no cleaner.
- **A counter that did not slow down, on a console that was not reading** (finding 42). The SCPH-1000 gave the same count "idle" and "reading", and we wrote that its counter behaves differently. Its drive had read nothing. The test sends ReadN and never looks whether a sector comes. A test that measures "while reading" must count the sectors.
- **A Pause and a ReadN that go on at different sectors** (finding 20). nocash wrote that the last sector comes again, the development text of psx-spx says that it is one before, and our first two days agreed with nocash. All 15 runs of those days were started by hand, and every run started by the test runner since then gave one before. So both texts are right about what they saw. What the hand start leaves in the drive is still open.
- **Right numbers under a wrong name** (findings 5, 28, 33, 50, 58, 63, 64, 65 and 70, among others). Readers who knew nothing of this work did every finding again. The sums held, but in more than a third of the findings the text said something else than the test did: "idle" for a command sent at once after another, "good" for a read that stopped after two sectors, "where the sled landed" for seeks in which no sled had moved, "while the head jumps" for waits that end before the jump. Checking a number against its log does not find this. Reading the test's source does.
- **Shares that counted the wrong tries** (finding 13). How often a sector follows a command's INT3 at once seemed to differ by console and by command. The share was taken over all tries, also over those in which no sector was due yet. Split by whether a sector was waiting, the difference goes, but for a small one on the 1001 and the 5000. When a share differs, look first at what it is a share of.

