# The GTE

What each command of the 3D coprocessor computes, how long it takes, who waits for it, and what happens to a register that is read or written while a command runs. Everything here was measured on real consoles with test programs. What an ordinary instruction, load or store costs is in [the CPU chapter](cpu.md) (findings 53 and 54 there); this chapter's time rules are written on top of those.

Each finding names its tests (`hwtests/<name>`; `gte_test-all` is from [ps1-tests](https://github.com/JaCzekanski/ps1-tests) by Jakub Czekański) and its logs (`consoles/<model>/<session>/<name>-...txt`). Findings 10, 46, 47, 48, 49 and 52 were on the CPU page of 2026-11-19; 53 and higher are new. A line that starts with "Corrected" or "Extended" says what changed against the old page. A line "Left out" names public logs of the same test that a finding does not use, and why.

`gte.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `node check.js gte` opens the logs again and checks every number. The folder `gte/` holds the rules as programs: `gtem.js` computes (findings 53 to 58 and 63), `undef.js` and `starts.js` do the undocumented codes 04h, 2Bh and 3Bh (61, 62), `gtetime.js` counts cycles (10, 49, 64 to 68).

`textrules.js` is a check on the text: the rules of findings 10, 49 and 65 to 67 programmed again from this page's sentences alone. The first time 268 of the page's numbers came out differently. Two sentences had said too little, and in one case the sentence was right and `gtetime.js` wrong; all three are mended. The readers' corrections are in it too. Now it gives what `gtetime.js` gives for every number of finding 68.

**Who checked what.** An AI wrote this chapter from the logs and the tests' sources. Then two more AIs, none of which had seen any of the work, shared the 26 findings and worked each one out again from its words and the logs, with programs of their own. They found a real fault in 15 of the 26: findings 48, 52, 53, 54, 55, 56, 60, 61, 63, 65, 66, 67, 68, 70 and 72. Most were a true number with a sentence that said too much, or a condition that the text left out. Two were in the formulas: H counts as unsigned in the division, and CODE comes from RGBC in DPCT too. None changed a command's length. The writer checked each point against the logs and changed the text. Both readers then looked at the changes to their own findings. They signed most of them and found faults in seven places more: findings 53, 56, 60, 61, 63 and 68 and point 12 below. Those are changed too, and a comparison with one reader's own program showed two slips in `gtetime.js` (finding 68). A third AI, which had seen none of it either, then checked the changes of that round. It signed those to 53, 56, 60 and 63 and to point 12. In 61 it found that the list of codes the test can't tell was too short and that 00h was missing, and in `gte.json` a line on finding 10 that said "every time" without saying "from RAM"; all of that is mended. Findings 10 and 68 it checked with the other reader's program, not with one of its own. It didn't check the column "Without the rule" of finding 10, the table of S in 61, or what 68 says of its earlier scores. What 61 says now of 07h, 37h and 3Ah is newer than that look; the same AI went back to the logs for it and agreed. **No human has read any of the chapter against the logs.**
 `check.js` checks every number by machine, but it can't judge a sentence.

## What an emulator should do

1. **Take psx-spx's formulas as they are.** They give every bit of all 22 commands, once IR1 to IR3 in RTPS and RTPT obey lm. (53, 56)
2. **Check the 44-bit sums after each addition,** and don't let lm limit the first step towards the far colour. (56, 58)
3. **Run the command codes 00h and 1Ah** as RTPS and DCPL, 16 and 8 cycles. Our one SCPH-1000 runs 00h and seven more as NCT. (59, 63)
4. **Give the other codes something to do too.** 05h, 0Bh, 0Fh and 3Ch are RTPS with sf = 0 and lm = 0, but for some FLAG bits. Most others finish what the last command left behind, so for those no fixed table can be right. (60 to 62)
5. **Let a command run beside the CPU** for the cycles in finding 64. (64)
6. **Stop the next command, MFC2, CFC2 and SWC2 until it is done,** whatever they name. Don't stop MTC2, CTC2 and LWC2. (49, 65)
7. **Let the one that comes exactly one cycle too early through.** (49)
8. **Let commands wait for a load** whose register number stands in their bits 16 to 20, and LWC2 and SWC2 for one with their GTE register's number. (65)
9. **Make a read of IRGB or ORGB dearer:** one cycle behind a command, two with none. (66)
10. **Let nothing run beside an LWC2 from RAM.** (10)
11. **Start a command's count late** if the instruction behind it has to be fetched from memory. (67)
12. **Let a written register show its new value two instructions later,** one without the cache; FLAG two in both. One is enough from the cache too if the fetch behind the read misses, and none if a command stands between; not for FLAG. IR1 and IR2 behind IRGB take three. (52, 69, 46, 70)
13. **Let a running command read its registers one by one,** at psx-spx's times. (48, 71)
14. **But hold the write back** if the instruction behind it waits for that command. (72)

## Contents

- **What an emulator should do**
- **Conventions**
- **What the commands compute**
  - 53: All 22 commands, bit for bit
  - 54: What a register gives back
  - 55: The division by SZ3
  - 56: FLAG
  - 57: MVMVA with a matrix or vector that isn't there
  - 58: The step to the far colour ignores lm
- **The command codes that aren't documented**
  - 59: Code 00h is RTPS and 1Ah is DCPL, 00h not on our SCPH-1000
  - 60: Most of the other 40 codes work with what the last command left inside the GTE
  - 61: Codes 04h and 3Bh: the end of RTPS, with old numbers in it
  - 62: Codes 2Bh and 2Ch: the last steps of DPCT, on fixed places of the colour queue
  - 63: Our SCPH-1000 runs eight of the codes as NCT
- **How long it takes, and who waits**
  - 64: How long each command runs
  - 49: A read of a GTE register waits for the command, and skips the last cycle
  - 65: Who waits for whom
  - 66: Reading IRGB or ORGB costs more
  - 10: LWC2 from RAM is a load that nothing runs beside
  - 67: Commands in code that isn't in the cache
  - 68: How far these rules go
- **Registers and time**
  - 52: A register written is there two instructions later, one if the code isn't cached
  - 69: One instruction between is enough if the next fetch misses
  - 46: IRGB reaches IR1 and IR2 an instruction later than IR3
  - 47: A command right behind a write takes the old value
  - 70: A command between the write and the read hides the delay
  - 48: When a running command reads its registers
  - 71: DPCT reads the three colours at three times, and which first depends on the ring
  - 72: A write right behind a command, with a read right behind the write, comes too late for the command
- **Open**
- **What cost us the most time**
- **Against other emulators**

## Conventions

- **Cycles** are CPU cycles, read with Timer 2 on the system clock.
- **A command's code** is the word's lowest six bits: RTPS is 01h. **N** is a command's length, but in findings 46 to 48, 52 and 69 to 72 it is a number of no-ops, as those tests print it. There "N = 2" means two instructions between.
- **Cached** or **warm** code has run before and is in the instruction cache. **Cold** code is in cached memory, but the cache was emptied. **Uncached** code runs through KSEG1, where every word is fetched.
- **MEM** is the pipeline stage that touches the bus, `e` the cycle in which a read on the bus has ended, k how many instructions behind the load one stands: the CPU chapter's names.
- **SAR** shifts a signed number to the right, **SHR** an unsigned one. `h` marks hexadecimal numbers.
- **Registers** have psx-spx's names. RES1 is data register 23.
- **The fuzz host** is a small program that runs many short pieces of code, each once from an empty cache and once from a full one, and prints both times. The tests `c001` to `c092`, `gtwait`, `gtecold`, `gteabl1`, `gtebr`, `lc2mix` and their like are lists of such pieces. A piece is called a program here. Their words are in `gte/cases.json`.
- **Nocash's text** is his psx-spx as it came with no$psx 2.3. **The dev text** is the version kept by the psx-spx project on GitHub, branch `master`, looked at on 2026-12-25 (commit 241ba57b), and its page "GTE Pipeline Timings". Where a finding says "psx-spx" alone, both agree. Its branch `stable` has nocash's text for nearly all that is said here.
- **Units:** SCPH-1000, 1001, 5000, 5501, 7001, 7501, 7502 (PAL), 9001 and 101. "#2" is a second unit of a model, "#3" a third. There is no `fuzz-gte` log from an SCPH-5000, a 9001 or the second 1001.
- "Sure" gives the number of units and logs. An evidence line lists logs as `model ×count`. **Many logs of one console print the same numbers;** they are then one measurement repeated, not many.

## What the commands compute

### 53. All 22 commands, bit for bit

**psx-spx's formulas are right for every one of the 22 documented commands. A GTE written from its text gave all registers of 3,781 of 3,781 random programs, on every console.** Eight units of seven models gave the same bits.

`fuzz-gte` draws 4,096 programs from a fixed formula: it loads all 64 registers with random numbers, reads them back, runs one command, and reads all 64 again. A log holds a hash of each reading. 3,781 of the programs run a documented command; the others are findings 59 to 63. The program that computes the same hashes is `gtem.js`.

The commands as a program. `sum(i, a, b, c)` adds its terms from left to right in 44 bits (finding 56), `sh` is 12 with command bit 19 (sf) set and 0 without, `lm` is command bit 10. Register halves are signed 16 bits, but for H in the division (finding 55). RT, LL and LC are the rotation, light and colour matrix, TR, BK and FC the three vectors. `R`, `G`, `B` are RGBC's bytes from the lowest on and `CODE` its top byte.

What holds what is psx-spx's list: the vectors V0 to V2 are data registers 0 to 5, X and SX in the low half, Y and SY in the high one; a matrix is five control registers, RT11 in the low half of the first, RT12 in its high half, RT13 in the low half of the second and so on to RT33 alone in the fifth: RT from register 0, LL from 8, LC from 16; TR is 5 to 7, BK 13 to 15, FC 21 to 23, OFX to ZSF4 24 to 30. MVMVA's command bits 17 and 18 choose the matrix (RT, LL, LC), 15 and 16 the vector (V0, V1, V2, IR), 13 and 14 what is added (TR, BK, FC, nothing).

```
FLAG = 0 at the start of every command
mac(i, s):  MACi = low 32 bits of (s SAR sh)
ir(i, lm):  IRi = MACi limited to -8000h..7FFFh, or 0..7FFFh with lm;  FLAG bit 25-i if that changed it (bits 24, 23, 22)
push():     RGB0 = RGB1, RGB1 = RGB2, RGB2 = CODE and (MAC1, MAC2, MAC3) SAR 4, each limited to 0..FFh;  FLAG bits 21, 20, 19
mul(M,v,T,lm):  si = sum(i, Ti*1000h + Mi1*v1, Mi2*v2, Mi3*v3) for i = 1..3, then mac(i, si), then ir(i, lm)
dep(b):     si = sum(i, FCi*1000h - bi);  mac(i, si);  ir(i, lm off);  then si = sum(i, IRi*IR0 + bi);  mac(i, si);  ir(i, lm)
m0(s):      MAC0 = low 32 bits of s;  FLAG bit 16 if s > 7FFFFFFFh, bit 15 if s < -80000000h
light(n):   mul(LL, Vn, 0, lm);  mul(LC, IR, BK, lm)
colour():   bi = (R*IR1, G*IR2, B*IR3) * 10h

RTPS  proj(0), then depth();   RTPT  proj(0), proj(1), proj(2), then depth()
  proj(n):  si = sum(i, TRi*1000h + RTi1*VXn, RTi2*VYn, RTi3*VZn);  mac(i, si);  ir(1), ir(2), and IR3 as finding 56 says
            z = s3 SAR 12, whatever sf is;  SZ0 = SZ1, SZ1 = SZ2, SZ2 = SZ3, SZ3 = z limited to 0..FFFFh (FLAG bit 18)
            q = H divided by SZ3 (finding 55)
            m0(q*IR1 + OFX), SX = that sum SAR 16;  m0(q*IR2 + OFY), SY = that sum SAR 16;  both limited to -400h..3FFh (FLAG bits 14, 13)
            SXY0 = SXY1, SXY1 = SXY2, SXY2 = (SX, SY)
  depth():  m0(q*DQA + DQB);  IR0 = that sum SAR 12, limited to 0..1000h (FLAG bit 12)
NCLIP m0(SX0*SY1 + SX1*SY2 + SX2*SY0 - SX0*SY2 - SX1*SY0 - SX2*SY1)
OP    MAC1 = RT22*IR3 - RT33*IR2, MAC2 = RT33*IR1 - RT11*IR3, MAC3 = RT11*IR2 - RT22*IR1, each SAR sh;  ir(1..3, lm)
SQR   MACi = IRi*IRi SAR sh;  ir(1..3, lm)
MVMVA mul(M, v, T, lm), with the odd settings of finding 57
DPCS  dep(R*10000h, G*10000h, B*10000h), push();   DPCT  the same three times, each time on RGB0's R, G and B instead of RGBC's; CODE still comes from RGBC
INTPL dep(IR1*1000h, IR2*1000h, IR3*1000h), push();   DCPL  dep(colour()), push()
NCS   light(0), push();   NCT  light(n), push() for n = 0, 1, 2
NCCS  light(0), mac(i, bi) with b = colour(), ir(1..3, lm), push();   NCCT  the same for n = 0, 1, 2
NCDS  light(0), dep(colour()), push();   NCDT  the same for n = 0, 1, 2
CC    mul(LC, IR, BK, lm), then as NCCS from colour() on;   CDP  mul(LC, IR, BK, lm), dep(colour()), push()
AVSZ3 m0(ZSF3 * (SZ1+SZ2+SZ3)), OTZ = that SAR 12, limited to 0..FFFFh (FLAG bit 18);   AVSZ4  ZSF4 and SZ0 to SZ3
GPF   mac(i, IR0*IRi), ir(1..3, lm), push();   GPL  mac(i, sum(i, MACi shifted left by sh, IR0*IRi)), ir(1..3, lm), push()
at the end: FLAG bit 31 = any of the bits 30 to 23 or 18 to 13
```

How many programs each command had, all of them right:

| Command | Programs | Right |
|---|---|---|
| RTPS (01h) | 174 | 174 |
| RTPT (30h) | 173 | 173 |
| NCLIP (06h) | 173 | 173 |
| OP (0Ch) | 173 | 173 |
| SQR (28h) | 166 | 166 |
| MVMVA (12h) | 172 | 172 |
| DPCS (10h) | 172 | 172 |
| DPCT (2Ah) | 161 | 161 |
| INTPL (11h) | 172 | 172 |
| DCPL (29h) | 177 | 177 |
| NCS (1Eh) | 184 | 184 |
| NCT (20h) | 180 | 180 |
| NCCS (1Bh) | 165 | 165 |
| NCCT (3Fh) | 156 | 156 |
| NCDS (13h) | 140 | 140 |
| NCDT (16h) | 176 | 176 |
| CC (1Ch) | 177 | 177 |
| CDP (14h) | 162 | 162 |
| AVSZ3 (2Dh) | 177 | 177 |
| AVSZ4 (2Eh) | 205 | 205 |
| GPF (3Dh) | 182 | 182 |
| GPL (3Eh) | 164 | 164 |

**What it can show.** The rules are psx-spx's, and nobody made them with these programs, so for them this is an unseen test. It wasn't the first look at these logs, though: this project's own emulator had been checked against them long before. And two choices that psx-spx's text leaves open are decided here: that IR3's flag and SZ3 come from the 44-bit sum (finding 56), and in which order the terms of a sum are added (told by 1 program).
A rule that only few programs reach stands on those few: findings 54 to 58 say for each how many. `gte_test-all`, a test of [ps1-tests](https://github.com/JaCzekanski/ps1-tests), compares the GTE with a table of 1,150 results; every one of our logs prints that all passed. A console that prints so has given these results, 50 random programs of each command and 50 of register reads, so this is a second random set, and it covers the SCPH-5000 and 9001 too. A reader built the GTE again from this page's words and got all 3,781 programs and all 1,150 results.
Command bits 20 to 24, the number Sony's assembler puts there, do nothing: they weren't 0 in 905 of the right programs.
Extended 2026-12-25: new.
Sure: 11 units, 59 logs. The SCPH-5000 and 9001 have only `gte_test-all`.
Noticed by: every 3D game.
psx-spx: as here. What needs care is IR1 to IR3 in RTPS and RTPT, where nocash's text contradicts itself (finding 56).
Evidence: fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6); gte_test-all (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 54. What a register gives back

**What is written to most registers comes back as it was. The exceptions are the table's, and with them all 4,096 readings of 64 registers each are right.**

| Registers | Read back as |
|---|---|
| VZ0, VZ1, VZ2, IR0, IR1, IR2, IR3; RT33, L33, LB3, H, DQA, ZSF3, ZSF4 | the low 16 bits with their sign, H too |
| OTZ, SZ0 to SZ3 | the low 16 bits, upper half 0 |
| SXYP | SXY2. Writing it moves the queue: SXY0 = SXY1, SXY1 = SXY2, SXY2 = the word |
| IRGB, ORGB | IR1, IR2 and IR3, each SAR 7 and limited to 0 to 1Fh, in bits 0 to 14 |
| LZCR | how many of LZCS's top bits are alike, 1 to 32 |
| FLAG | the word AND 7FFFF000h, and bit 31 made from the others (finding 56) |

Writing IRGB sets IR1 to IR3, each to its five bits times 80h. Writes to ORGB and LZCR do nothing. RGB0 to RGB2 are plain: writing them moves no queue.
What each rule is worth, as the number of the 4,096 programs whose first reading comes out wrong without it:

| Without the rule | Wrong |
|---|---|
| signed 16 bits (all of them) | 4,079 |
| H's sign alone | 1,531 |
| FLAG's mask and bit 31 | 3,406 |
| SXYP moves the queue | 4,084 |
| IRGB sets IR1 to IR3 | 4,092 |
| ORGB can't be written | 3,952 |
| LZCR counts ones too | 1,464 |

IRGB's limits don't show in the first reading, since IRGB, written later than the IRs, had just set them. After the command they do: without them 894 of the 3,781 programs are wrong.
Extended 2026-12-25: new.
Sure: 8 units, 22 logs.
Noticed by: H above 7FFFh read back; tricks with LZCR, and IRGB as a fast colour unpacker.
psx-spx: as here, with H's sign as a bug.
Evidence: fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

### 55. The division by SZ3

**H / SZ3 is the table division that psx-spx describes, to the last bit in all 227 divisions that didn't overflow. An exact division gives 20 of the 347 RTPS and RTPT programs wrong.**

```
if H < SZ3*2:
  z = leading zeros of SZ3 as a 16-bit number;  n = H << z;  d = SZ3 << z          (d is 8000h to FFFFh)
  u = table[(d - 7FC0h) SHR 7] + 101h;  table[i] = max(0, (40000h / (i + 100h) + 1) / 2 - 101h), i = 0..100h, both divisions rounded down
  d = (2000080h - d*u) SHR 8;  d = (80h + d*u) SHR 8
  result = min(1FFFFh, (n*d + 8000h) SHR 16)
else: result = 1FFFFh, and FLAG bit 17
```

H counts as unsigned here, 0 to FFFFh, though it reads back with a sign (finding 54). Taken as signed, 135 programs are wrong.

It overflows often: bit 17 is set in 262 of the programs. H = SZ3 * 2 is an overflow too when both are 0: that comes 61 times, and taken as a division that gives 0 it makes 39 programs wrong. **Not shown:** H = SZ3 * 2 with SZ3 above 0. No program meets it. The 227 divisions reach 114 of the table's 257 places.
Extended 2026-12-25: new.
Sure: 8 units, 22 logs.
Noticed by: the last bit of a vertex's place on the screen.
psx-spx: as here.
Evidence: fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

### 56. FLAG

**FLAG is cleared at the start of every command. A sum in 44 bits is checked after each addition, not only at its end. IR3's flag doesn't always follow IR3's limit in RTPS and RTPT: there it says whether the 44-bit sum, shifted right by 12 whatever sf is, lies outside -8000h to 7FFFh, whatever lm is.**

- **44 bits.** The terms are added from left to right. After each addition the sum is checked against the limits -2^43 and 2^43 - 1 and wrapped to 44 bits. FLAG bits 30, 29 and 28 say that MAC1, 2 or 3 went over the top, bits 27, 26 and 25 under the bottom. (Tx*1000h + Mx1*Vx can't leave 44 bits before the second term, so whether that is one step or two doesn't show.) Checked only at the end, 10 programs are wrong.
- **IR1 to IR3 in RTPS and RTPT** are limited as lm says; with lm taken as 0 150 programs are wrong. IR3's flag, bit 22, looks at s3 SAR 12 and at the limits -8000h and 7FFFh. s3 is the 44-bit sum. Taken from MAC3 instead, which is cut to 32 bits and with sf already shifted, the flag and SZ3 are wrong in 115 programs. With IR3's ordinary flag instead, set when lm's limit changes it, 150 programs are wrong.
- **RTPT** computes IR0 and the last MAC0 for its third vertex only. Done for all three, 7 programs are wrong, all by a flag of the first two.
- **MAC0's flags** (bits 16 and 15) come from every sum that goes through MAC0, SX's and SY's too. Without them 252 programs are wrong.
- **Bit 31** is the OR of bits 30 to 23 and 18 to 13. The others, 22 to 19 and 12, don't count: if they did, 298 programs would be wrong.

How many of the 3,781 right programs set each bit:

| Bit | Programs |
|---|---|
| 30: MAC1 too large | 13 |
| 29: MAC2 too large | 15 |
| 28: MAC3 too large | 16 |
| 27: MAC1 too small | 19 |
| 26: MAC2 too small | 17 |
| 25: MAC3 too small | 18 |
| 24: IR1 limited | 2,236 |
| 23: IR2 limited | 2,163 |
| 22: IR3 limited | 2,060 |
| 21: red limited | 1,702 |
| 20: green limited | 1,638 |
| 19: blue limited | 1,505 |
| 18: SZ3 or OTZ limited | 438 |
| 17: division | 262 |
| 16: MAC0 too large | 197 |
| 15: MAC0 too small | 120 |
| 14: SX2 limited | 268 |
| 13: SY2 limited | 241 |
| 12: IR0 limited | 280 |
| 31: error | 2,759 |

The six bits of the 44-bit sums stand on 13 to 19 programs each.
Extended 2026-12-25: new.
Sure: 8 units, 22 logs.
Noticed by: games that skip a polygon when bit 31 is set.
psx-spx: nocash's text says in two places that RTPS and RTPT act "as if lm=0" and in a third that they limit "according to lm"; the third is right, and the dev text says only that. The flag of IR3 is as here, and so are the 44-bit checks during the calculation; the order of the terms isn't spelled out.
Evidence: fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

### 57. MVMVA with a matrix or vector that isn't there

**Matrix 3 is a mix of other registers, and the vector FC loses itself and the first column.** Both are real and the same on every console.

- **Matrix 3** (command bits 17 and 18 both set): the first row is (-R*10h, R*10h, IR0), R the red byte of RGBC; the second is RT13 three times, the third RT22 three times. Taken as all zeros, 38 of the 172 MVMVA programs are wrong.
- **Vector FC** (bits 13 and 14 = 2): MACi = Mi2*v2 + Mi3*v3; FC and the first column are missing. They do reach FLAG: FCi*1000h + Mi1*v1 goes through the 44-bit check, and after SAR sh, cut to 32 bits, through IRi's limit with lm taken as 0. With FC added as one would expect, 52 are wrong; with the flags of the lost part left out, 23.
Extended 2026-12-25: new.
Sure: 8 units, 22 logs.
Noticed by: we know no game that uses either.
psx-spx: nocash's text has both rules just as they are here. The dev text has the matrix; of FC's lost part it says only that "some bits in the FLAG register seem to be adjusted".
Evidence: fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

### 58. The step to the far colour ignores lm

**DPCS, DPCT, INTPL, DCPL, CDP, NCDS and NCDT first take FC - colour into IR1 to IR3, and that step is limited to -8000h to 7FFFh even with lm set.** Only the second step obeys lm. If the first did too, 472 programs would be wrong, in all seven commands.

| Command | Programs | Wrong if lm counted |
|---|---|---|
| DPCS | 172 | 66 |
| DPCT | 161 | 75 |
| INTPL | 172 | 80 |
| DCPL | 177 | 76 |
| CDP | 162 | 52 |
| NCDS | 140 | 57 |
| NCDT | 176 | 66 |

Extended 2026-12-25: new.
Sure: 8 units, 22 logs.
Noticed by: colours that fade to a far colour darker than their own.
psx-spx: says so.
Evidence: fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

## The command codes that aren't documented

Six bits choose the command, so there are 64 codes; 42 of them name no documented command. None hangs or raises an exception, and every one of them changes registers in every program of `gte-undef`.

### 59. Code 00h is RTPS and 1Ah is DCPL, 00h not on our SCPH-1000

**00h gives RTPS's registers in 16 of 16 programs on eight units and takes one cycle longer. On our one SCPH-1000 it gives them in 0 of 16. 1Ah gives DCPL's in all 16, on every unit, the SCPH-1000 too.**

`gte-undef` runs every undocumented code on 16 sets of random registers. `fuzz-gte` has 7 programs with 00h and 13 with 1Ah; there 00h is RTPS in 7 on seven units and in 0 on the SCPH-1000, and 1Ah is DCPL in 13 everywhere. The timer reads 21 for 00h where it reads 20 for RTPS. What the SCPH-1000 does is finding 63.
Extended 2026-12-25: new.
Sure: 9 units, 42 logs. The SCPH-1000's part: one unit, three logs of `gte-undef` and one of `fuzz-gte`.
Noticed by: we know no game that uses them.
psx-spx: nocash's text has "N/A" for both. The dev text has 00h as "all of RTPS, with the same result", 16 cycles, as here, and says it holds for an SCPH-1000 too. Ours did otherwise. 1Ah it calls the last part of NCDT, 8 cycles; the last part of NCDT is what DCPL does.
Evidence: gte-undef (1000 ×3, 1001 ×3, 1001 #2 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1); fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

### 60. Most of the other 40 codes work with what the last command left inside the GTE

**Run behind the same documented command (RTPS, RTPT, NCDT, MVMVA or DPCT) with the same registers, 35 of the 40 gave the same registers in every run, on an SCPH-7001 and an SCPH-7502. The other five are 07h and 08h, which differ in MAC0 alone, 26h, whose first log on the SCPH-7001 has another RGB2 in three cases than the others, and 2Bh and 2Ch (finding 62). Run behind nothing in particular, 24 of the 42 codes can change from one run to the next on one console. Four codes, 05h, 0Bh, 0Fh and 3Ch, have a rule all the same: off our SCPH-1000 they are RTPS with sf = 0 and lm = 0, but for a few FLAG bits.**

`gte-undef2` and `gte-undef2b` run a documented command with random registers, load other random registers, and then run the undocumented code once: 40 cases for each code, 8 behind each of the five commands. Logs that differ from the first SCPH-7001 log, cases a log:

| Codes in `gte-undef2` | Cases | Differ | Differ but for MAC0 |
|---|---|---|---|
| the 18 other codes to 22h | 720 | 0 | 0 |
| 07h and 08h | 80 | 0 - 55 | 0 |

| Codes in `gte-undef2b` | Cases | Differ | Differ but for RGB2 |
|---|---|---|---|
| the 17 codes from 23h on that aren't below | 680 | 0 | 0 |
| 26h | 40 | 0 - 3 | 0 |
| 2Bh and 2Ch | 80 | 0 - 80 | 0 - 80 |

26h's differing cases are the same three in the SCPH-7001's second log and in the SCPH-7502's. The SCPH-7502 has one more log of `gte-undef2`, of an earlier build that held codes of the second test too and was cut short: its 487 cases of those, 26h, 2Bh and 2Ch among them, are all as in the SCPH-7001's first log. So 26h seems to hang on the place of the colour ring (finding 62) as well.

In `gte-undef` and `fuzz-gte` the code runs behind whatever stood there: the previous program, or its own first run, and before that whatever the console had done. Codes that gave the same registers in all logs of both tests but the SCPH-1000's: 00h, 04h, 05h, 0Eh, 0Fh, 18h, 19h, 1Ah, 1Dh, 1Fh, 21h to 27h, 3Ch. That these are the same doesn't prove that they have no leftover in them; 04h has one (finding 61). The others: 02h, 03h, 07h to 0Bh, 0Dh, 15h, 17h, 2Bh, 2Ch, 2Fh, 31h to 3Bh. How many programs differ from the SCPH-7001's log, in the logs of each console:

| Console | `gte-undef`, 672 programs: the 18 codes | the 24 | `fuzz-gte`, 315 programs: the 18 | the 24 |
|---|---|---|---|---|
| 1000 | 80 | 113 - 290 | 39 | 41 |
| 1001 | 0 | 0 - 254 | 0 | 0 |
| 1001 #2 | 0 | 35 | - | - |
| 5501 | 0 | 181 - 196 | 0 | 0 |
| 5501 #2 | 0 | 0 - 20 | 0 | 0 - 87 |
| 7001 | 0 | 0 | 0 | 0 |
| 7501 | 0 | 0 - 20 | 0 | 0 - 11 |
| 7502 | 0 | 0 - 20 | 0 | 0 - 11 |
| 101 | 0 | 0 | 0 | 0 - 87 |

So for the 24, a table of results made from one run is a table of that run.

What has a rule off the SCPH-1000, whatever the command word's sf and lm bits say (`gte-undef`, 16 programs a code):

| Code | All 33 registers as RTPS's with sf = 0, lm = 0 | All but FLAG | All but FLAG and OTZ |
|---|---|---|---|
| 05h | 16 | 16 | 16 |
| 0Bh | 13 - 16 | 16 | 16 |
| 0Fh | 15 | 16 | 16 |
| 3Ch | 15 | 16 | 16 |
| 2Fh | 1 - 3 | 1 - 3 | 16 |

Extended 2026-12-25: new.
Sure: 9 units, 49 logs.
Noticed by: nothing we know; whoever compares emulators with random command words.
psx-spx: the dev text says the same in words: most run the last part of the command before them in the list, "in place of the skipped calculations they use what earlier GTE commands have left", and it lists which. It has 05h, 0Ah, 0Bh, 0Eh, 0Fh, 2Fh and 3Ch as RTPS with sf = 0 and lm = 0. That holds for the five above; for 0Ah 0 of the 16 programs agree and for 0Eh 0, FLAG left aside. Nocash's text has "N/A".
Evidence: gte-undef2 (7001 ×2, 7502 ×2); gte-undef2b (7001 ×2, 7502 ×1); gte-undef (1000 ×3, 1001 ×3, 1001 #2 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1); fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

### 61. Codes 04h and 3Bh: the end of RTPS, with old numbers in it

**04h and 3Bh are RTPS from the step after the division on. They multiply by the last quotient the divider made, and where RTPS adds OFX and OFY they add one register S, for both. S is chosen by the CPU's last read of a GTE register.** Right in all 40 cases a log for 04h and all 40 for 3Bh, all 33 registers, on an SCPH-7001 and an SCPH-7502. `gte-undef` has 16 programs of each on all nine units: 16 are right for 04h, with the quotient and the S that this test leaves, and 16 for 3Bh, with one quotient for the whole log, which we read out of MAC0.

```
q = the last quotient (it stays 1FFFFh after an overflow)
m0(q*IR1 + S), SX = that sum SAR 16;  m0(q*IR2 + S), SY = that sum SAR 16;  limits and flags as in RTPS;  push SXY
m0(q*DQA + DQB);  IR0 = that sum SAR 12, limited to 0..1000h
IR1 to IR3, MAC1 to MAC3 and the SZ queue stay
```

In those two tests the last read was always MAC1, so S = MAC1. `gte-undef4` reads each of the 64 registers before 04h, in two orders, and shows which register S is; 128 of its 128 rows a log agree with this table:

| Last read by MFC2 | S | | Last read by CFC2 | S |
|---|---|---|---|---|
| VXY0; VZ0, VXY1; VZ1; VXY2; VZ2 | OFX; TRX; TRY; TRZ; OFY | | registers 0 to 4 | RFC, GFC, BFC, OFX, TRX |
| RGBC, IR3, MAC0 | MAC0 | | TRX, TRY, TRZ, RFC, GFC, BFC, OFX, OFY, H, DQB | itself |
| OTZ, SXY0 to SXY2, SXYP | the SXY queue | | registers 8 to 12 | TRY, TRZ, OFY, SXY, SXY |
| IR0, IR1, IR2, MAC3, IRGB, ORGB | MAC3 | | RBK, GBK, BBK | itself |
| SZ0 to SZ3 | the SZ queue | | registers 16 to 20 | SXY, DQB, MAC1, MAC2, MAC3 |
| RGB0; RGB1; RGB2 | BFC; RFC; GFC | | DQA | MAC0 |
| RES1, MAC1, MAC2 | itself | | ZSF3, ZSF4 | the SXY queue |
| LZCS, LZCR | LZCS | | FLAG | RFC |

(CFC2 of registers 0 to 4 are the rotation matrix, 8 to 12 the light matrix, 16 to 20 the colour matrix.) S is the whole 32-bit word (`gte-undef5`), for H the whole word last written to it, though CFC2 reads only its low half (finding 54). SWC2 chooses S as MFC2 does; MTC2, CTC2 and LWC2 leave it alone (`gte-undef4`, `gte-undef6`).
For the two queues S is put together from halves of different entries (`gte-undef5`). For SXY the upper half is SY of the entry which the last push threw out, in all 20 rows a log. The lower half is an SY too, never an SX, in all 20; but after some reads it is another entry's on the SCPH-7502 than on the SCPH-7001, and for which one we give no rule. For SZ the upper half is that of the word last written to SZ0, in all 8 rows, and the lower half is the register read.
The quotient isn't changed only by RTPS and RTPT. Behind 11 of the undocumented codes 04h finds another one than before (`gte-undef3`), on the SCPH-7001 and the 7502, and behind 00h, which is RTPS (finding 59), it finds RTPS's in 3 of 3 rows. So these divide as well:
- 05h, 0Ah, 0Bh, 0Fh, 2Fh and 3Ch leave the quotient that RTPS would, in 18 of 18 rows a log;
- 31h, 33h and 34h leave that of RTPT's last vertex, in 9 of 9;
- 03h and 36h leave another one: RTPS's in 0 of 6 rows, RTPT's in 2.

There may be more. With 08h, 09h, 0Eh, 32h, 37h and 3Ah this test can't tell: the quotient before and after them is 1FFFFh, and RTPS or RTPT would leave the same. For 37h and 3Ah `gte-undef` can. There 3Bh's programs come right behind theirs and find the quotient F77h in 18 of 20 logs, 1FFFFh in the others, where RTPS or RTPT in 3Ah's place would have left 1FFFFh every time, and in 37h's place 1FFFFh or 1202Ch. So these two don't divide as RTPS or RTPT does. Nor does 07h: `gte-undef3` runs it on fixed numbers behind every code, and 92 times a log a quotient from before outlives it, where RTPS and RTPT would leave 5Ah.

Our guess: the last read leaves the GTE's register lines pointing at S, and the codes don't choose anew.
Extended 2026-12-25: new.
Sure: 9 units, 36 logs. The table of S and which code leaves which quotient: two models.
Noticed by: nothing we know.
psx-spx: the dev text has both as the "last part" of RTPS and RTPT, 5 cycles.
Evidence: gte-undef (1000 ×3, 1001 ×3, 1001 #2 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1); gte-undef2 (7001 ×2, 7502 ×2); gte-undef2b (7001 ×2, 7502 ×1); gte-undef3 (7001 ×2, 7502 ×1); gte-undef4 (7001 ×1, 7502 ×1); gte-undef5 (7001 ×1, 7502 ×1); gte-undef6 (7001 ×1, 7502 ×1).

### 62. Codes 2Bh and 2Ch: the last steps of DPCT, on fixed places of the colour queue

**2Bh does DPCT's step for two of the three colours and 2Ch for one, each on its own colour, whose place it then takes. Which colours those are is fixed in the chip and not by the registers' names: the colour queue is a ring of three places, and every push moves the names on by one place.** Measured on nine units of seven models.

Call the places 0, 1 and 2. At some moment RGB0 is place p, RGB1 place p+1, RGB2 place p+2, all modulo 3; a push adds 1 to p. MTC2 to RGB0 to RGB2 doesn't move p. DPCT's own results don't show the ring: each colour's result goes back into its own place, all three times, and MAC and IR end as RGB2's. 2Bh works on places 0 and 1, 2Ch on place 1 alone. Each step is `dep` of finding 53 with the colour from that place; its result goes back into that place, no names move, and MAC1 to MAC3 and IR1 to IR3 keep their old values unless the place is RGB2 at that moment. FLAG gets the bits of all steps.

The program can't read p. It is the same for all 40 cases of a log of `gte-undef2b`, whose programs push in threes, and differs between runs of one console. With the one p that fits, all 40 cases of 2Bh and all 40 of 2Ch are right in each log of `gte-undef2b`, and all 16 programs of 2Bh and 16 of 2Ch in each log of `gte-undef`, on every unit. `gte-undef12` pushes 0, 1 or 2 colours before each case. There one p at the log's start and one step a push give all 24 cases of 2Bh and all 24 of 2Ch in each of its logs.
The same ring shows in finding 71: DPCT reads the three registers at three different times, and which is read when changes from log to log as p would have it.
Extended 2026-12-25: new.
Sure: 9 units, 26 logs. The step of p with each push: two models.
Noticed by: nothing we know.
psx-spx: the dev text has both as the "last part of DPCT", 13 and 8 cycles.
Evidence: gte-undef (1000 ×3, 1001 ×3, 1001 #2 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1); gte-undef2b (7001 ×2, 7502 ×1); gte-undef12 (7001 ×2, 7502 ×1).

### 63. Our SCPH-1000 runs eight of the codes as NCT

**On one SCPH-1000 the codes 00h, 05h, 0Ah, 0Bh, 0Eh, 0Fh, 2Fh and 3Ch compute NCT with sf = 0 and lm = 0, five of them with something more in MAC0, where every other console works on a point as RTPS does. They take about 38 cycles there and 16 to 19 elsewhere.** It did so in all three logs of `gte-undef`, two of them made six weeks after the first. The other 34 codes take the same times there as on the SCPH-7001 but for the refresh, and 1Ah is DCPL there too.

What the timer reads for each, a code run from an empty cache (finding 64 says how to get the length from it), and how many of 16 programs have NCT's registers:

| Code | Timer, SCPH-1000 | Timer, the others | SCPH-1000: all 33 registers as NCT's | All but MAC0 and FLAG | All but MAC0, FLAG, IR0 and OTZ | The others: the same |
|---|---|---|---|---|---|---|
| 00h | 43 - 47 | 21 - 25 | 16 | 16 | 16 | 0 |
| 05h | 43 - 47 | 23 | 0 | 0 | 16 | 0 |
| 0Ah | 43 - 47 | 24 | 0 | 16 | 16 | 0 |
| 0Bh | 43 - 47 | 23 - 27 | 0 | 16 | 16 | 0 |
| 0Eh | 43 - 47 | 24 | 16 | 16 | 16 | 0 |
| 0Fh | 43 - 47 | 23 | 15 | 16 | 16 | 0 |
| 2Fh | 43 - 47 | 23 | 0 | 1 - 3 | 16 | 0 |
| 3Ch | 43 - 47 | 23 - 27 | 0 | 1 | 16 | 0 |

A reading 4 higher is the memory's refresh. IR0 is another one with 05h and 3Ch, OTZ with 2Fh. `fuzz-gte` has 22 programs with 00h, 0Eh and 0Fh; on the SCPH-1000 22 have NCT's registers, elsewhere 0. The time isn't NCT's: a documented NCT takes 30 cycles and would read 35. What the five put into MAC0 we didn't work out. Only 05h's is the same in every log. In the two later logs MAC0 differs from the first log's in 14 - 15 of 16 programs with 0Ah, 14 - 16 with 0Bh, 14 - 15 with 2Fh and 0 - 13 with 3Ch, so in those four something left over goes into it. The odd IR0 and OTZ come from the same sum: IR0 with 05h and 3Ch and OTZ with 2Fh are MAC0 SAR 12, limited. That holds, or FLAG bit 16 or 15 says that MAC0 itself was cut, in 16, 16 and 16 of 16 programs.
Extended 2026-12-25: new.
Sure: 9 units, 42 logs; for the SCPH-1000 one unit, three logs of `gte-undef` and one of `fuzz-gte`.
Noticed by: nothing we know.
psx-spx: the dev text says that all codes gave the same on an SCPH-1000 as on three later models. By the CPU's version number, PRID, ours fits "goes with CPU version 0": the SCPH-1000 answers 0, both SCPH-1001 answer 1 and every newer console that was asked 2 (finding Y1 of [the system chapter](system.md)). That is one unit with version 0; a second was never tried. The two SCPH-1001 show only that version 1 doesn't do it.
Evidence: gte-undef (1000 ×3, 1001 ×3, 1001 #2 ×1, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×1); fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

## How long it takes, and who waits

### 64. How long each command runs

**psx-spx's 22 lengths are right to the cycle. For each command the length in the table gives more measured programs exactly than one cycle more or less does.** The length N is the number of cycles from the one in which the command leaves MEM (the CPU chapter's name for the stage that touches the bus) until its result is there; the rules of finding 65 say what that means for the instruction that waits.

The programs of the fuzz host (see Conventions) that hold the command, warm and cold, over all their logs: how many the time rules of findings 65 to 67 give to the cycle with the length N, and with N one lower and one higher.

| Command: length N | Times | Exact with N | one lower | one higher |
|---|---|---|---|---|
| RTPS: 15 | 866 | 838 | 114 | 102 |
| RTPT: 23 | 3,256 | 3,225 | 822 | 815 |
| NCLIP: 8 | 4,646 | 4,601 | 2,016 | 1,825 |
| OP: 6 | 376 | 373 | 52 | 132 |
| SQR: 5 | 2,204 | 2,098 | 920 | 735 |
| MVMVA: 8 | 172 | 170 | 72 | 73 |
| DPCS: 8 | 2,320 | 2,292 | 669 | 581 |
| DPCT: 17 | 34 | 34 | 6 | 6 |
| INTPL: 8 | 2,080 | 2,065 | 842 | 867 |
| DCPL: 8 | 132 | 129 | 75 | 70 |
| NCS: 14 | 1,812 | 1,775 | 142 | 126 |
| NCT: 30 | 288 | 287 | 200 | 200 |
| NCCS: 17 | 1,292 | 1,261 | 155 | 239 |
| NCCT: 39 | 908 | 907 | 24 | 24 |
| NCDS: 19 | 2,626 | 2,586 | 82 | 48 |
| NCDT: 44 | 108 | 105 | 32 | 35 |
| CC: 11 | 1,618 | 1,478 | 264 | 264 |
| CDP: 13 | 2,302 | 2,276 | 247 | 153 |
| AVSZ3: 5 | 110 | 84 | 56 | 52 |
| AVSZ4: 6 | 578 | 577 | 472 | 463 |
| GPF: 5 | 170 | 167 | 32 | 2 |
| GPL: 5 | 190 | 181 | 84 | 77 |

A wrong length still gives many programs, since in those nothing waits for that command. 
**`fuzz-gte`'s time column isn't the length.** Its header calls the timing warm. It is cold: in the .exe the timed code lies on the same cache lines as the routine that loads the registers, which runs before every timed run. A command of up to 5 cycles prints 10, one of 6 to 9 prints 14, a longer one its length + 5, now and then 4 more for a refresh. So by itself it can't tell a 6 from a 9. Read this way it agrees on all consoles. It draws sf, lm and MVMVA's settings at random, and a command's reading depends on none of them but for the refresh; for commands of 5 cycles or less, or 6 to 9, it is too coarse to see one cycle:

| Command | Commonest reading | All readings |
|---|---|---|
| SQR (5) | 10 | 10 - 14 |
| OP (6) | 14 | 14 - 18 |
| NCLIP (8) | 14 | 14 - 18 |
| CC (11) | 16 | 16 - 20 |
| CDP (13) | 18 | 18 - 22 |
| NCS (14) | 19 | 19 - 23 |
| RTPS (15) | 20 | 20 - 24 |
| NCCS (17) | 22 | 22 - 26 |
| NCDS (19) | 24 | 24 - 28 |
| RTPT (23) | 28 | 28 - 32 |
| NCT (30) | 35 | 35 - 39 |
| NCCT (39) | 44 | 44 - 48 |
| NCDT (44) | 49 | 49 - 53 |

Extended 2026-12-25: new.
Sure: 11 units, 97 logs. The lengths rest on an SCPH-7001 and a few others; `fuzz-gte`'s coarser readings are the same on eight units.
Noticed by: every 3D game's frame time.
psx-spx: the same lengths, in both texts.
Evidence: gteabl1, gtecold2, gtecold3, gtecold4, lc2mix, lc2seg, lc2store, gtebr, gql, gwi, gwo, llwait, sxwait, c001, c002, c003, c004, c005, c006, c016, c018, c019, c020, c021, c022, c024, c035, c036, c037, c038, c039, c040, c041, c044, c045, c056, c057, c058, c059, c060, c061, c062, c072, c073, c074, c075, c076, c077, c083, c092 (5501 #3 ×3, 7001 ×50, 7501 #2 ×19, 9001 ×3); fuzz-gte (1000 ×1, 1001 ×1, 5501 ×1, 5501 #2 ×6, 7001 ×1, 7501 ×4, 7502 ×2, 101 ×6).

### 49. A read of a GTE register waits for the command, and skips the last cycle

**MFC2, CFC2, SWC2 and the next command wait until a running command has finished; none ever gets an old result. One that comes exactly one cycle too early doesn't wait at all.** (One that had been held back for the command does, finding 65.)

`cpu-extras` puts K no-ops between RTPS and a read of SXY2, in loops from the cache. What the read costs more than a no-op:

| K | 0 | 1 | 6 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|
| SWC2 | 15 | 14 | 9 | 3 | 2 | 0 | 0 |
| MFC2 | 15 | 14 | 9 | 3 | 2 | 0 | 0 |

The step from 2 to 0 is `mflo`'s too (finding 8 of [the CPU chapter](cpu.md)). The value read is the new one at every K from 0 to 20.
The next command skips the cycle as well: without that, 888 of `gtebr`'s 960 programs come out exact instead of 960, and in `pair-cdep`, where a command follows a command, 42,753 numbers are exact instead of 42,865.
Extended 2026-12-25: that CFC2 and the next command do the same; the first text had SWC2 and MFC2 only.
Sure: 11 units, 50 logs.
Noticed by: a loop that starts the next command one cycle early costs nothing.
psx-spx: nocash's text has the wait without the skipped cycle. The dev text has both.
Evidence: cpu-extras (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); gtebr (7001 ×1, 9001 ×1); pair-cdep (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### 65. Who waits for whom

**These rules, added to findings 53 and 54 of [the CPU chapter](cpu.md), give the time of code with GTE instructions to the cycle in nearly every program we have (finding 68).** `e` is the cycle in which a read on the bus has ended, k the distance behind the load, as there.

1. **A command** needs one cycle in MEM and then runs beside the CPU. If it left MEM in cycle t, an instruction that waits for it is in MEM no sooner than in cycle t + N + 1. One that gets there in cycle t + N, exactly one too early, goes on at once, unless it had been held back for the command before.
2. **What waits:** the next command, MFC2, CFC2 and SWC2, whichever register they name. **What doesn't:** MTC2, CTC2 and LWC2. They write into the running command (findings 48 and 72).
3. **A move between the CPU and the GTE or COP0** (MFC2, CFC2, MTC2, CTC2, MFC0, MTC0) goes through MEM like a scratchpad access: it takes one cycle, and waits for a read on the bus to end. Like a scratchpad load it also ends the wait for the load before it (rule 5 there). That we saw with CTC2; for MFC2 and CFC2 no test of ours can tell. And where rule 9 of finding 54 asks whether one of the next two instructions is a load or store, a move counts as one: without that `j9lad` has 376 exact numbers, with it 400.
4. **The register fields of these instructions count for the CPU's load check, whether they name a CPU register or not.**
   - The rt field of a move is its CPU register: it waits behind a load of that register like any reader, MFC2 too, which only writes it.
   - **LWC2 and SWC2 have a GTE register's number in rt, and wait all the same** if the load in front of them goes to the CPU register with that number.
   - **A command has no register, but its bits 16 to 20 are compared too.** With the loaded register's number there it isn't in MEM before `e` + 1 right behind the load, `e` + 2 at k = 2, `e` + 3 from k = 3 on (`e` + 2 again when the instruction at k = 1 had to wait).
   - CFC2's field at bits 21 to 25 is 2; from k = 2 on it waits behind a load of register 2 (v0) like any reader, even with a move or a scratchpad load between, which would end the wait for others. At k = 1 it doesn't.
5. **LWC2 from RAM** is a load: finding 10. SWC2 goes into the store queue like `sw`. From and to the scratchpad they are scratchpad accesses.
6. **MFC2 and SWC2 of IRGB or ORGB** wait longer: finding 66.

What the parts of rule 4 are worth, as exact numbers with and without them:

| Part | Test | Numbers | With it | Without |
|---|---|---|---|---|
| LWC2's and SWC2's rt | `warm-blocks` | 538 | 532 | 508 |
| a command's bits 16 to 20 | `gtwait1` to `gtwait6`, one console | 690 | 690 | 480 |
| CFC2's 2 | `pair-ext` | 21,315 | 21,284 | 19,943 |

**The documented command words have such bits**: CDP, 4B280414h, has 8 there, so it waits behind `lw t0`; RTPS, 4A180001h, has 24 (t8); NCLIP, 4B400006h, has 0.
**Not measured:** a command with bits 21 to 25 that name the loaded register, and MTC2 or CTC2, whose bits there are 4 and 6, behind a load of register 4 or 6.
Extended 2026-12-25: new.
Sure: 8 units, 26 logs.
Noticed by: a game's frame time; code that loads t0 to t7 right in front of a command.
psx-spx: rule 2 as here. Nothing on the others.
Evidence: gtwait1, 2, 3, 4, 5, 6 (7001 ×6, 9001 ×6); pair-ext (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); warm-blocks (7001 ×2, 9001 ×2).

### 66. Reading IRGB or ORGB costs more

**MFC2 or SWC2 of IRGB or ORGB waits one cycle longer than a read of another register does when a command is running, and costs two cycles more when none is.** Exactly: in the cycle it first gets to MEM, the GTE counts as busy for one cycle more than it is, or, if it is idle, up to the next but one. The skipped cycle of finding 49 isn't granted.

As rule 1 of finding 65 has it: if the read is in MEM for the first time in cycle a, it leaves no sooner than in cycle max(t + N + 1, a + 1) + 1. Of the 696 programs in the tests `ig2_1` to `ig2_3` and `ig3_1` to `ig3_5`, 696 are exact with the rule on each console; without it 312. They read both registers with both instructions, behind nothing, behind other GTE instructions and a load, and two in a row. The rule was in our notes on these tests before this program existed, so this shows that it fits, not that it was foretold. In the logs of `gql`, `gwi`, `gwo`, `llwait` and `sxwait`, which weren't made for it, all 3,792 numbers of 3,792 are exact with it, and 3,372 without.
Extended 2026-12-25: new.
Sure: 4 units, 26 logs, warm code only. For the cold column of the `ig2` and `ig3` programs see finding 68.
Noticed by: code that packs colours with ORGB.
psx-spx: nocash's text alone: it "will add an extra clock cycle (if a GTE command is busy)". It does so with an idle GTE too, and then it is two. The dev text has nothing on it.
Evidence: ig2_1 (7001 ×1, 7502 ×1); ig2_2 (7001 ×1, 7502 ×1); ig2_3 (7001 ×1, 7502 ×1); ig3_1 (7001 ×1, 7502 ×1); ig3_2 (7001 ×1, 7502 ×1); ig3_3 (7001 ×1, 7502 ×1); ig3_4 (7001 ×1, 7502 ×1); ig3_5 (7001 ×1, 7502 ×1); gql, gwi, gwo, llwait, sxwait (5501 #3 ×3, 7001 ×5, 9001 ×2).
Left out: ig2_1 7001 ×1, 7502 ×1 (second runs, the same numbers); ig2_2 7001 ×1, 7502 ×1 (second runs, the same numbers); ig2_3 7001 ×1, 7502 ×1 (second runs, the same numbers).

### 10. LWC2 from RAM is a load that nothing runs beside

**LWC2 from RAM costs about six cycles whatever stands behind it, because the CPU goes no further until the word is in the GTE. From the scratchpad it costs nothing extra.**

`cpu-extras`, cycles above no-ops, in loops: eight `lwc2` in a row cost 6.15 each, eight `lw` 5.02; from the scratchpad both cost 0. One `lwc2` with K independent instructions behind it, K = 0 to 6, always costs between 6.05 and 6.12, where a `lw` gets cheaper with each (finding 2 of [the CPU chapter](cpu.md)).
The hundredths are the refresh. As a rule: behind an LWC2 from RAM no instruction leaves MEM before `e` + 1, whatever registers it names. Rule 4 of the CPU chapter's finding 53, that nothing leaves MEM at `e` and in the cycle after it, holds here too, with its exception: in cached code the instruction right behind the LWC2 has always come far enough by then, so that everything goes on at `e` + 1. Without this rule only 410 of 538 numbers of `warm-blocks` are exact, with it 532.
It starts on the bus by the same rules as `lw`, in cold code too. The rule holds for LWC2 from the BIOS ROM as well: with 26 cycles for the read it gives 16 of `io-lwc2b`'s 16 times that have no store in front (the 26 is fitted on `lw`'s rows there). Behind stores a ROM read, `lw`'s too, starts later, and for that we have no rule.

**Three tests that had no part in making the rule** ask for it: `io-lwc2`, `lwc2-chain` and `io-lwc2b` put none to six stores to an on-chip register in front of short rows of LWC2 and LW from RAM, some with a no-op or a store among them, on three consoles. Of their rows with an LWC2 we take the shortest time of each cell, since the refresh lies over the longer ones:

| Test | Numbers | Exact | Without the rule |
|---|---|---|---|
| `io-lwc2` | 160 | 160 | 44 |
| `lwc2-chain` | 368 | 368 | 64 |
| `io-lwc2b`, RAM only | 224 | 224 | 28 |

Corrected 2026-12-25: the first text called it a load "with no shadow", which is right, and gave no rule.
Sure: 11 units, 51 logs.
Noticed by: games load vertices with it: three words a triangle and more.
psx-spx: gives no time for it.
Evidence: cpu-extras (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); warm-blocks (7001 ×2, 9001 ×2); io-lwc2 (1001 ×1, 7001 ×1, 9001 ×1); io-lwc2b (1001 ×1, 7001 ×1, 9001 ×1); lwc2-chain (1001 ×1, 7001 ×1, 9001 ×1).

### 67. Commands in code that isn't in the cache

**A command's count starts late if the instruction behind it isn't in the cache; and an instruction that waits for the GTE while a line comes in is let go late.** Two rules, to be added to finding 54 of [the CPU chapter](cpu.md):

1. **A command whose next instruction isn't in the cache** when the command leaves MEM starts its N cycles 2 cycles after that instruction is fetched: rule 1 of finding 65 with t = that cycle + 2. Multiply does the same.
2. **An instruction that waits in MEM for the GTE** when the last word of a line arrives leaves no sooner than 3 cycles after that cycle, even if the command is done by then; 4, if that cycle was the first in which it was held. It counts as waiting up to and including the cycle in which the GTE would let it go.

What each is worth: numbers that are exact in a log, with both rules, and with one left out. Every log of a test gives the same.

| Test | Numbers | Both rules | Without 1 | Without 2 |
|---|---|---|---|---|
| `pair-cdep` | 42,875 | 42,865 | 42,419 | 42,616 |
| `cold-fresh` | 572 | 552 | 530 | 540 |
| `gteabl1` | 200 | 200 | 194 | 184 |
| `lc2mix` | 328 | 328 | 292 | 328 |
| `lc2seg` | 240 | 240 | 176 | 240 |
| `lc2store` | 200 | 200 | 140 | 200 |
| `gtebr` | 960 | 952 | 802 | 878 |

Both were made on `pair-cdep`. The 4 of rule 2 was found later, on `gtecold3`. Without it `pair-cdep` has 42,809 exact numbers.
Extended 2026-12-25: new.
Sure: 9 units, 22 logs.
Noticed by: code that runs once a frame, and code larger than the cache.
psx-spx: nothing on this.
Evidence: pair-cdep (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); cold-fresh (7001 ×1, 9001 ×1); gteabl1 (7001 ×1, 7501 #2 ×1); lc2mix (7001 ×1, 7501 #2 ×1); lc2seg (7001 ×1, 7501 #2 ×1); lc2store (7001 ×1, 7501 #2 ×1); gtebr (7001 ×1, 9001 ×1).

### 68. How far these rules go

**On code from the cache the rules give 651 of 652 random programs with GTE instructions to the cycle, and all 1,896 programs of five tests made for other questions. The rules were made on other tests; only four of the random programs had a part in one of them.** From an empty cache it is 629 and 1,797.

`gtetime.js` is the program: the CPU chapter's `cputime.js` with the rules of findings 10 and 64 to 67. The refresh is left out. The tables count the SCPH-7001's logs; the other consoles' stand below them.

Tests the rules were made on:

| Test | Numbers | Exact | Off by, cycles |
|---|---|---|---|
| pairs of 16 instructions, one a GTE or COP0 move, a command, LWC2 or SWC2, warm | 42,875 | 42,865 | -1 |
| the same, cold | 42,875 | 42,865 | -2 to -1 |
| CFC2, CTC2 or MTC0 beside 15 others, warm | 21,315 | 21,284 | 1 |
| the same, cold | 21,315 | 21,266 | 1 |

Every one of the ten logs of each, from seven units, gives the same count.
Tests of which one rule was made, in the order we came to them:

| Test | Numbers | Exact | Before the rule |
|---|---|---|---|
| `gtwait1` to `gtwait6`, warm; gave rule 4's bits 16 to 20 | 690 | 690 | 480 |
| `ig2_1` to `ig3_5`, warm, first runs; the rule comes from our earlier notes on these same tests | 696 | 696 | 312 |
| `gtecold1` to `gtecold4`, cold; gave the 4 of rule 2 in finding 67 | 1,152 | 1,151 | 1,146 |

**Tests they were not made on,** all scored after the rules stood. Two things changed after the first score. The program took over a rule that the CPU chapter had found meanwhile (a scratchpad load ends the wait for a load), and four programs of `c022` show that a move does the same, so those four aren't unseen any more. And a slip was mended: it had let IRGB reads in cold code go a cycle early, against finding 67's own words. Before, the random programs stood at 646 and 620; no other row changed. Later a reader's own program, made from this page's sentences alone, had one random program more in each of the two warm tables, and six more in `gtwait`'s cold ones. Its writer had followed the sentences and `gtetime.js` hadn't, in two places: the host's last Timer 2 read waits for a store to Timer 0, which lies in the same 64 bytes; and a command that names the loaded register counts as its reader in rule 9 of finding 54 too. Now both programs give the same numbers.

| Test | Numbers | Exact, warm | Off by | Exact, cold | Off by |
|---|---|---|---|---|---|
| random programs: batches `c001` to `c092` | 652 | 651 | 2 | 629 | 1 - 2 |
| `gql`, `gwi`, `gwo`, `llwait`, `sxwait` | 1,896 | 1,896 | - | 1,797 | -1 to 4 |
| `gteabl1` | 200 | 200 | - | 200 | - |
| `lc2mix`, `lc2seg`, `lc2store` | 768 | 768 | - | 768 | - |
| `gtebr` | 960 | 960 | - | 952 | 1 |
| `gtw3` to `gtw7` | 578 | 578 | - | 578 | - |

| Test (blocks with GTE or COP0 words) | Blocks | with a wrong number | Numbers | Exact | Off by |
|---|---|---|---|---|---|
| `warm-blocks`: random blocks | 120 | 1 | 538 | 532 | 6 |
| `cold-fresh`: random blocks | 124 | 4 | 572 | 552 | -1 |
| `cold-behind`: what stands behind a load | 180 | 0 | 720 | 720 | - |
| `cold-ties`: blocks picked because models had failed on them | 19 | 4 | 76 | 64 | -9 to 8 |
| `j9lad`: ladders of cut-down blocks | 109 | 10 | 436 | 400 | -9 to 8 |

**The same on the other consoles.** All their logs of these tests together, each number counted once for each log:

| Test | Numbers | Exact, warm |
|---|---|---|
| `gtwait1` to `gtwait6` | 690 | 690 |
| `ig2_1` to `ig3_5` | 960 | 960 |
| `gtecold1` to `gtecold4` | 1,152 | 1,152 |
| random programs | 219 | 219 |
| `gql`, `gwi`, `gwo`, `llwait`, `sxwait` | 1,896 | 1,896 |
| `gteabl1` | 200 | 200 |
| `lc2mix`, `lc2seg`, `lc2store` | 768 | 768 |
| `gtebr` | 960 | 960 |
| `gtw3` to `gtw7` | 1,124 | 1,124 |

| Test | Numbers | Exact, cold |
|---|---|---|
| `gtecold1` to `gtecold4` | 1,152 | 1,151 |
| random programs | 219 | 209 |
| `gql`, `gwi`, `gwo`, `llwait`, `sxwait` | 1,896 | 1,797 |
| `gteabl1` | 200 | 200 |
| `lc2mix`, `lc2seg`, `lc2store` | 768 | 768 |
| `gtebr` | 960 | 952 |
| `gtw3` to `gtw7` | 1,124 | 1,124 |

- **The random programs** were drawn by a program and many then cut down step by step, so a batch holds families of near relatives: this isn't 652 independent draws. Scored are those with a GTE instruction and without a branch, jump, multiply, divide or COP0 move, and with no access outside RAM, the scratchpad, I_STAT, I_MASK and the timers; the rest needs a CPU that computes values.
- **`ig2_1` to `ig2_3` were run twice** on each console, with the same numbers; the table of the other consoles counts both. 
- **`gtwait` and `ig2`, `ig3` from an empty cache** aren't in the tables. Their host starts without waiting for a refresh to pass, and nearly all their cold numbers are 3 higher than the rules'. It looks as if a refresh falls into the first cycles each time. If nothing can start on the RAM until 7 cycles after the host's first Timer 2 read did, the rules give 1,920 of the 1,920 `ig` numbers in all logs, and 629 of 690 of `gtwait` on each console. The 7 was chosen on these very logs.
- **We let a load through KSEG1 wait for every store before it, not only for those to its own 64 bytes; that is likely, not settled:** of `gtwait`'s 690 cold times, each of a program with a load through KSEG1, 629 are exact with it and 567 without (with a refresh at the start that was fitted on these same logs), the CPU chapter's `next-rules` agrees in 20 of the 22 lines where the two forms part, and there it stands under [Open](cpu.md#open), since rule 10 of its finding 53 has it only for reads of on-chip registers behind stores to such registers. psx-spx has the wider form. The 61 that still fail all begin with four stores through KSEG1, and nearly all share one thing: the load comes one cycle before the block starts that it has to wait for, while a missed line waits. If the line went first there, 683 would be exact. But that is fitted on `gtwait4` alone, and no other test here has the case: with it the random programs stay at 629, the five tests of `gql` and its like at 1,797 and `gtebr` at 952. So it isn't in the rules (see Open).
- **`gtw3` to `gtw7`** hold no claim here by themselves: the repository has these programs only as built, in `generated/program-only/`.
- **What still fails** in cold code: in `llwait` and `sxwait` a command that waits for another command, with a line's last word on its way, comes out up to 4 cycles wrong. In `gtebr` it is the programs with a RAM load, two or three instructions, NCLIP, RTPT and CFC2, off by one.
- **What these programs never contain:** the refresh, GTE code run uncached, LWC2 from the CD, the SPU or the BIOS ROM, DMA, an interrupt. (For the BIOS ROM see finding 10.)
Extended 2026-12-25: new.
Sure: 11 units, 194 logs.
Noticed by: anybody who wants to check an emulator's GTE timing: the programs' words are in `gte/cases.json`, the consoles' times in the logs.
psx-spx: has no rules of this kind.
Evidence: c001, 002, 003, 004, 005, 006, 015, 016, 018, 019, 020, 021, 022, 024, 035, 036, 037, 038, 039, 040, 041, 044, 045, 055, 056, 057, 058, 059, 060, 061, 062, 072, 073, 074, 075, 076, 077, 080, 083, 084, 092 (7001 ×41, 7501 #2 ×12); gql, gwi, gwo, llwait, sxwait (5501 #3 ×3, 7001 ×5, 9001 ×2); gtwait1, 2, 3, 4, 5, 6 (7001 ×6, 9001 ×6); gtecold1, 2, 3, 4 (7001 ×4, 7501 #2 ×4); ig2_1, 2, 3, ig3_1, ig3_2, ig3_3, ig3_4, ig3_5 (7001 ×11, 7502 ×11); gtw3-a000, gtw3-a064, gtw4-a000, gtw4-a064, gtw5, gtw6-a000, gtw6-a064, gtw7-a000, gtw7-a064 (5501 #2 ×7, 7001 ×9, 7501 #2 ×4, 7502 ×7); gteabl1 (7001 ×1, 7501 #2 ×1); lc2mix (7001 ×1, 7501 #2 ×1); lc2seg (7001 ×1, 7501 #2 ×1); lc2store (7001 ×1, 7501 #2 ×1); gtebr (7001 ×1, 9001 ×1); pair-dep (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-cdep (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-ext (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-cext (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); warm-blocks (7001 ×2, 9001 ×2); cold-fresh (7001 ×1, 9001 ×1); cold-behind (7001 ×1, 9001 ×1); cold-ties (7001 ×1, 9001 ×1); j9lad (7001 ×1, 9001 ×1).

## Registers and time

### 52. A register written is there two instructions later, one if the code isn't cached

**MTC2, CTC2 or LWC2, N no-ops, then MFC2, CFC2 or SWC2 of the same register: from the cache the new value is read from N = 2 on, for all 20 registers we tried; through KSEG1 from N = 1, for all but FLAG, which needs 2 there too. It is so on every console.** The read doesn't wait; with too few instructions between it gets the old value.

- `gte-write-delay`, MTC2 and CTC2: VXY0, VZ0, RGBC, OTZ, IR0, SXY0, SZ0, RGB0, MAC0, LZCS, R11R12, TRX, L11L12, RFC, OFX, H, ZSF3 and FLAG. In all logs 19 of 19 cached rows read old, old, new, and 18 of 19 uncached ones old, new. (LZCS has two rows, and is read through LZCR in one of them.)
- **FLAG** is the uncached row that differs: it needs N = 2 there too.
- `gte-lwc2-delay`, four consoles: LWC2 from RAM and from the scratchpad do as MTC2, and SWC2 reads as MFC2 does, for 12 data registers, IR1 and VZ1 among them: 72 of 72 rows alike.
- **Time counts as well as instructions:** one load from I_STAT in the place of the no-ops is enough, for every register but FLAG.

Not tried: the other registers. IR1 to IR3 behind a write to IRGB take longer, finding 46; how a command sees a write is findings 47 and 48.
Corrected 2026-12-25: on eight units now, not on one SCPH-5501. The first text said "for every register"; 20 were tried.
Sure: 8 units, 15 logs.
Noticed by: code that reads LZCR right behind LZCS: it gets the last number's count.
psx-spx: nocash's text has "a delay of 2 instructions, for any GTE commands or operations accessing that register. Any? That's wrong!" The dev text says for reads what stands here.
Evidence: gte-write-delay (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1); gte-lwc2-delay (1001 ×1, 5501 #2 ×1, 7001 ×1, 9001 ×1).

### 69. One instruction between is enough if the next fetch misses

**With N = 1 the read gets the new value all the same if the instruction right behind the read isn't in the cache.** It seems that the missed fetch holds the read back and the write arrives meanwhile. FLAG alone stays old.

- `gte-write-cold` puts the write at each word of a line, code not cached. With the write at word 1 and N = 1 the read is the line's last word: new, for all four registers, three kinds of write and two of read. At words 0, 2 and 3 it is old; at word 2 the missed fetch lies between the write and the read, and that doesn't help.
New at once at N = 1 are 24 of the 24 rows with word 1. The other 72 need N = 2: 72 of them.
- `gte-write-slot` has the read in the delay slot of a branch whose target isn't cached: new at every place of the read, for VZ0, RGBC, LZCS, R11 and H. With the target cached it is old. FLAG is old either way.

Extended 2026-12-25: new.
Sure: 4 units, 8 logs.
Noticed by: a program with one instruction too few can work or fail by where the linker puts it.
psx-spx: "Uncached NOPs count for more" (dev text); not this case.
Evidence: gte-write-cold (1001 ×1, 5501 #2 ×1, 7001 ×1, 9001 ×1); gte-write-slot (1001 ×1, 5501 #2 ×1, 7001 ×1, 9001 ×1).

### 46. IRGB reaches IR1 and IR2 an instruction later than IR3

**After a write to IRGB, from the cache, IR1 and IR2 read new from N = 3 on, IR3 from N = 2. Uncached, all three from N = 1.** Same numbers in every log.

N is the first number of no-ops with the new value:

| Written, then read | Cached | Uncached |
|---|---|---|
| IRGB, IR1 | 3 | 1 |
| IRGB, IR2 | 3 | 1 |
| IRGB, IR3 | 2 | 1 |
| IRGB, ORGB | 2, at N = 1 red and green new, blue old | 2, the same |
| IR1, ORGB | 1 | 1 |
| IR3, ORGB | 2 | 2 |

A write to IR1 behind one to IRGB wins at every N. LWC2 to IRGB and SWC2 of the IRs do the same (`gte-write-sib`).
`gte-irgb`'s first pass over the code reads IR3 new at N = 1 already. That pass runs from an empty cache: finding 69.
Corrected 2026-12-25: the numbers stand; the first text counted "from the fourth following instruction", which is the same.
Sure: 11 units, 42 logs.
Noticed by: colour code that unpacks with IRGB.
psx-spx: as here ("from IR3 after two NOPs, and from IR1,IR2 after three NOPs"). Sony's notes say two for all three.
Evidence: gte-irgb (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); gte-write-sib (1001 ×1, 5501 #2 ×1, 7001 ×1, 9001 ×1).

### 47. A command right behind a write takes the old value

**From the cache SQR squares the old IR1 with N = 0 or 1 no-ops behind MTC2 to IR1, and the new one from N = 2; behind MTC2 to IRGB the new one from N = 3. So it needs as many instructions as MFC2 does (findings 46 and 52).** This was measured for SQR and IR1 alone. psx-spx's dev text has a table for all commands, and there many registers need fewer, or none.

`gte-sqr-align` has the write at each word of its line. Its table, from an empty cache and from a full one:

| N | IRGB, cold, word 0 1 2 3 | IR1, cold, word 0 1 2 3 | both, warm |
|---|---|---|---|
| 0 | old old old old | old old old old | old |
| 1 | old new old old | old new old old | old |
| 2 | new new old old | new | IR1 new, IRGB old |
| 3 | new | new | new |
IR1's early new at word 1 is finding 69 again: there the missed fetch comes right behind the command. IRGB's two at word 1 don't follow from any rule here.

Corrected 2026-12-25: the first text's title spoke of "a GTE command" and of all three IRs. It is one command and one register.
Sure: 11 units, 20 logs.
Noticed by: hand-written code that starts a command one instruction early.
psx-spx: the dev text's table has "SQR: IR1 2 instructions, IR2 1".
Evidence: gte-sqr-align (1000 ×3, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

### 70. A command between the write and the read hides the delay

**Write a register, run a command that doesn't touch it, read the register: the new value is there, with no no-op at all.** The read waits for the command, and the write has long arrived.

`gte-write-sib` does it with NCLIP and ten pairs of a write and a read, IRGB to IR1 among them; in one the reader is the command SQR. In it 38 of its 39 rows with NCLIP between are new at once, cached and uncached. The one other row writes FLAG with CTC2. A command writes FLAG itself, and so it is a race: uncached the CTC2's value is read each time, cached it is read with no no-op between command and read, and the command's own FLAG with one or more.
Extended 2026-12-25: new.
Sure: 4 units, 4 logs.
Noticed by: emulators that count instructions and forget that a waiting one lets the write pass.
psx-spx: nothing on this.
Evidence: gte-write-sib (1001 ×1, 5501 #2 ×1, 7001 ×1, 9001 ×1).

### 48. When a running command reads its registers

**A command takes no copy of its inputs. It reads each register when it needs it, some near its end, and a MTC2 or CTC2 that comes before the last read changes the result.** We measured 27 pairs of command and register. The table gives for 20 of them the smallest number of cached no-ops between the command and the write at which the result no longer changes. **Each number is a lower limit:** the last read may come later where our numbers couldn't show it.

| Command and register | No-ops, all but the SCPH-1000 | SCPH-1000 |
|---|---|---|
| RTPS: H | 5 | 5 |
| RTPS: OFX | 5 | 5 |
| RTPS: DQB | 8 | 8 |
| RTPS: DQA | 9 | 9 |
| RTPT: VXY1 | 8 | 8 |
| RTPT: VXY2 | 10 | 10 |
| RTPT: RT13 and RT21 | 9 | 9 |
| RTPT: RT22 and RT23 | 11 | 11 |
| RTPT: TRY | 9 | 9 |
| RTPT: H | 11 | 11 |
| RTPT: DQA | 17 | 17 |
| NCT: VZ0 | 2 | 2 |
| NCT: VZ1 | 6 | 6 |
| NCT: VXY2 | 8 | 8 |
| NCT: VZ2 | 11 | 11 |
| NCCT: RGBC | 32 | 32 |
| DCPL: IR1 | 2 | 1 |
| DPCT: IR0 | 11 | 11 |
| DPCS: IR0 | 2 | 2 |
| INTPL: IR0 | 2 | 2 |

DPCT's three colours are finding 71. NCDT's RGBC and RFC still change the result with 32 no-ops, the test's last. Two pairs more, RTPS with VZ0 and NCT with VXY0, show 0.
**Why it is a lower limit.** The test's matrices are 1.0 on the diagonal and 0 elsewhere. A register that a command multiplies by 0 can change without a trace. psx-spx's dev text has the whole table, from a test without zeros, and is higher for four of our pairs: RTPS with VZ0 2 (ours 0), NCT with VXY0 1 (0) and with VXY2 10 (8), NCCT with RGBC 33, and 35 for its top byte (32). In all the others it has our numbers. **Take the dev text's table.** We have no log of its test and couldn't check it.
**Our one SCPH-1000** reads DCPL's IR1 one cycle sooner, and DPCT's colours too (finding 71), in each of its three logs. No other unit does. By the CPU's version number, PRID, this fits "goes with CPU version 0": the SCPH-1000 answers 0, both SCPH-1001 answer 1 and every newer console that was asked 2 (finding Y1 of [the system chapter](system.md)). That is one unit with version 0; a second was never tried. The two SCPH-1001 show only that version 1 doesn't do it. The dev text says that its SCPH-1000 has the same numbers as three later consoles.
Corrected 2026-12-25: the first text called these the last cycles at which an input is still picked up. For four they aren't, see above. It also gave the SCPH-1000 the others' numbers.
Sure: 12 units, 56 logs.
Noticed by: games that load the next vertex while the last one is being computed.
psx-spx: nocash's text has nothing on it. The dev text's page "GTE Pipeline Timings" is the best source there is.
Evidence: gte-latch-cached (1000 ×3, 1001 ×6, 1001 #2 ×1, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### 71. DPCT reads the three colours at three times, and which first depends on the ring

**DPCT is done with one of RGB0, RGB1 and RGB2 after 5 no-ops, with the next after 9 and with the last after 14. Which is which isn't the same in every run: it depends on how many colours were pushed before.** The order is always one of three, each the last one moved on by one place.

| RGB0, RGB1, RGB2 | Logs |
|---|---|
| 5, 9, 14 | 10 |
| 9, 14, 5 | 40 |
| 14, 5, 9 | 3 |

This fits finding 62: the colour queue is a ring of three fixed places, and DPCT walks round the places, whatever their names are at the moment. The last place it reads is then 2Ch's and the last two are 2Bh's. On our one SCPH-1000 it is 4, 8 and 13, each one cycle sooner, and its three logs have the three orders 8, 13, 4; 13, 4, 8 and 4, 8, 13: the same ring. It fits "goes with CPU version 0", with one unit of that version (finding 48).
Corrected 2026-12-25: the first text said "in an order that changes from run to run". It is one of three orders, and the ring says which.
Sure: 12 units, 56 logs. That it is the same ring as finding 62's is a conclusion; no test shows both in one run.
Noticed by: code that writes RGB0 to RGB2 for the next DPCT while one runs.
psx-spx: the dev text says the same, and that NCLIP reads the SXY queue in this way too. We haven't measured NCLIP.
Evidence: gte-latch-cached (1000 ×3, 1001 ×6, 1001 #2 ×1, 5000 ×7, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1).

### 72. A write right behind a command, with a read right behind the write, comes too late for the command

**`command; ctc2; mfc2`, from the cache: the running command doesn't see the write, though it hasn't read that register yet. With one no-op between the two it does.** The reason seems to be the CPU, not the GTE: the instruction that waits stops the write one stage behind it, until the command is done.

`gte-hold` writes H right behind RTPS, then K no-ops, then an instruction that waits. RTPS alone reads H until 5 no-ops later (finding 48).

| What waits | K = 0 | K = 1 to 4 |
|---|---|---|
| MFC2 | the old H counts | the new H |
| SWC2 | old | new |
| the command SQR | old | new |
| CFC2 | old | new, but for K = 2; see below |
| nothing | new | |

Uncached, the write never reaches RTPS in time, K = 0 included, and also not with nothing behind it.
**CFC2's row** reads A B A B B: old at K = 2 as well, in every log. That isn't CFC2's doing. In the .exe the probe for K = 2 lies on the same cache lines as the routine that sets the scene, so it alone ran cold every time.
Extended 2026-12-25: new.
Sure: 11 units, 38 logs.
Noticed by: **Viva Soccer** (SLUS-00953). The test's source quotes its sprite scaler: `ctc2 v0,H; nop; nop; RTPS; ctc2 v1,H; mfc2 t4,MAC0`. If RTPS sees the second H, every player is drawn twice as wide.
psx-spx: nothing on this.
Evidence: gte-hold (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

## Open

- **The codes 31h to 3Ah.** They look like RTPT cut short, and they change with what ran before (finding 60). We have no rule for them, nor for any other undocumented code but 00h, 04h, 05h, 0Bh, 0Fh, 1Ah, 2Bh, 2Ch, 3Bh and 3Ch. `gte-undef2`, `gte-undef2b` and `gte-undef7` to `gte-undef11` have the numbers to find one.
- **Where 07h and 08h get MAC0's leftover** (finding 60).
- **The SCPH-1000's GTE** (findings 48, 59, 63): one unit, and the dev text says otherwise. It does the same in each of three runs, two of them six weeks after the first, so it isn't a bad run. It fits CPU version 0 (PRID), of which we have only this unit; `gte-undef` and `gte-latch-cached` on a second one would tell. What its codes 05h, 0Ah, 0Bh, 2Fh and 3Ch put into MAC0 is open too; in all but 05h it changes from run to run.
- **H = SZ3 * 2 with SZ3 above 0** (finding 55): overflow or not? A test with a few such pairs would tell, and could go through all 257 places of the table as well.
- **An interrupt on a command.** psx-spx says that the CPU then runs the command although EPC points at it, so a handler that returns there runs it twice. We have no log. A test would place the interrupt on each instruction of a row with one command in it, and print EPC and how often the command ran, with and without the handler's skip.
- **When a command writes its results.** An MTC2 into a register that the running command will write later: does the command's number win? The dev text says that it can, and gives the times for IR1 to IR3. None of our public tests asks it.
- **The last reads our numbers can't show** (finding 48). The same test with no zero in the matrices.
- **Every command's inputs behind a write** (finding 47): ours is SQR alone.
- **Waiting in cold code near the end of a line** (finding 68): `llwait` and `sxwait` have 99 numbers that the rules get wrong, by up to 4 cycles.
- **LWC2 from other places:** the CD, the SPU. SWC2 to them. From the BIOS ROM behind stores: `io-lwc2b` has rows of it, and `lw` starts late there as well.
- **A load through KSEG1 that waits for a store whose block starts in the next cycle, with a missed line waiting too** (finding 68): does the line go first? `gtwait4` says so; no other test has the case.

Tests on this chapter's subject with public logs that no finding uses: `gte-undef7` to `gte-undef11`, which ask what the undocumented codes find left over, 31h's above all, and haven't been worked out for this page; and `lwc2grid` in several parts, whose programs exist in more than one build, so that we can't say for each log which one ran.

## What cost us the most time

**A timing test whose header says "warm" and which is cold.** `fuzz-gte`'s header promises times from the cache. They gave RTPS 20 cycles and NCLIP 14, which fits no table of lengths. The timed code and the routine that loads the registers share cache lines, which only the .exe shows (finding 64). An odd cell of `gte-hold` was the same thing (finding 72).

**Codes that "give random results".** The undocumented codes changed from run to run, hundreds of the 672 programs on one console, which looks like noise. Each works on what the command before it left. With that command fixed, 35 of 40 repeat (finding 60).

**An order that changed.** DPCT read its colours at 5, 9, 14 in one log, 14, 5, 9 in the next. We wrote "in an order that changes from run to run". It's a ring, and the code 2Ch, which works on one fixed place of it, showed that (findings 62 and 71).

**Zeros in the test's matrix.** `gte-latch-cached` changes a register while a command runs and looks whether the result moves. Where the matrix has a 0, nothing moves, and the test calls the register read already. We had printed those numbers as the last cycle at which an input counts (finding 48).

**A command that waited for nothing we could see.** CDP behind `lw t0` waited, and most other commands in its place didn't. The bits 16 to 20 of the word are what the CPU compares, and in CDP's word they say t0 (finding 65).

## Against other emulators

What two emulators do differently from the consoles, read in their source, **by reading, not run**. Only points that stand in one place of the source and that software could notice. Both have finding 64's lengths.


### PCSX-Redux

**Commit bcf5b3ea403926dd17688ab152bd28d552cd4efc, `src/core/r3000a.h` and `psxinterpreter.cc`.** What differs:

| Where | What it does | Consoles |
|---|---|---|
| the command table, `gteLatency` | the codes 00h and 1Ah do nothing and take no time, like the other 40 | finding 59: RTPS in 16 cycles (not on our SCPH-1000), DCPL in 8 |
| `gteStall` | waits for the last single cycle too | finding 49: that one is skipped |
| `gteStall` | one wait for every register | finding 66: IRGB and ORGB cost more |

### DuckStation

**Commit b09d761f37907686ed7598c05eefd361e4cc29f0, `src/core/gte.cpp`, `cpu_core.cpp` and `cpu_core_private.h`.** It has 00h, 1Ah and the skipped last cycle. What differs:

| Where | What it does | Consoles |
|---|---|---|
| `Execute_Unimplemented` | the other 40 codes do nothing and take no time | findings 60 to 62 |
| `mtc2`, `ctc2`, `lwc2` | the new value is there for the next instruction | finding 52: two instructions later, and before that a read gets the old one |
| `GTE::ExecuteInstruction` | a command takes all its inputs at once when it starts | findings 48 and 71: a write behind it can still change the result |
| `StallUntilGTEComplete` | one wait for every register | finding 66: IRGB and ORGB cost more |

