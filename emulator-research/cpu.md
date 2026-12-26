# The CPU and its bus

The PlayStation's R3000A as software sees it: what an instruction costs, the wait behind a load, multiply and divide, the instruction cache, the store queue, main RAM and its refresh, the slow regions, uncached code, exceptions, and the differences between the models. Everything here was measured on real consoles with test programs. The [GTE](gte.md), [DMA](dma.md) and the [timers](time.md) have chapters of their own.

Each finding names its tests (`hwtests/<name>`; those that start with `cpu_` are from [ps1-tests](https://github.com/JaCzekanski/ps1-tests) by Jakub Czekański) and its logs (`consoles/<model>/<session>/<name>-...txt`). Findings 1 to 52 keep the numbers they had on 2026-11-19; those that belong to another chapter are listed under "Moved to other chapters", with a link to their first text. Findings from 53 on are new. A line that starts with "Corrected" or "Extended" says what changed against the old page. A line "Left out" names public logs of the same test that a finding does not use, and why.

`cpu.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `node check.js cpu` opens the logs again and checks every number. Small programs in the folder `cpu/` hold the rules as code: `cputime.js` (findings 53 and 54), `textrules.js` (the same rules, programmed again from the page's sentences to see whether they are enough), `unctime.js` (55), `slowbus.js` (59), `fuzzcpu.js` (56), `store7.js` (67), and `programs.js`, `blocks.js`, `stores.js`, `wider.js` and `coldret.js`, which run them against the logs.

**Who checked what.** An AI wrote this chapter from the logs. A second AI read it against the logs and found a wrong, overstated or unclear sentence or rule in 21 of the 54 findings. After those were changed, three more AIs, none of which had seen any of the work, shared the 54 findings and worked each one out again with their own programs. They found a real fault in 24: findings 1, 3, 14, 15, 16, 19, 21, 23, 24, 26, 27, 29, 30, 32, 34, 37, 39, 53, 54, 55, 60, 62, 63 and 64. Most were again a true number with a sentence that says too much about it. In a few the rule itself was wrong or missing: how long a store keeps its place in the queue (16, 53), the delay slot of a jump into a cold line (54), what stands in the upper half of a 16-bit register (32), and how many instructions run behind an unmasking store (63). All of it was changed, and the three read the changes to their own findings. In nine something was left: 18, 23, 27, 31, 32, 34, 53, 54 and 63. The rest they signed. After the last changes to 53 and 54 a reader built both once more from the words alone: the words held, and the program had two slips, which are mended. The last changes to the other seven, and to 53 since then, a reader has signed as well. Only the writer has counted two things: the results of the `mdec-phgate` tests in 53, and the places under Open where two programs are wrong alike. One test, `next-rules`, was read only when the program of 53 and 54 was fixed: 1,206 of 1,356 numbers. `full-queue` and `three-rules` ran before the last changes to that program (each finding says what they gave then; those two sentences are the newest). No human has checked the numbers one by one. `check.js` does that by machine, but it can't judge a sentence.

## What an emulator should do

1. **Let a load run beside the code.** It costs one cycle until something needs the bus, the register, or the read's end. A flat price a load is wrong in both directions. (2, 53)
2. **Read lengths on the bus:** 4 cycles for a register on the CPU's chip, 6 for main RAM, 19 for an SPU register. (53)
3. **Two cycles stand at a read's end,** for every instruction but the one right behind the load. (53)
4. **A write to the loaded register waits like a read of it.** The check looks at the rs and rt fields, so a second load into the same register waits as well. (6, 57)
5. **The load delay slot reads the old value.** A write in the slot beats the load; so does a second load to the same register. (56)
6. **Store queue:** four places, and the store on the bus keeps its own if it had to wait: five in a row are free, the sixth waits. 6 cycles a store, 2 more for each further one in the same 1 KB of RAM. (16, 17, 53)
7. **Reads pass queued stores,** unless one of them lies in the same 64 bytes. (18)
8. **Multiply 7, 10 or 14 cycles, divide 37.** `mflo` one cycle early doesn't wait; a new multiply, `mtlo` or `mthi` doesn't wait either, it takes over. (7, 8)
9. **Fill a line from the word that missed to the line's end,** a word a cycle. The code runs on as its words arrive. A taken jump, inside the line too, waits for the line's end. Stores wait for the fill. (11, 12, 54, 58)
10. **Uncached code:** 6 cycles an instruction from RAM, 26 from the BIOS ROM. (33, 55, 62)
11. **Refresh** every 256 cycles, 5 cycles long, more when it cuts a run of stores. (22, 24)
12. **Slow regions:** take the time from the Delay/Size register, and let COM0 and COM2 lengthen only what follows the first bus cycle. (59)
13. **Bus errors** past each region's window, with EPC one to four instructions late in cached code. (36, 38, 60, 61)
14. **An interrupt that was already waiting comes 3 one-cycle instructions behind the store that unmasks it,** 1 to 4 when that store's line is being filled, as few as 1 with a load, a multiply or a jump there, more when RAM stores wait ahead of it. (36, 63)
15. **The upper half of a 32-bit read of I_MASK or a timer** is the last word read from RAM, or a store's, for the two instructions behind it. (32)


## Contents

- **What an emulator should do**
- **Conventions**
- **Cycle by cycle**
  - 1: Do the models differ?
  - 53: What warm code costs, as rules
  - 54: What cold code costs, as rules
  - 55: What uncached code costs
- **Loads, stores and registers**
  - 2: A load from RAM doesn't stall the CPU for its whole length
  - 3: Two RAM loads close together
  - 4: A load behind a store to the same word
  - 5: A store behind a load
  - 6: Writing the loaded register again
  - 57: The wait looks at register fields, not at meaning
  - 56: What a program computes around the load delay
  - 9: Partial words in RAM cost what words cost
- **Multiply and divide**
  - 7: How long they take
  - 8: Reading and replacing a result that isn't ready
- **The instruction cache and cold code**
  - 11: What a miss costs
  - 12: A jump out of a line that is still coming in
  - 58: Which words are valid after a miss
  - 13: Loads and stores in cold code
  - 14: FFFE0130h and the time of cold code
  - 15: RAM_SIZE bit 7
- **The store queue**
  - 16: How deep it is and how fast it drains
  - 17: Which stores belong together
  - 18: A read goes before stores that still wait
  - 19: On-chip reads behind RAM stores
  - 20: A read between two stores
  - 21: Stores to GP0 and to a timer
  - 67: A store in a load's delay slot, and a load into the same register behind it
- **The RAM's refresh**
  - 22: When it comes and what it costs a read
  - 23: An I_STAT read never waits for the refresh by itself
  - 24: What it costs a store
  - 25: When a refresh makes two stores cheaper
  - 26: In code that keeps the bus busy
- **Registers and slow regions**
  - 27: One load by region and width
  - 28: On-chip registers read alike
  - 29: An SPU register
  - 59: How long a slow region's read takes, by its Delay/Size register
  - 30: COM0 on the CD and the SPU
  - 31: ROM loads close together
  - 32: The upper half of a 32-bit read from a 16-bit register
- **Uncached code**
  - 33: A fetch from RAM through KSEG1
  - 34: Loads and stores in uncached code
  - 35: Two timer reads in uncached code
  - 62: Code in the BIOS ROM
- **Windows, bus errors and COP0**
  - 36: Where a bus error is taken
  - 37: CAUSE bits 28 and 29 at a bus error
  - 38: The BIOS ROM's window
  - 60: The expansion regions' windows
  - 61: RAM_SIZE's eight memory maps
  - 39: Running code from I_STAT and I_MASK
  - 66: Running code from other registers
  - 63: An interrupt that was waiting when it is unmasked
  - 64: COP0's registers
  - 50: The writable bits of SR
  - 65: The execution breakpoint sees every word
- **Open**
- **Moved to other chapters**
- **What cost us the most time**
- **Against other emulators**

## Conventions

- **Cycles** are CPU cycles (33.8688 MHz), read with Timer 2 on the system clock, interrupts off. Two such reads with nothing between them are 4 apart (6 with one to three no-ops between).
- **"Above no-ops"** is a loop's cost with the instruction less the same loop with a no-op in its place, per instance. An instruction that costs nothing more than any other reads 0. Loops of 100 turns also meet the refresh, which adds some hundredths.
- **k** is the distance behind a load: k = 1 is the instruction right behind it, the delay slot.
- **Warm:** the code is in the instruction cache. **Cold:** every line is a miss. **Uncached:** the code runs through KSEG1.
- **On-chip registers** are those on the CPU's own chip or answered as fast: I_STAT, I_MASK, the timers, DMA, GPUSTAT, the MDEC's status, the pads' and serial port's, RAM_SIZE. **Slow regions** are the CD controller, the SPU, the BIOS ROM and the expansion regions.
- **BIOS settings:** unless a finding says otherwise, FFFE0130h is 0001E988h, COM_DELAY 00031125h, the BIOS ROM's and Expansion 1's Delay/Size 0013243Fh, the SPU's 200931E1h, the CD's 00020843h, Expansion 2's 00070777h.
- **Units:** SCPH-1000, 1001, 5000, 5501, 7001, 7501, 7502 (PAL), 9001 and 101. "#2" and "#3" are further units of a model. RAM_SIZE is 0B80h on the SCPH-1000 and 1001 and 0B88h on the others.
- **"N of M"** behind a rule: M measured numbers were compared, N are exact to the cycle. **Held out** means the rule was made without them.
- **Many logs, one measurement.** On most tests here every console prints the same numbers. "11 units, 38 logs" then says that the units agree, not that a rule was found 38 times.
- "Sure" gives the number of units and logs. An evidence line lists logs as `model ×count`.


## Cycle by cycle

### 1. Do the models differ?

**No unit differs from another in what the CPU, its cache and its bus cost.** Eight grids of short programs and two sets of random programs were run on units of seven models. The table counts the lines of a log (numbers and headings), and in how many logs any of them differs from the SCPH-7001's.

| Test | Lines | Logs | Units | Logs with a difference |
|---|---|---|---|---|
| every pair of 16 instructions, warm | 9,216 | 10 | 7 | 2 |
| the same, cold | 9,216 | 10 | 7 | 0 |
| pairs of 15 others, warm | 9,216 | 10 | 7 | 0 |
| the same, cold | 9,216 | 10 | 7 | 0 |
| pairs that share registers, warm | 9,216 | 10 | 7 | 0 |
| the same, cold | 9,216 | 10 | 7 | 0 |
| uncached pairs | 9,216 | 10 | 7 | 0 |
| three memory accesses, cold | 2,112 | 10 | 7 | 0 |
| 4,096 random programs | 4,096 | 22 | 8 | 1 |
| the first 1,024 of them, stepwise | 1,024 | 19 | 8 | 0 |

The differences: two SCPH-5501 logs of `pair-warm` have up to 281 lines apart, and one SCPH-1000 log of `fuzz-cpu` has 1. The first are 1 to 5 cycles in either direction, all in pairs of stores. Both logs come from an earlier build of the test and equal each other. The second is a single cycle.
Explanation: the refresh falls elsewhere when a program starts at another moment or is built differently. The other logs of these tests are the same to the last cycle.
What does differ between models: the processor revision (finding 64), RAM_SIZE (finding 61), the BIOS, what a jump into I_STAT does on the SCPH-1000 (finding 39), and how long loads and stores take beside an upload on the SCPH-1000 and the first SCPH-1001 (finding D43 of [the DMA chapter](dma.md)). Both have an old CPU, the old GPU and the old sound chip, so the logs don't say which is behind it.
Extended 2026-12-25: the old page compared 83 test programs on seven models and found the same. SCPH-1000 and SCPH-101 were added, and the grids of November 2026. Corrected the same day: a draft had December.
Sure: 8 units, 121 logs.
Evidence: pair-warm (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-cold (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-ext (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-cext (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-dep (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-cdep (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-unc (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); tri-cold (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); fuzz-cpu (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×3, 101 ×6); fuzz-trail (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×6).

### 53. What warm code costs, as rules

**The rules below give 62,531 of 62,720 measured times of instruction pairs to the cycle, and 4,050 of 4,096 random programs of 16 instructions.** Code from the cache, no refresh. An instruction goes through four stages (fetch, register read, ALU, MEM), one cycle each. "In MEM" is the stage where it touches the bus.

1. **One instruction a cycle** leaves MEM, in order. A scratchpad access needs nothing more. While one is held in MEM, those behind it still move up into empty stages; when the stages are full nothing is fetched.
2. **A load hands its read to the bus and moves on.** From the cycle the read starts it holds the bus for 4 cycles (on-chip register), 6 (main RAM) or 19 (SPU register). `e` is the cycle behind the last of them. A Timer 2 read samples the counter 2 cycles after its start.
3. **A load or store, to the scratchpad too, waits in MEM until the read before it has ended (`e`).** Right behind the load it waits one cycle more if it, or the instruction behind it, names the loaded register.
4. **At `e` and the cycle after it nothing leaves MEM.** Exception: if the instruction right behind the load is still in the ALU stage or in MEM at `e`, neither it nor those behind it are held.
5. **A reader of the loaded register** leaves MEM at `e` + 2 if it is at k = 2, at `e` + 3 from k = 3 on (`e` + 2 again when the instruction at k = 1 had to wait). At k = 1 it reads the old value and doesn't wait. Register 0 never counts as loaded. Only the newest load is waited for. A scratchpad load counts as one: it ends the wait for the load before it.
6. **An instruction that writes the loaded register** waits as well: until `e` + 1 at k = 1, `e` + 2 from k = 2 on.
7. **Multiply and divide** run beside the rest: 7, 10 or 14 cycles, divide 37 (finding 7). `mflo` and `mfhi` wait for it in the ALU stage: they are in MEM no sooner than that many cycles after the multiply was. One that would be exactly one cycle too early goes on, unless it had been turned away before; then it waits in full. If the instruction right behind the multiply waits for a loaded register, the multiply's count stands still as long.
8. **A store goes into a queue of four places.** It may start on the bus in the cycle in which it leaves MEM, and then takes no place. A store that had to wait keeps its place on the bus too: a RAM store until one cycle before its own part of the block ends, an on-chip store's is free again 3 cycles after its start. A store that joins the running block (rule 9) in the cycle in which it leaves MEM takes no place either. With all four taken, a store, and also a scratchpad store, waits in MEM. So five stores in a row are free, and the sixth waits.
9. **The queue drains in order.** A RAM store opens a block of 6 cycles. The next store to the same 1 KB of RAM joins it and makes it 2 cycles longer, if it was in the queue within 2 cycles of the last join or before the block's last 3 cycles; joins are 2 cycles apart, the first no sooner than 2 cycles after the block's start. It can't join once an on-chip store has started since the block's last store. Any other store waits: it is taken up to 3 cycles before the block's end, and a RAM store then starts at the end.
10. **A read against the queue:** an on-chip read may start in a block's last 3 cycles, a RAM read at its end. It goes before the stores still waiting, except those to its own 64 bytes. The 64 bytes hold for registers too: Timer 0's count (1F801100h) and Timer 2's (1F801120h) lie in one such block. A read of an on-chip register through KSEG1 also waits for every older store to an on-chip register. A store that can join the running block still goes first. If a read is asked for in the very cycle in which a RAM store could start with no block running, the store goes first; an on-chip store doesn't. A read that was already waiting, one that comes in a block's last 3 cycles, and one that comes 2 cycles after an on-chip store's start go before it.
11. **From start to start** at least this many cycles must pass (for a RAM store, to the cycle in which it is taken):

| First | then RAM store | on-chip store | RAM read | on-chip read | SPU read |
|---|---|---|---|---|---|
| RAM read | 5 | 4 | 6 | 6 | 6 |
| on-chip read | 2 | 2 | 4 | 4 | 4 |
| SPU read | 17 | 19 | 19 | 19 | 21 |
| on-chip store | 2 | 2 | 2 | 2 | 2 |

The same rules as a program are `cputime.js` (and once more, by the same author, `textrules.js`). A reader built findings 53 and 54 from the words alone. Every figure of the older tests came out. In 14 numbers of `full-queue` and `three-rules` (finding 54) the reader's program and `cputime.js` parted, and the consoles had the reader's number each time: the program had broken two of its own rules, 8 and 9. It is mended. How far they go on one log (finding 1: the logs of a test are nearly all the same):

| Test | Numbers | Exact | Within one cycle | Off by, cycles |
|---|---|---|---|---|
| pairs of 16 instructions | 62,720 | 62,531 | 62,604 | -5 to -1 |
| pairs of 12 others and a no-op (without cfc2, ctc2 and mtc0) | 41,405 | 41,365 | 41,392 | -3 to -1 |
| pairs in which one uses the other's register (8 of the test's 16 kinds) | 15,680 | 15,678 | 15,678 | -3 to -2 |
| random programs | 4,096 | 4,050 | 4,073 | -6 to 7 |
| 1,024 random programs, each cut after every instruction | 17,408 | 17,345 | 17,369 | -6 to -1 |

A minus sign means that the console was quicker than the rule. The rules were made on the pair grids. Rules 6, 8 (the scratchpad store), the longer wait of rule 3 and the scratchpad load of rule 5 were found with the random programs, so their figures are not held-out ones.

**How long a store keeps its place** (rule 8) is the youngest part. A reader who worked these findings out again found that the rules failed on six stores in a row, and proposed it. It was made on `ram-store-io5`, `-io6`, `-io7` and `gp0-store`, so their figures show that it fits, not that it is right:

| Test | Up to five stores | Six and more | Six and more, places free at the start |
|---|---|---|---|
| two to six RAM stores and a read | 299 of 300 | 74 of 75 | 38 |
| the same, other reads | 87 of 87 | 30 of 30 | 7 |
| none to sixteen stores to GP0 | 5 of 5 | 4 of 4 | 1 |

`ram-store-io6` has no more than three stores in a row: 120 of 120. What speaks for the rule are tests it wasn't made on. `warm-blocks` goes from 1,634 to 1,658 of 1,662, `cold-ties` (finding 54) from 155 to 269 of 316, `cold-blocks` from 2,418 to 2,438 of 2,528. And the loops of finding 16 show the step at the sixth store.
The best proof is `full-queue`, 255 random blocks with many RAM stores to two rows and reads between, made for a question about the full queue. It ran when the places were in the rules already, and the program of that hour gives 1,550 of 1,600 numbers. Two changes came after the run: an on-chip store's place is free after 3 cycles and not 2, which a reader had seen in `cold-ties` (1,562), and two slips of the program were mended (1,574). Without places it is 564.
**Reads and a full queue.** The same test was made to try a rule of its own: "once four stores have waited, one store goes before the next waiting read; a line's fill or a read on the bus ends that right". The consoles do show stores that go before a waiting read. Without places the sentence helps a lot, from 564 exact to 1,072. With places it isn't needed: a fifth store holds the CPU until one is free, so the read behind it simply comes later, and that gives 1,574. With both it gets worse, 1,515, and so do `cold-fresh` (1,708 for 1,716) and `cold-blocks` (2,434 for 2,438). So the sentence isn't in the rules.
**Reads through KSEG1** (rule 10). `bus-coldop9` puts a store to the CD-ROM's Delay register (1F801018h) before a byte read of I_MASK and changes only the segments of the two. In cold code the read goes ahead of the store in some places, if it is made through KUSEG or KSEG0. Through KSEG1 it never does. 288 of 288 numbers are exact, cold and cached; 270 if a KSEG1 read may pass too.
Six tests of the video decoder ask the same with many stores in a row (`mdec-phgate38`, `-40` to `-43` and `-45`, on three consoles; the counts are the SCPH-7001's). There a word is lost if it reaches the MDEC less than 4 cycles after a table's last word. 903 of their results depend on that gap. 829 come out right, 810 if KSEG1 reads may pass, and 645 without the places of rule 8. Of the 74 wrong ones 61 are in `mdec-phgate43`, which repeats the same few cells at sixteen places of the refresh. Which lines were cached had to be worked out from the built programs, which aren't in this package, so `check.js` doesn't count these; only the writer has. For reads of RAM through KSEG1 see Open.

**The one test that changed nothing here.** `next-rules` has 265 random blocks. The program was fixed before the log was read, and it is still the same: 1,206 of 1,356 numbers are exact, 454 of 530 result lines. That is a smaller share than in the older tests; most of the blocks were picked because one of three rules decides them:
- does a read of an on-chip register through KSEG1 wait for all older stores to such registers (rule 10)? Of 173 lines 153 are right with the rule, none without.
- does a scratchpad store wait for a free place, too (rule 8)? Of 156 lines 139 are right with the rule, 11 without.
- does an on-chip store go before a missed line because four stores wait (finding 54, rule 8)? No. With the draft's rule put back none of the 48 lines it decides is right, and 1,153 numbers in all; without it 25 lines are. The other 23 may come from an on-chip store's place (see Open).

**Tests the rules were not made on.** All were scored after the rules were written, and nothing was changed for them. (`store-burst` and `read-first` print the commonest of 128 runs.)

| Test | Numbers | Exact | Within one cycle | Off by, cycles |
|---|---|---|---|---|
| two or three stores, a read, a timer read | 2,560 | 2,560 | 2,560 | 0 |
| two to four stores to up to three rows, a read | 1,000 | 1,000 | 1,000 | 0 |
| the same, longer | 672 | 672 | 672 | 0 |
| two loads and a reader of one or both | 320 | 320 | 320 | 0 |
| on-chip stores beside RAM accesses (section A) | 576 | 576 | 576 | 0 |
| a store of a register just loaded, then a read | 170 | 170 | 170 | 0 |
| a store in or before a jump's delay slot, and loops of 32 turns | 330 | 325 | 326 | 1 - 5 |

| Test | Numbers | Exact | Within one cycle | Off by, cycles |
|---|---|---|---|---|
| random blocks with on-chip stores (those with GTE or COP0 left out) | 1,662 | 1,658 | 1,660 | -2 to 5 |
| GP0 and DMA register stores beside RAM stores and reads, warm and cold (without SPU stores, CD and ROM reads) | 904 | 904 | 904 | 0 |
| the same, other orders | 1,380 | 1,378 | 1,378 | 3 |

The misses of `bus-slotst` are all in its loops with a RAM load and a RAM store in each turn. They run for about 600 cycles and more, so refreshes fall into them; that is the likely cause. Of `bus-stval` the rows with SPU and CD stores are left out.
**What these programs never contain:** the refresh (findings 22 to 26); the slow regions but the SPU (finding 59); 32-bit SPU reads; GTE instructions; DMA. Of the tests of these tables only `warm-blocks` and `bus-slotst` have taken jumps, but for the call and return in every random program. Only `warm-blocks`, the `read-first` and the `ram-store` tests have stores to three rows of RAM. `fuzz-cpu` and `fuzz-trail` have no `mult` or `div` (only `multu` and `divu`), no `lwl`, `lwr`, `swl` or `swr`, no store to a register, and their on-chip and SPU loads all go to register 0, so nothing ever waits for their value.
Corrected 2026-12-25: a reader who built these rules from a draft's text alone could not reach the figures. Rules 1, 5, 7, 8, 9 and 10 are changed, 5, 8, 9 and 10 in the program as well. A sentence of rule 10 about reads behind a full queue is gone: no test shows it, and the program is as exact without it.
Explanation: the two cycles of rule 4 fit a read whose word comes into the registers through the same path the ALU's results use. No test shows the path itself.
psx-spx: its current text gives 7 cycles for a load from RAM and says that part of it runs beside the code behind it, with figures for an on-chip load. It has no rule for the exact time. The older text gives only access times by region.
Sure: 11 units, 188 logs.
Noticed by: every game's frame time; a loop's time by whether its loads are used at once.
Evidence: pair-warm (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-ext (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-dep (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); fuzz-cpu (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×3, 101 ×6); fuzz-trail (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×6); warm-blocks (7001 ×2, 9001 ×2); store-burst (1001 ×1, 7001 ×1, 9001 ×1); read-first (1001 ×1, 7001 ×1, 9001 ×1); read-first2 (1001 ×1, 7001 ×1, 9001 ×1); load2-use (1001 ×1, 7001 ×1, 9001 ×1); io-stnrd2 (1001 ×1, 7001 ×1, 9001 ×1); bus-stval (1001 ×1, 7001 ×1, 9001 ×1); bus-slotst (1001 ×1, 7001 ×1, 7501 #2 ×1); full-queue (7001 ×1, 9001 ×1); next-rules (7001 ×1, 9001 ×1); bus-coldop9 (1001 ×1, 7001 ×1, 7501 #2 ×1); ram-store-io5 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); ram-store-io6 (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×1, 7502 ×1, 9001 ×2, 101 ×1); ram-store-io7 (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×1, 7502 ×1, 9001 ×2, 101 ×1); gp0-store (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×2, 7502 ×1, 9001 ×2, 101 ×1); slow-store (7001 ×2, 9001 ×2); left-three (7001 ×1, 9001 ×1); cold-ties (7001 ×1, 9001 ×1); cold-blocks (7001 ×1, 9001 ×1).

### 54. What cold code costs, as rules

**With rules for the line fill added, the same program gives 62,694 of 62,720 cold pairs, 3,840 of 3,840 times of a test it had never been run on, and 3,780 of 4,096 random programs that start with an empty cache.**

1. **A miss is seen when a word is fetched that isn't valid.** Once the stages behind a held instruction are full nothing is fetched (finding 53, rule 1), so it is seen later then. The fill is asked for in the first cycle after the miss in which nothing is held in MEM (or only behind a load that came before the miss and lets the fill go first, rule 9). It starts on the bus 2 cycles after that at the earliest.
2. **Before it starts,** a running block of stores must have ended 2 cycles ago, a read that was asked for before the miss must have had its turn (rule 9 has the exceptions), and the gaps of the table below must have passed. It also starts no sooner than 2 cycles after the last cycle in which an instruction waited for a loaded register.
3. **The word that missed comes 2 cycles after the start, then one word a cycle up to the line's last.** An instruction is fetched in the cycle its word comes. So the code runs on inside the line.
4. **What waits for the fill:** a read asked for after the cycle of the miss, or in it, if it hasn't started when the fill is asked for; a store that came after the miss; and from the moment the fill is asked for (that cycle included) every other store that isn't on the bus yet. Two kinds of store don't wait: one that was in the queue by then and can join the running block, and one that a read from before the miss waits for (in its own 64 bytes).
5. **The target of a taken jump is fetched** no sooner than 2 cycles after the last word of the line that is still coming. A target inside that same line waits just as long. The jump's delay slot reaches MEM no sooner than 2 cycles after the target is fetched, also when the target is a miss. (It is fetched when its word comes.)
6. **A multiply whose next instruction isn't in the cache** starts its count 2 cycles after that instruction is fetched.
7. **Two fills in a row** therefore start 9 cycles apart when the code between them only runs in the ALU.
8. **A full queue needs no rule of its own.** A store that waits in MEM for a place holds back the asking for the fill (rule 1), so the oldest store goes on the bus first.
9. **A load that comes while a block of stores runs,** or has been taken and is about to start, has two exceptions:
   - It came before the miss, and in the cycle of the block's start or last join (one in the load's own cycle counts) or in the cycle after: then the fill goes first. The load keeps its turn all the same if the next instruction, or the one behind that, is a load or store, or if the one behind that reads the loaded register.
   - It came in the very cycle of the miss: then it goes before the fill if that was 3 cycles or more after the block's last join (or its start), or if the next instruction is a load or store, or the one behind that reads the loaded register. The second half also holds within 2 cycles of an on-chip store's start.

| First | then the fill | | First | RAM read | on-chip or SPU read | RAM store | on-chip store |
|---|---|---|---|---|---|---|---|
| RAM read | 7 | | the fill | 6 | 5 | 6 | 5 |
| on-chip read or store | 4 | | | | | | |
| SPU read | 19 | | | | | | |

A fill counts here as if it had started at word 0: entered at word 2, its start is taken 2 cycles earlier.

Tests the rules were made on:

| Test | Numbers | Exact | Within one cycle | Off by, cycles |
|---|---|---|---|---|
| pairs of 16 instructions | 62,720 | 62,694 | 62,695 | -9 to 3 |
| pairs of 12 others and a no-op (as in finding 53) | 41,405 | 41,405 | 41,405 | - |
| pairs in which one uses the other's register | 15,680 | 15,674 | 15,674 | -4 to 2 |
| three memory accesses, or two and a no-op | 14,336 | 14,336 | 14,336 | - |
| one of four accesses, one of seven, then two Timer 2 reads, both counted | 32,928 | 32,928 | 32,928 | - |
| short loops | 1,792 | 1,584 | 1,641 | -13 to 12 |
| 1,024 random programs, each cut after every instruction | 17,408 | 16,944 | 17,236 | -7 to 6 |

| Test | Numbers | Exact | Within one cycle | Off by, cycles |
|---|---|---|---|---|
| one to nine stores in a row, as a function saves registers | 4,608 | 4,608 | 4,608 | 0 |
| one taken jump out of or into a cold line | 2,264 | 2,252 | 2,264 | -1 |

Without rule 9 4,036 of `cold-save`'s numbers are exact. A draft let the oldest of four waiting stores, if it was an on-chip one, go before the fill. Since the stores keep their places (finding 53, rule 8) it isn't needed: no test of this finding or the last has fewer exact numbers without it, and `cold-ties` has 8 more.
A draft also had a tenth rule, about jumps to the last word of a line. Since the delay slot waits as rule 5 says, it changes nothing on any test, and it is gone.

**A test made for three of these rules.** `three-rules` has 266 random blocks; most were picked because two versions of one of these rules part there. 1,190 of its 1,232 numbers are exact. The program as it was before this test gives 1,178: the 3 cycles for an on-chip store's place, the end of the draft's rule 8 and the two mended slips are later. It asks:
- does a waiting RAM read go before every store that hasn't begun, an on-chip one too (finding 53, rule 10)? Yes. If on-chip stores may pass, 788 are left.
- does the oldest store go before the missed line because four are waiting? No (rule 8): if it may, 1,115 are left.
- do on-chip stores get an exception after a jump to a line's last word? No, and there is none in the rules.

With an on-chip store's place free after 2 cycles it is 1,168.

**Tests the rules were not made on.** `cold-lsl` was first scored when the program was finished. `cold-w23` was exact before rule 9 was added, and still is. The totals of the others were seen while four versions of rule 9 were weighed against each other. Some details come from misses, so these are not quite held-out figures:
- the last sentence of rule 4, on stores a read waits for; without it the program found no answer for a few blocks;
- that a miss, too, is seen later behind a store that waits for a place (finding 53, rule 8): from `cold-fresh`;
- that rule 5's delay slot waits for a missed target too. A reader who built the rules from the text found it; it makes `cold-slot`, `cold-jump` and `cold-fresh` better;
- what rule 4 says of a read asked for in the cycle of the miss. The same reader found it in the misses of `fuzz-cpu` and `fuzz-trail`. In the ten programs of `fuzz-cpu` where the two readings part the console has this one. No other test tells the two readings apart, so nothing unseen speaks for it yet.

Of `fuzz-cpu` only programs 1,024 to 4,095 stand here, since the first 1,024 are those of `fuzz-trail`; the total over all 4,096 was seen while the rules were made.

| Test | Numbers | Exact | Within one cycle | Off by, cycles |
|---|---|---|---|---|
| a store between two loads | 3,840 | 3,840 | 3,840 | 0 |
| two reads in the last two words of a line, a store or a read before them | 11,520 | 11,520 | 11,520 | 0 |
| 500 random blocks | 1,788 | 1,716 | 1,741 | -9 to 10 |
| 480 random blocks | 2,528 | 2,438 | 2,506 | -8 to 7 |
| 480 random blocks with a taken branch | 2,446 | 2,350 | 2,407 | -5 to 7 |
| a store and a read of its own 64 bytes | 960 | 928 | 928 | -7 to 3 |
| what stands right behind a load | 2,040 | 2,038 | 2,038 | -8 to -4 |
| 192 random blocks | 1,052 | 1,030 | 1,048 | -1 to 7 |
| blocks picked because models of this kind had failed on them | 316 | 269 | 277 | -9 to 8 |

| Test | Numbers | Exact | Within one cycle | Off by, cycles |
|---|---|---|---|---|
| random programs from 1,024 on | 3,072 | 2,849 | 2,945 | -6 to 9 |

These block tests ran on an SCPH-7001 and an SCPH-9001, with the same numbers on both. Blocks with GTE or COP0 instructions are left out.
**An example of rule 4.** `bus-coldret4` has a loop whose lines are cached, with a store as the last word of a line and a Timer 2 read as the first of the next. On the loop's last turn the code from a cold call to that read takes 10 cycles longer than it should (27 against 17 with the branch two words further on), and nothing is fetched again. The cause stands four instructions behind the read: there the loop falls out into a line it never ran. That line is missed, the store has to wait for its fill, and the read for the store. The rules give 648 of 648 numbers (the same ones in each log); it was looked at after they were written.
Of the loops, those of 1 to 8 turns are exact in 1,324 of 1,344 cases; in 32 and 100 turns the refresh comes in. What still fails is mostly a store that meets a fill (see Open).
**What these programs never contain:** the refresh, the slow regions but the SPU, 32-bit SPU reads, uncached data, GTE instructions, DMA. The pairs and the random programs of `fuzz-cpu` have no line entered at another word than 0 and at most two rows of RAM; the loops, `cold-save`, `cold-jump` and the random blocks do.
psx-spx: describes which words a miss fills, not its time.
Corrected 2026-12-25: a reader who built these rules from a draft's text alone could not reach the figures. Rules 1, 2, 4, 5 and 9 are changed, 4 and 5 in the program as well, and the draft's rule 8 is gone. A draft also scored only 160 of `cold-entry2`'s 192 blocks.
Sure: 10 units, 142 logs.
Noticed by: code that runs once a frame, and code larger than the cache.
Evidence: pair-cold (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-cext (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-cdep (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); tri-cold (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); pair-mid (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); loop-cold (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); fuzz-cpu (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×3, 101 ×6); fuzz-trail (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×6); cold-save (7001 ×2, 9001 ×2); cold-jump (7001 ×3, 9001 ×3); cold-lsl (7001 ×1, 9001 ×1); cold-w23 (7001 ×3, 9001 ×3); cold-fresh (7001 ×1, 9001 ×1); cold-blocks (7001 ×1, 9001 ×1); cold-slot (7001 ×1, 9001 ×1); cold-own (7001 ×1, 9001 ×1); cold-behind (7001 ×1, 9001 ×1); cold-entry2 (7001 ×3, 9001 ×3); cold-ties (7001 ×1, 9001 ×1); three-rules (7001 ×1, 9001 ×1); bus-coldret4 (1001 ×1, 7001 ×1, 7501 #2 ×1).

### 55. What uncached code costs

**Uncached code from RAM takes 6 cycles an instruction, and a sum of a few extras gives 62,671 of 62,720 pairs to the cycle.** It holds for one to three accesses among other instructions and for four loads in a row. Between two Timer 2 reads with P instructions from the first (counted) to the second (not counted):

```
time = 6 * P
     + 4 for each load from RAM, 5 for each store to RAM, 15 for each load from an SPU register
     + 0 for everything else (on-chip loads and stores, scratchpad, ALU, multiply)
     + 1 for each RAM load with a load or store right behind it
     + 2 for each on-chip register or SPU load (not the scratchpad) with a load or store right behind it (the first Timer 2 read counts)
     - 3 for two stores right behind each other into the same 1 KB of RAM (once, not twice, for a run of three)
```

All that isn't exact is off by 1: `mflo` right behind a multiply costs one more. Multiplies need no wait otherwise, since 6 cycles an instruction hide most of it. The refresh is left out. A load whose register is read by one of the next two instructions costs about 2 more (finding 34), but nothing when a second load stands between them; the grid has no such reader.

**The sum holds for up to four loads in a row. Of three stores in a row only two pair up.** 24 instructions, called and timed at every place of the refresh. The fastest time has no refresh in it; for 24 no-ops it is 160. The commonest time holds one from three loads on:

| Right behind each other | Fastest | Commonest | Above no-ops, by the sum |
|---|---|---|---|
| one load | 164 | 164 | 4 |
| two loads | 169 | 169 | 9 |
| three loads | 174 | 178 | 14 |
| four loads | 179 | 183 | 19 |
| two stores | 167 | 167 | 7 |
| three stores | 172 | 172 | 12 |
| load, load, store | 175 | 179 | 15 |

Longer runs of stores weren't timed.
Explanation: the fetch of the next instruction is a RAM read like the others. A load in uncached code is a read between two fetches.
Corrected 2026-12-25: a draft of this finding said that three loads in a row cost more than the sum too. It had used the commonest times, and those hold a refresh.
Sure: 9 units, 30 logs.
Noticed by: code that runs through KSEG1, such as cache flushes.
Evidence: pair-unc (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); unc-load-phase (1000 ×1, 1001 ×2, 5501 #2 ×1, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1); unc-store-phase (1000 ×1, 1001 ×2, 5501 #2 ×1, 7001 ×1, 7501 ×2, 7502 ×1, 9001 ×2, 101 ×1).

## Loads, stores and registers

### 2. A load from RAM doesn't stall the CPU for its whole length

**Instructions that neither read the loaded register nor use the bus run beside the load.** In a warm loop a RAM `lw` whose value is never read costs 2.02 above no-ops, with no-ops enough behind it. (With only the loop's three instructions behind it, 3.18.) A reader soon behind it costs more:

| First reader at k = | Above no-ops | All logs |
|---|---|---|
| 2 | 6.04 | 6.02 - 6.13 |
| 3 | 6.07 | 6.07 - 6.11 |
| 4 | 5.28 | 5.14 - 5.28 |
| 5 | 4 | 4 - 4.15 |
| 6 | 3.01 | 3.01 - 3.12 |
| 7 | 2.06 | 2.05 - 2.19 |

A reader at k = 1 reads the old value and adds nothing. A branch beside the load, taken or not, doesn't end the shadow (2.04 to 2.08). A scratchpad load alone costs 0. The exact rule is finding 53.
Extended 2026-12-25: SCPH-1000, SCPH-101 and more units, same numbers.
Sure: 11 units, 85 logs.
Noticed by: anything timed by a loop; games run too slow with a flat price of 5 or 6 cycles a load.
psx-spx: its current text says the same in outline: 7 cycles for a load from RAM, less what runs beside it. It has figures for an on-chip load, not for RAM. The older text names only the load delay slot.
Evidence: load-use (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); load-pairs (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×5, 5501 #2 ×6, 7001 ×6, 7501 ×12, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).

### 3. Two RAM loads close together

**Two loads close together cost much more than two lone ones, and one no-op between them makes it dearer.** `lw; k no-ops; lw`, above the same number of no-ops:

| No-ops between | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Two registers | 7.27 | 8.22 | 7.19 | 6.29 | 5.32 | 4.21 | 4.23 | 4.31 |
| The same register | 9.15 | 9.10 | 9.22 | 8.28 | | | | |
| Second load 64 bytes back | 7.24 | 8.27 | 7.20 | 6.27 | | | | |

Another DRAM page costs nothing either: in the pair grid of finding 53 a second load 32 KB away takes the same time as one in the same 1 KB, in 245 of 245 cells. The second load into the same register waits as a reader would (finding 57). A scratchpad load k no-ops behind a RAM load, k = 0 to 4: 5.18, 6.22, 5.08, 4.14, 3.23.
Corrected 2026-12-25: the old page said that the third row's second load lies 4 KB on, in another page. The program that ran has it 64 bytes away. What it said about pages is true all the same, by the pair grid. More units, same numbers.
Sure: 11 units, 57 logs.
Evidence: load-pairs (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×5, 5501 #2 ×6, 7001 ×6, 7501 ×12, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); pair-warm (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### 4. A load behind a store to the same word

**There is no forwarding: the load waits until the store has left the queue.** `sw; k no-ops; lw` of the same word, k = 0 to 8: 7.31, 6.38, 5.11, 4.27, 3.34, 2.27, 2.28, 2.19, 2.14 above no-ops. Whether the load reads the stored word makes no difference with one store in the queue: 7.19 against 7.27 for the next word, which lies in the same 64 bytes. With several it does (finding 18).
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 85 logs.
Noticed by: code that writes a structure and reads it back at once.
Evidence: load-pairs (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×5, 5501 #2 ×6, 7001 ×6, 7501 ×12, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); load-use (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 5. A store behind a load

**A store right behind a RAM load waits for the read's end. It isn't hidden beside the load.** `lw t1`, then a store of another register at distance k:

| k | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| store to RAM | 5.36 | 6.10 | 5.13 | 4.26 | 3.09 | 2.17 | 2.15 |
| store to the scratchpad | 5.31 | | 5.20 | | 2.96 | | |
| store to RAM behind a BIOS ROM `lbu` | 7.09 | 7.98 | 7.06 | 6.10 | 5.05 | 4.06 | 3.02 |

The RAM load alone costs 1.97, the ROM load 2.05. Storing the loaded register itself at k = 1 costs 6.06. A scratchpad store waits as long as a RAM store, so it's the pipeline that waits, not the RAM.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 18 logs.
Evidence: store-shadow (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

### 6. Writing the loaded register again

**An instruction that writes the loaded register waits for the load, at k = 1 and at k = 2. A reader at k = 1 doesn't.** Cycles a turn of a short loop with `lhu v0, Timer 2` and one more instruction (each column has its own number of no-ops, so compare down a column):

| Instruction | at k = 1 | at k = 2 | at k = 3 |
|---|---|---|---|
| reads v0 | 7.02 | 10.02 | 11.02 |
| writes v0 | 9.02 | 10.02 | |
| both | 9.02 | 10.02 | |

A read of I_STAT and a word read of Timer 2 give the same (9.02, 9.02). The random programs need this rule: without it finding 53's rules are exact in 3,750 of 4,096, with it in 4,050.
Extended 2026-12-25: more units, and the check on random programs.
Sure: 9 units, 35 logs.
Noticed by: a loop that reads a register only to throw the value away.
Evidence: cpu-loop-tick3 (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×1, 7001 ×1, 7501 ×2, 7502 ×1, 9001 ×2, 101 ×1); fuzz-cpu (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×3, 101 ×6).

### 57. The wait looks at register fields, not at meaning

**A load's own target register counts as a register it reads.** The CPU compares the fields rs and rt of an instruction with the register being loaded. In a load rt is the target, yet the wait of finding 53 (rule 5) comes all the same. So of two loads into the same register the second waits for the first, although it needs nothing from it.
Two RAM loads right behind each other cost 7.27 above no-ops into two registers and 9.15 into one; three no-ops apart 6.29 and 8.28. On random programs: with only the registers an instruction really reads, finding 53's rules are exact in 3,492 of 4,096; with the fields in 4,050.
Sure: 11 units, 69 logs.
Noticed by: code that loads into one scratch register again and again.
Evidence: load-pairs (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×5, 5501 #2 ×6, 7001 ×6, 7501 ×12, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); fuzz-cpu (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×3, 101 ×6).

### 56. What a program computes around the load delay

**Three rules give every register value of 2,583 of 2,583 random programs, checked by a hash over eight registers and the memory they wrote to.** (Each log has 4,096 programs; the rest read HI or LO before writing them, so they depend on what ran before.)

1. The instruction at k = 1 behind a load reads the register's old value. From k = 2 on the new one.
2. If the instruction at k = 1 writes the same register, its value stays and the load's is lost.
3. If the instruction at k = 1 is a load into the same register, the first load's value never arrives; the register keeps its old value until the second arrives.

Sure: 8 units, 22 logs.
psx-spx: agrees with rule 1 and doesn't mention 2 and 3.
Noticed by: code that stores or moves the old value in the delay slot, and code that overwrites a loaded register at once.
The programs have no `lwl` or `lwr`.
Evidence: fuzz-cpu (1000 ×1, 1001 ×3, 5501 ×3, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×3, 101 ×6).

### 9. Partial words in RAM cost what words cost

**In main RAM `swl`, `swr`, `lwl`, `lwr`, `sb` and `sh` cost the same as `sw` and `lw`. No read before the write shows.** In the regions with a narrower bus a byte is much cheaper than a word (finding 27). Of these the test only has `swr` +0 and `swl` +3 on the SPU and Expansion 2, which write all four bytes and cost what `sw` costs. Above a no-op:

| Access | Cycles |
|---|---|
| `sw` / `swl` +1 / `swr` +2 to RAM | 1.03 / 1.02 / 1.01 |
| `sb` / `sh` to RAM | 1.07 / 1.03 |
| `lw` / `lwl` +1 / `lwr` +2 from RAM | 5.09 / 5.05 / 5.05 |
| `sw` / `swr` +0 / `swl` +3 to the SPU | 10.39 / 10.39 / 10.44 |
| the same to Expansion 2 | 57.92 / 57.92 / 57.92 |

Corrected 2026-12-25: the finding now says that `sb` and `sh` cost what `sw` costs in main RAM only. More units, same numbers.
Sure: 11 units, 38 logs.
Evidence: store-cost (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

## Multiply and divide

### 7. How long they take

**`mflo` right behind waits 6, 9 or 13 cycles for a multiply, by the size of the first operand, and always 36 for a divide.** That is a multiply of 7, 10 or 14 cycles and a divide of 37. The second operand doesn't matter.

| | rs | mflo waits |
|---|---|---|
| `multu` | 00000000h to 000007FFh | 5.99 |
| `multu` | 00000800h to 000FFFFFh | 8.99 |
| `multu` | from 00100000h | 12.99 |
| `mult` | FFFFF800h to 000007FFh | 5.99 |
| `mult` | FFF00000h to FFFFF7FFh, 00000800h to 000FFFFFh | 8.99 |
| `mult` | anything else | 12.99 |
| `div`, `divu` | anything, zero as divisor too | 35.99 |

(The test divides by the turns of a loop, so 5.99 stands for 6.) `multu 3 x FFFFFFFFh` waits 5.99, `multu FFFFFFFFh x 0` 12.99.
`mul-grid` tries 13 first operands with 13 second ones each, for `mult` and `multu`: 338 of 338 waits are those of the table.
psx-spx: the same, in its current text. The older one has ranges for negative numbers that overlap: its middle one ends at FFFFF801h instead of FFFFF7FFh, its slow one at FFF00001h instead of FFEFFFFFh.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 51 logs.
Noticed by: fixed-point code; the size of the first operand decides, so `mult small, big` beats `mult big, small`.
Evidence: cpu-extras (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); mul-grid (1000 ×1, 1001 ×3, 5501 ×3, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### 8. Reading and replacing a result that isn't ready

**`mflo` or `mfhi` one cycle before the result is ready doesn't wait. A new multiply or divide replaces the running one at once. `mtlo` and `mthi` end the wait.** With K no-ops between `multu 3 x 3` and `mflo` the wait falls by one a no-op and then from 2 to 0: 5.99, 4.99, 3.99, 2.98, 1.99, 0 for K = 0 to 5.

| Sequence | mflo waits | reads |
|---|---|---|
| `multu` slow; `multu` fast; `mflo` | 5.99 | the second product |
| `divu`; `multu` fast; `mflo` | 5.99 | the product |
| `mult` slow; `div`; `mflo` | 36.03 | the quotient |
| `multu`; `mtlo` x; `mflo` | 0 | x |
| `multu`; `mthi` x; `mfhi` | 0 | x |

A multiply nobody reads costs 0. After `mult; mtlo` the other half isn't the product's: HI read 43C3C3C3h where the product's upper half is 1FE3A76Ah.
psx-spx: the same, in its current text. The older one doesn't say that a new multiply replaces the old.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 56 logs.
Noticed by: code that starts a second multiply to throw the first away; DuckStation makes it wait (A2).
Evidence: cpu-extras (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); muldiv-overlap (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

## The instruction cache and cold code

### 11. What a miss costs

**A cold line of four instructions takes 9 cycles, a warm one 4. The 5 cycles more don't depend on the word entered.** A call of N cold lines of no-ops, less the same call warm:

| Lines | Cold, fastest | Warm, fastest | Difference |
|---|---|---|---|
| 1 | 15 | 10 | 5 |
| 2 | 24 | 14 | 10 |
| 4 | 42 | 22 | 20 |
| 8 | 78 | 38 | 40 |
| 16 | 150 | 70 | 80 |
| 32 | 298 | 134 | 164 |
| 64 | 590 | 262 | 328 |
| 128 | 1,174 | 518 | 656 |

From 32 lines on the refresh is in the figure (finding 26). A `jal` to word 0, 1, 2 or 3 of a cold line and a fall-through into it all miss 5, 5, 5, 5 and 5 cycles; two cold lines in a row 10. 255 lines take 2,357 cycles cold and 1,058 warm. 2,048 no-ops in a row take 4,716 cold, 2,066 warm (as 128 turns of a loop of 16, since they don't fit in the cache) and 12,580 uncached.
How the fill lets the code run beside it is in finding 54, which words it fills in finding 58.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 102 logs.
Noticed by: every program larger than 4 KB.
Evidence: line-fill (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); line-fill2 (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); seq-miss2 (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); load-fill (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

### 12. A jump out of a line that is still coming in

**A taken branch at word 0 or 1 of a cold line waits for the rest of the line, and a little more.** What the miss costs then, by the word the branch is in:

| Entered by | word 0 | word 1 | word 2 | word 3 | no branch |
|---|---|---|---|---|---|
| `jal` | 8 | 7 | 5 | 5 | 5 |
| falling in from a warm line | 8 | 7 | 5 | 5 | 5 |
| falling in from a cold line | 13 | 12 | 10 | 10 | 10 |

`beq`, `bnez`, `j`, `jr` and `jr ra` cost the same as one another. That is from `cold-branch`, whose frame is another: from word 0, 1 and 2 it shows a cycle less than the table (7, 6, 4), and from word 3 13, since there the next line, with the delay slot, is cold as well. Nothing is saved by leaving a line early: the fill is never cut (finding 58).
Corrected 2026-12-25: the old page didn't say that the five kinds of jump were compared in a frame with other numbers. More units, same numbers.
Sure: 11 units, 46 logs.
Evidence: miss-grid (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); cold-branch (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).

### 58. Which words are valid after a miss

**With the BIOS's setting a miss makes the words from the missed one to the end of the line valid, nothing before it, and keeps what was valid when the tag matches.** Read back by running each word after the code in RAM was replaced:

| Lines entered at | IBLKSZ 1 (4 words) | IBLKSZ 0 (2 words) |
|---|---|---|
| word 0 | 0 to 3 | 0 and 1 |
| word 1 | 1 to 3 | 1 to 3 |
| word 2 | 2 and 3 | 2 and 3 |
| word 3 | 3 (and the whole next line, where its delay slot is) | 3 (and 0, 1 of the next line) |
| word 2, then word 0 | 0 to 3 | 0 to 3 |
| word 3, then word 0 | 0 to 3 | 0, 1 and 3 |

- **A miss with a matching tag refills from the missed word, not the whole line.** Entered at word 2, then at word 1, a call from word 0 still takes 29 cycles, as cold (29); warm it takes 15.
- **A jump doesn't cut the fill.** The table's lines were left at once: the word entered was a `jr ra`, so only it and its delay slot ran. The words behind them are valid all the same.
- **Stores don't touch the cache.** That's how these tests work: they write new code over a cached line through KSEG1 and the old code runs. Nor does a store through KSEG0 in the last instructions of a line harm the next line's fill: in `bus-lostline` and its two sequels every word of that line was in the cache afterwards.

With IBLKSZ 0 the instruction at word 2 ran as well when the line was entered at word 1, so the test can't tell whether one miss or two filled words 1 to 3.
psx-spx: the same words and the same effect of IBLKSZ. Its older text also says that a miss with a matching tag does "a full line refill" with all four words valid; that is not so on consoles, and the current text no longer says it.
Sure: 12 units, 54 logs. The table is identical on all 7 units.
Noticed by: code that is patched and run without a flush, such as Formula One 2001 (psx-spx).
Evidence: icache-iblksz1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); icache-tagmatch (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); bus-lostline (1001 ×1, 7001 ×1, 7501 #2 ×1); bus-lostline2 (1001 ×1, 7001 ×1, 7501 #2 ×1); bus-lostline3 (1001 ×1, 7001 ×1, 7501 #2 ×1).

### 13. Loads and stores in cold code

**One RAM load in 16 cold instructions costs about 4 cycles at every word of its line, an on-chip load nothing at words 0, 2 and 3, a store at word 0 about 5.7.** 2,048 instructions with one access in every 16; the cost of each above no-ops:

| Access | Cycles | | Access | Cycles |
|---|---|---|---|---|
| RAM load at word 0 / 1 / 2 / 3 | 4.16 / 4.18 / 4.14 / 4.15 | | `lw` at word 0 and `sw` at word 2 | 12.19 |
| I_STAT load at word 0 / 1 / 2 / 3 | 0 / 1.09 / 0 / 0 | | scratchpad load | 0 |
| RAM load with a reader at k = 2 / 3 | 7.15 / 7.15 | | I_STAT load at word 1 with a reader | 3.85 |
| RAM load with a reader at k = 5 / 9 | 4.14 / 4.15 | | SPU register load | 14.75 |
| two RAM loads in neighbour words | 10.24 | | RAM load, warm | 2 |
| two RAM loads two lines apart | 8.36 | | RAM load, uncached | 4.30 |
| one `sw` | 5.66 | | I_STAT load, uncached | 0 |

Finding 54's rules give these from the parts: the load and the next line's fill share the bus.
Extended 2026-12-25: more units. The old page gave one SCPH-5501's store separately; with more logs it lies at 5.48 - 5.66 over all units.
Sure: 11 units, 41 logs.
Evidence: load-fill (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); load-fill2 (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).

### 14. FFFE0130h and the time of cold code

**Load scheduling off (bit 16 clear): a load no longer runs beside what follows. No streaming (bit 17 set): the code waits for the whole line. IBLKSZ 0 (bits 8 and 9 clear): two words a fill, and cold code takes half as long again.** 2,048 cold no-ops, and what loads cost above them:

| FFFE0130h | cold no-ops | RAM load at word 0 / 1 / 2 / 3 | warm RAM load |
|---|---|---|---|
| 0001E988h, as the BIOS leaves it | 4,716 | 4.15 / 4.15 / 4.14 / 4.16 | 2 |
| 0001E888h, IBLKSZ 0 | 7,340 | 4.21 / 4.21 / 5.26 / 5.23 | 2 |
| 0003E988h, no streaming | 6,773 | 3.10 / 4.33 / -0.01 / 1.77 | 2 |
| 0000E988h, no load scheduling | 4,720 | 7.15 / 6.09 / 9.10 / 8.12 | 6.19 |

No unit hung on any of them.
psx-spx: its current text gives the same for load scheduling: 4 cycles more for a RAM load and four no-ops (here 12 against 16 between two timer reads). The older text only names the bits.
Extended 2026-12-25: seven units instead of one, the same numbers. So this is no longer a finding from one console. Corrected 2026-12-25: a draft of this finding still said that psx-spx has "about 2 more", as it did until 2026-11-15.
Sure: 7 units, 11 logs.
Noticed by: programs that write their own value to FFFE0130h, mostly around a cache flush.
Evidence: biu-sched (1000 ×1, 1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### 15. RAM_SIZE bit 7

**Clearing bit 7 of 1F801060h makes cold code with loads or stores quicker: a load by 1.3 to 2.3 cycles, by its word, and a store by 3. Warm loads don't change.**

| Access in cold code, above no-ops | bit 7 set (BIOS) | bit 7 clear |
|---|---|---|
| RAM load at word 0 / 1 / 2 / 3 | 4.14 / 4.15 / 4.15 / 4.16 | 1.86 / 2.82 / 1.86 / 1.86 |
| `sw` | 5.73 | 2.88 |
| `lw` and `sw` | 12.19 | 9.03 |
| RAM load, warm | 2 | 2 |

psx-spx: one idle cycle between RAM accesses. The saving is more than one cycle here. It warns that a clear bit hangs CD loading on early boards; that was not tried.
Extended 2026-12-25: seven units instead of one, the same numbers.
Sure: 7 units, 11 logs.
Evidence: biu-dram (1000 ×1, 1001 ×2, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

## The store queue

### 16. How deep it is and how fast it drains

**Five RAM stores in a row are free, and the sixth waits. A run of stores in one 1 KB of RAM goes out at 2 cycles a store, stores elsewhere at 6.** N stores in a row, then 48 no-ops, above the same loop with no-ops, so each waiting store shows 1 or 5 cycles here on average:

| N | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| consecutive words | 0 | 0 | 0 | 0.05 | 0.84 | 2.05 | 2.26 | 4.90 | 4 | 6.39 | 6.67 | 8.69 |
| one no-op between | 0 | 0 | 0 | 0 | 0.03 | 0.89 | 0.24 | 0.34 | 0.34 | 0.12 | 0.19 | 0.42 |
| 1 KB apart | 0 | 0 | 0 | -0.01 | 0.87 | 6.88 | 11.53 | 16.31 | 22.31 | 26.55 | 31.89 | 36.91 |

The queue has four places, and the first store of a run goes straight to the bus. The fraction at N = 5 comes from the turns that meet a refresh.
**One run, not a loop:** a timer read, N stores, eight no-ops, a GPUSTAT read and a timer read, the commonest of 16. The sixth store to another row costs 6 more, where the fifth cost nothing:

| N | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|
| all in one 1 KB | 18 | 19 | 20 | 21 | 24 |
| in turn 4 KB apart | 18 | 23 | 25 | 25 | 31 |

A run comes out in pairs: the cost steps every second store. Finding 53's rules 8 and 9 give it to the cycle for up to six stores (299 of 300 and 74 of 75 sequences). In the loops above, the steps at 7, 9 and 11 stores in one 1 KB aren't exact by them. Halfword stores cost the same as words.
psx-spx: "4-words deep". Four stores of any width.
Corrected 2026-12-25: the old page said that the fifth store waits, and a draft of this one that the rules explain the table when they gave 0 for six stores. More units, same numbers.
Sure: 11 units, 73 logs.
Noticed by: loops that fill or copy memory.
Evidence: wb-drain (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); wb-page (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); ram-store-io5 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1).

### 17. Which stores belong together

**Stores go out as one block while they stay in the same aligned 1 KB of RAM, at any distance.** Cost of N = 9 stores: consecutive words 4, the same word 4.01, halfwords 4, 128 bytes apart 4 (there the ninth store already lies in the next 1 KB). With a 1 KB boundary behind the fourth store 9.82, a 2 KB one 9.80, a 4 KB one 9.83; with a 512-byte boundary there 4. 1 KB, 2 KB and 4 KB apart cost the same: 16.31, 16.32 and 16.32 for eight stores.
The runs here go upwards; in the pairs of finding 53 two stores join in either order.
Explanation: 1 KB would be a row of the RAM chip, and a new row must be opened first. No test shows the chip itself.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 46 logs.
Evidence: wb-page (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); wb-page2 (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).

### 18. A read goes before stores that still wait

**A read passes the stores in the queue unless one of them lies in the read's own 64 bytes.** GPUSTAT read after n stores with nothing between, cycles between two Timer 2 reads:

| n | 2 | 3 | 4 | 5 |
|---|---|---|---|---|
| all stores in one 1 KB | 13 | 15 | 17 | 19 |
| stores in turn 4 KB apart | 13 | 13 | 19 | 19 |
| Timer 1 read instead, all stores in one 1 KB | 13 | 15 | 17 | 19 |

With all stores in one block the read waits for the block, and the block takes in every store that arrives in time. With stores in turn it goes in between two of them.
RAM reads right after stores to A, B and A + 4 (B is A + 1 KB), by the read's address:

| Read at | Cycles |
|---|---|
| A + 4 / 8 / 16 / 32 | 28 / 28 / 28 / 28 |
| A + 64 / 128 / 1,020 | 18 / 18 / 18 |
| B / B + 4 / B + 8 | 24 / 24 / 24 |
| B + 64 | 18 |
| 2, 4, 8 or 16 KB further on | 18 |

The 64 bytes hold for on-chip registers too. `io-stnrd` has one to four stores to one register and a read of another behind them: the read waits only when both lie in the same 64 bytes. Finding 53's rules give 960 of its 960 numbers.
psx-spx: its older text says that a read of "the same memory location" flushes the queue first. Its current one has the 64 bytes, and says that a load through KSEG1 waits for the whole queue. These tests access RAM through KSEG0 (see Open). For reads of on-chip registers behind stores to such registers it is so (finding 53, rule 10).
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 63 logs.
Noticed by: code that stores a structure and reads another; drivers that write a register and then read RAM.
Evidence: ram-store-io5 (1000 ×1, 1001 ×2, 5000 ×7, 5501 ×2, 5501 #2 ×6, 7001 ×6, 7501 ×4, 7502 ×1, 9001 ×2, 101 ×1); ram-store-io6 (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×1, 7502 ×1, 9001 ×2, 101 ×1); ram-store-io7 (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×1, 7502 ×1, 9001 ×2, 101 ×1); io-stnrd (1001 ×1, 7001 ×1, 7501 #2 ×1).

### 19. On-chip reads behind RAM stores

**A Timer 2 read behind a RAM store samples late, by the time the store still needs.** Cycles between two Timer 2 reads, N no-ops before the second:

| N | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|---|
| nothing else | 4 | 6 | 6 | 6 | 7 | 8 | 9 | 10 | 11 |
| one RAM store between | 8 | 8 | 8 | 9 | 10 | 11 | 12 | 13 | 14 |

The store of this row writes the register that the first timer read is still loading, so it waits a cycle itself (finding 53, rule 3). A store of another register gives 7 at N = 1 and at N = 2, 8 at N = 3 (N = 0 is not in that grid). Three such stores in a row make 12, a store to a timer register 6. The CPU itself runs on unless it needs the value. A JOY_STAT read with its reader at k = 1 to 4; the time runs from a store that sets Timer 2 to 0 to a read of it:

| | k = 1 | k = 2 | k = 3 | k = 4 |
|---|---|---|---|---|
| no store before it | 16 | 19 | 20 | 20 |
| behind a RAM store | 16 | 21 | 22 | 22 |
| behind a store to a timer | 16 | 20 | 21 | 21 |

Without a reader a store costs nothing: 17 against 17.
Corrected 2026-12-25: the old page didn't say that the store in this row writes the register just being loaded, which costs it a cycle, and a draft gave the N for another register one too low. More units, same numbers.
Sure: 11 units, 94 logs.
Noticed by: anything that measures time with a timer right behind stores.
Evidence: counter-bracket (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×5, 5501 #2 ×6, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); sw-ioread (1000 ×1, 1001 ×3, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); pair-warm (1000 ×1, 1001 ×1, 5501 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### 20. A read between two stores

**A read between two stores to the same 1 KB costs 2 to 3 cycles more a turn than between stores to different rows. It is the same for the four registers tried.** Cycles a turn of `sw A; lhu register; no-op; sw A + d` and the loop's own three instructions:

| | d = 8 | d = 64 | d = 2 KB | d = 16 KB |
|---|---|---|---|---|
| Timer 2 read | 15.07 | 15.08 | 12.49 | 12.49 |
| a no-op instead | 7.04 | 7.04 | 12.50 | 12.50 |

I_STAT 15.09 and 12.49, JOY_STAT 15.09 and 12.49, DPCR 15.09 and 12.49 (near and far). The read breaks the pair of stores up; between stores to two rows it runs beside the second one's opening.
Extended 2026-12-25: more units, same numbers.
Sure: 9 units, 26 logs.
Evidence: cpu-loop-tick6 (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×1, 7001 ×1, 7501 ×2, 7502 ×1, 9001 ×2, 101 ×1); cpu-loop-tick7 (1000 ×1, 1001 ×2, 5501 ×2, 5501 #2 ×1, 7001 ×1, 7501 ×2, 7502 ×1, 9001 ×2, 101 ×1).

### 21. Stores to GP0 and to a timer

**A store to GP0 leaves the queue every 2 cycles. A timer takes its new value 4 cycles after the store's start.** Cycles between two Timer 2 reads with n no-op words to GP0 between:

| n | 0 | 1 | 2 | 3 | 4 | 6 | 8 | 12 | 16 |
|---|---|---|---|---|---|---|---|---|---|
| cycles | 4 | 6 | 6 | 8 | 8 | 10 | 14 | 22 | 30 |

A 0 stored to Timer 2's counter and the counter read N no-ops later, N = 0 to 8: 0, 0, 1, 2, 3, 4, 5, 6, 7; from uncached code 4, 10, 16, 22, 28, 34, 40, 46, 52 (the fastest of all logs, since the refresh is in some). A read takes its sample 2 cycles after its own start (finding 53), so what it sees is the time since the store's start, less 4: a read that starts 2 cycles behind the store or sooner sees 0.
Corrected 2026-12-25: the old page said about 2 cycles. With that an emulator would read 2, 2, 3 where the consoles read 0, 0, 1. More units, same numbers.
Sure: 11 units, 53 logs.
Evidence: gp0-store (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×2, 7502 ×1, 9001 ×2, 101 ×1); counter-store (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 67. A store in a load's delay slot, and a load into the same register behind it

**`sw A; lhu t2, Timer 2; sw A + 8; lw t2, A + 8` takes 24 cycles, with another register in the last load 23.** The old page left this open as an effect without an explanation, seen on one console. It is rule 3 of finding 53: the last load names the register the first is still loading, so the store in front of it waits one cycle more. Finding 53's rules give 14 of the test's 14 sequences to the cycle, the other variants among them (`store7.js`).
Extended 2026-12-25: seven units instead of one, all the same, and no longer open.
Sure: 7 units, 11 logs.
Evidence: refresh-store7 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1).

## The RAM's refresh

### 22. When it comes and what it costs a read

**A refresh falls due every 256 cycles and holds the RAM for 5. A RAM read that meets it waits up to 6.** A lone RAM read takes 15 cycles between two timer reads. Moved over the refresh, cycle by cycle, it takes 15, 21, 20, 19, 18, 17, 16, 15. A read of RAM_SIZE goes the same way, up from 13.
psx-spx: the same period; RAM_SIZE bits 4 and 5 lengthen it, and the BIOS leaves them 0.
Corrected 2026-12-25: the old page also gave three distances between refreshes in a polling loop (259, 253 and 512 cycles) without its test. They are struck. More units, the other numbers unchanged.
Sure: 11 units, 61 logs.
Noticed by: everything a few cycles long.
Evidence: refresh-io (1000 ×1, 1001 ×3, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); refresh-io3 (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).

### 23. An I_STAT read never waits for the refresh by itself

**On an idle bus an I_STAT read costs the same at every phase of the refresh. Behind a RAM access it inherits that access's wait.** Cycles, at rest and over the phases around the refresh:

| Read | At rest | Highest | |
|---|---|---|---|
| I_STAT alone | 13 | 13 | |
| I_STAT behind a RAM store | 14 | 23 | then 19, 18, 17, 16, 15 |
| I_STAT behind a RAM load | 19 | 25 | |
| SPU register behind a RAM store | 29 | 38 | |
| RAM behind a RAM store | 18 | 28 | finding 24 |
| RAM_SIZE alone | 13 | 19 | on the RAM controller, so it waits |

Only I_STAT and RAM_SIZE were moved over the refresh alone. JOY_STAT was, in `refresh-store` and `refresh-store2`, but between RAM stores and a RAM read, which wait themselves; so those rows say nothing about JOY_STAT.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 61 logs.
Evidence: refresh-io (1000 ×1, 1001 ×3, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); refresh-io3 (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).

### 24. What it costs a store

**A refresh that falls inside a run of stores cuts the run, and the rest has to start again: up to 10 cycles.** Let d be the cycle of the store block in which the refresh falls due, counted from 1, and L the block's length (6 for one word, 8 for two, 12 for four):

| Refresh due at | The RAM read behind waits |
|---|---|
| d of 0 or less (before the block) | 5 at d = 0, one less for each cycle earlier |
| d = 1 | 6 |
| d = 2 to L - 4 | 10 at even d, 9 at odd d |
| d = L - 3 to L | 5 (a RAM read behind it); an on-chip read doesn't wait |
| d = L + 1 | 6 (a RAM read behind it); an on-chip read doesn't wait |

Tried at every phase of the sweeps with a RAM read behind: 61 of 61 exact for one word, 61 of 61 for two, 60 of 60 for four. With stores to two or four different rows the 10 comes at each of them.
Extended 2026-12-25: nine units instead of three, all the same; the table was tried on every phase.
Sure: 9 units, 14 logs.
Noticed by: loops that clear or fill memory: a refresh costs them twice what it costs reads.
Evidence: refresh-store (1000 ×1, 1001 ×2, 5501 ×3, 5501 #2 ×1, 7001 ×1, 7501 ×2, 7502 ×1, 9001 ×2, 101 ×1).

### 25. When a refresh makes two stores cheaper

**`sw A; 2 no-ops; sw A + 4; lw A + 4` takes 22 cycles, but 19 when a refresh has just come before.** The refresh holds the first store up, the second comes in time to join it, and two blocks become one. At the phases from the refresh on: 24, 23, 22, 21, 20, 19, 22, 22.
Extended 2026-12-25: seven units instead of one, the same numbers.
Sure: 7 units, 11 logs.
Evidence: refresh-store2 (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1).

### 26. In code that keeps the bus busy

**A refresh costs a stream of line fills 4 cycles, and a run of RAM loads 2 to 6.** Twenty cold lines of no-ops take 184 cycles without a refresh inside and 188 with one, up to 190. 24 `lw` right behind each other take 175, 178 and up to 181; with a no-op behind each 198, 200 and up to 204.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 46 logs.
Evidence: refresh-cold (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1); refresh-warm (1000 ×1, 1001 ×3, 5000 ×1, 5501 ×3, 5501 #2 ×1, 7001 ×2, 7501 ×5, 7502 ×1, 9001 ×3, 9001 #2 ×2, 101 ×1).

## Registers and slow regions

### 27. One load by region and width

**On-chip registers all cost the same. The slow regions cost by the number of bus cycles a width needs.** The loop of ps1-tests' `cpu/access-time`, above the same loop without the load. So the load's own cycle is in every figure; by the convention of this page (above a no-op) they are 1 lower:

| Region | 8 bits | 16 bits | 32 bits |
|---|---|---|---|
| main RAM | 5.20 | 5.09 | 5.10 |
| BIOS ROM | 7.06 | 12.94 | 24.94 |
| scratchpad | 1.01 | 1.01 | 0.94 |
| Expansion 1 | 6.94 | 13.07 | 25.07 |
| Expansion 2 | 10.99 | 25.99 | 56.02 |
| Expansion 3 | 6.07 | 5.95 | 9.96 |
| CD controller | 8 | 14 | 25.93 |
| SPU control | 17.99 | 17.99 | 38.94 |
| I_STAT, DMA, MDEC status | 3.08 | 3.08 | 3.01 |
| FFFE0130h | 0.95 | 1.09 | 1.09 |

JOY_STAT, SIO_STAT, Timer 0, GPUSTAT and RAM_SIZE lie between 2.93 and 3.18, a scatter of hundredths. JOY_STAT, SIO_STAT and the MDEC's status print the same ones in every log, so they belong to the loop, not to the refresh.
The test prints the hundredths without their leading zero: its "5.7" is 5.07. The figures belong to this loop. How long the access itself takes is in findings 53 and 59.
Corrected 2026-12-25: a draft of this finding called the figures "above no-ops". More units, same numbers.
Sure: 11 units, 37 logs.
Evidence: cpu_access-time (1000 ×1, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 28. On-chip registers read alike

**Thirteen registers on the CPU's chip read in the same time, alone and in pairs.** In a row of `lhu; no-op` with the same register each pair costs 3.75 above no-ops: Timer 2's counter, mode and target, Timer 0's counter and mode, I_STAT, I_MASK, DPCR, DICR, MADR2, GPUSTAT, JOY_STAT and the MDEC's status. Two reads right behind each other cost 7.62, in each of the test's pairings.
GPUSTAT belongs here though it sits in the GPU.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 18 logs.
Evidence: io-pairs (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

### 29. An SPU register

**A read of an SPU register holds the bus for 19 cycles, and code that makes no access and doesn't need the value runs beside it.** `lhu SPUSTAT` and k no-ops cost, above the empty loop:

| k | 0 | 8 | 16 | 17 | 31 |
|---|---|---|---|---|---|
| cycles | 18.94 | 19.01 | 19.11 | 20.12 | 34.18 |

Only no-ops were timed here; in the pairs of finding 53 a multiply runs beside the read as well, and a scratchpad access waits. SPUCNT and a voice's volume read the same. A 32-bit read takes two bus cycles of 16 bits (finding 59).
Extended 2026-12-25: more units, same numbers. The old page also gave figures of a polling loop (`spu-read-trace`); they say nothing more about the CPU and are left to the SPU chapter.
Sure: 11 units, 17 logs.
Noticed by: sound drivers that poll SPUSTAT; the wait is mostly free if the value is used late.
Evidence: spu-read-grid (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×1, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

### 59. How long a slow region's read takes, by its Delay/Size register

**One rule gives 624 of 624, 713 of 713 and 820 of 820 measured times: every setting of the tests, every width, one or four reads in a row, and pairs with no-ops between.** Expansion 1 and 2, the BIOS ROM, the SPU and the CD, on three units, all alike.

```
DS = the region's Delay/Size register, COM_DELAY = 1F801020h: COM0 bits 0-3, COM2 bits 8-11, COM3 bits 12-15
read   = (DS >> 4) AND 15;   if DS bit 11: read = max(read, COM3)
G      = 0;   if DS bit 8: G = G + COM0 - 1;   if DS bit 10: G = G + COM2;   if both bits: G = G + 1
step   = read + 2 + G
n      = bus cycles: bytes on an 8-bit bus (DS bit 12 = 0), halfwords on a 16-bit bus, at least 1
length = read + 5 + (n - 1) * step          ; one read, from start to the loaded word's end
```

(With COM0 = 0 the term for bit 8 is 0, not -1, and the + 1 for both bits falls away.)

What the next read waits after that:
- **the same region:** G without the + 1, less 2, if that is more than 0;
- **another slow region:** COM2 - 2 if DS bit 10 of the first is set, else nothing;
- **main RAM:** nothing, whatever the setting, and a slow read behind a RAM read doesn't wait either (42 of 42 such times in each of the two tests that have them);
- one cycle at least when both load the same register (finding 57).

No-ops between the two reads use the wait up.
At the BIOS's settings a read of 1, 2 and 4 bytes takes, by the rule: BIOS ROM and Expansion 1 8, 14 and 26; Expansion 2 12, 27 and 57; Expansion 3 7, 7 and 11; the CD 9, 15 and 27; the SPU 19, 19 and 39.
In reads **bits 0 to 3 (the write delay), 9 and 13 do nothing.**
So COM0 and COM2 lengthen only what comes after the first bus cycle. A lone byte read doesn't get longer by them.
psx-spx: gives a formula "somehow like so", in which COM0 and COM2 lengthen the first bus cycle too. Its current text adds that the COM0 term of the first access doesn't hold as written. With the constant that fits best it gives 86 of the 300 single reads of `exp1-read`. Its access time in bits 4 to 7, the 16-bit bit and COM3 as a minimum are right.
Corrected 2026-12-25: a draft of this finding left out that its pairs with a RAM read weren't checked, and its rule for "another region" was wrong for them.
Not covered: stores; the bracket of finding 62; the settings of Expansion 3, the SPU and the BIOS ROM were not varied (the SPU's in no test here, the ROM's neither). In Expansion 1 the SCPH-1001 had a cartridge, the others nothing.
Sure: 3 units, 15 logs.
Noticed by: programs that write their own values to these registers, as many games' libraries do for the CD; data read from the BIOS ROM (fonts).
Evidence: exp1-read (1001 ×3, 5501 #2 ×1, 7001 ×1); exp1-read2 (1001 ×3, 5501 #2 ×1, 7001 ×1); slow-read (1001 ×3, 5501 #2 ×1, 7001 ×1).

### 30. COM0 on the CD and the SPU

**COM0 lengthens what follows a bus cycle on the CD's and the SPU's bus: the next bus cycle of the same read, or the wait before the next read. The first bus cycle itself doesn't grow.** 1F801800h with bit 8 of its Delay/Size set (00020943h) and the SPU's 1F801DAAh (200931E1h), above the same loop without the load (so 1 more than "above no-ops"):

| COM_DELAY | CD 8 / 16 / 32 bits | SPU 8 / 16 / 32 bits |
|---|---|---|
| 00001323h (COM0 = 3) | 7.85 / 15.85 / 31.85 | 17.85 / 18.04 / 35.85 |
| 00001325h (COM0 = 5) | 7.85 / 17.85 / 37.85 | 17.85 / 18.05 / 37.85 |
| 0000132Ch (COM0 = 12) | 13.79 / 30.79 / 64.79 | 23.79 / 23.98 / 50.79 |

The CD at the BIOS's settings costs 8.04 / 14.04 / 26.04.
Corrected 2026-12-25: the old title said that a read "grows with COM_DELAY per byte-wide bus access". The first bus cycle doesn't grow. A single read is dearer at COM0 = 12 because this loop comes back to the region too soon: the wait behind a read is COM0 - 3 cycles (finding 59, bit 8 set), and the loop has about 3 to spare. By that rule it pays the rest from COM0 = 7 on, and at 12 about 6 cycles, on the CD and the SPU alike, as the table shows. A draft called these figures "above no-ops".
Sure: 11 units, 38 logs.
Evidence: mem-delay (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 31. ROM loads close together

**A byte load from the BIOS ROM costs about 2 cycles alone; two together cost 9, and one no-op between them makes it dearer.** "Alone" means with twelve instructions behind it that need neither the bus nor the register. Above eight no-ops: alone 1.88; `lbu; lbu` 8.94; with 1 to 4 no-ops between 9.83, 8.94, 7.86, 6.90. A RAM store right behind waits for the read: 6.96, of the loaded register 7.90.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 38 logs.
Evidence: slow-b2b (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 32. The upper half of a 32-bit read from a 16-bit register

**`lw` of a 16-bit on-chip register returns in its upper half the last word read from RAM, by a load or by a line's fill. A store's word shows instead only when the read is the first or second instruction behind the store.** What two tests read in the upper half of I_MASK:

| Before the read | Upper half |
|---|---|
| RAM load of C3C35A00h | C3C3h |
| the same, then two no-ops or a scratchpad load | C3C3h still |
| store of 5A5Axxxxh to a timer, the read right behind it, code in the cache | 5A5Ah |
| the same store 1, 2 or 3 instructions before the read, and the read's own line a miss | 03E0h: the last word of that fill |
| store of A5A5xxxxh to I_MASK, two instructions, then the read | an older word, not A5A5h |
| any of these, in uncached code | 2400h: the instruction two behind the read |

That store's row reads 5A5Ah in 17 of 18 logs, and 0200h in one.
Reads of the BIOS ROM or the SPU between the marker and the read leave no trace either: those rows show neither the marker nor the word read, but one of the program's own.
Two rows of these tests can't tell. `imask-upper` shows 5A5Ah two instructions behind a store to Timer 2's target, and `bus-latch` A5A5h behind one to I_MASK; both programs had loaded that same value from their stack just before.
How long a store's word stays, in cached code (`bv1`, `bv4`). 99AABBCCh was loaded from RAM first, then the store, then no-ops, then `lw` of I_MASK:

| No-ops between store and read | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| 5A5Axxxxh to Timer 2's target | 5A5Ah | 5A5Ah | 99AAh | 99AAh | 99AAh |
| 13572468h to RAM | 1357h | 1357h | 99AAh | 99AAh | 99AAh |
| A5A5xxxxh to I_MASK itself | A5A5h | A5A5h | 99AAh | 99AAh | |

Reads don't touch the kept word. With a read of I_STAT, DICR, GPUREAD, the MDEC's status or Timer 1's count (`bv4`) or a word or byte of the BIOS ROM (`bv2`) between, 99AABBCCh stood there still, read from 1F801820h, which with nothing to give returns the whole word.
A log line of these programs is `VG`, the case, 0 (cold) or 1 (warm), the time and the registers; the word read is in `s4`. What each case asks is in [`generated/busvalue/bvcases.js`](../generated/busvalue/bvcases.js), its instructions in [`bv1.json`](../generated/bv1.json), [`bv2.json`](../generated/bv2.json) and [`bv4.json`](../generated/bv4.json); the program that ran them is `fuzz-all`.
Corrected 2026-12-25: the old page and a draft of this one said "the last word that was on the bus". It is the last one read from RAM. More units, and the rows of `bus-latch`, `bv1`, `bv2` and `bv4`.
Sure: 11 units, 92 logs.
Noticed by: test programs that print whole registers. A program that compares a full word of I_STAT or I_MASK would fail at random on a console too.
Evidence: imask-upper (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); bus-latch (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1); bv1 (1001 ×2, 5501 #2 ×2, 7001 ×2, 7501 ×2, 7502 ×2, 101 ×2); bv2 (1001 ×2, 5501 #2 ×2, 7001 ×2, 7501 ×2, 7502 ×2, 101 ×2); bv4 (1001 ×2, 5501 #2 ×2, 7001 ×2, 7501 ×2, 7502 ×2, 101 ×2).

## Uncached code

### 33. A fetch from RAM through KSEG1

**The fetch of an uncached instruction from RAM costs about 6 cycles.** What loads and stores add is in findings 34 and 55. 2,048 no-ops through KSEG1 take 12,580 cycles, with the refresh; cold through the cache 4,716, warm 2,066. So even code that runs once is nearly three times as quick through the cache.
Corrected 2026-12-25: the title said "whatever the instruction". The test for it holds no-ops only. More units, same numbers.
Sure: 11 units, 18 logs.
Evidence: load-fill (1000 ×1, 1001 ×1, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×4, 7502 ×1, 9001 ×2, 9001 #2 ×2, 101 ×1).

### 34. Loads and stores in uncached code

**A lone RAM load adds 4.3 cycles, a lone store 5.5, an on-chip load nothing.** One group in 16 instructions, above no-ops:

| Group | Cycles | | Group | Cycles |
|---|---|---|---|---|
| one load | 4.28 | | one store | 5.48 |
| two loads, right behind each other | 9.27 | | two stores, right behind each other | 7.42 |
| load, its reader at k = 1 | 6.09 | | load, then store | 10.42 |
| load, its reader at k = 2 | 6.10 | | store, then load | 9.38 |
| load, its reader at k = 3 | 4.30 | | I_STAT load | 0 |
| four loads | 19.61 | | RAM load, I_STAT load right behind, into the same register | 6.09 |
| | | | sixteen loads | 81.84 |

A reader of the loaded register costs about 2 more at k = 1 and at k = 2, and nothing from k = 3 on. In cached code a reader at k = 1 is free (finding 2). A second load into the same register counts as a reader (finding 57); into another one a timer read behind the load costs 1, as finding 55's sum says: 165, against 164 for the load alone and 160 for no-ops.
Finding 55 gives the same from single instructions, less what the refresh adds here.
Extended 2026-12-25: more units, and the rows with a reader.
Sure: 10 units, 28 logs.
Evidence: unc-load (1000 ×1, 1001 ×2, 5000 ×1, 5501 ×2, 5501 #2 ×1, 7001 ×2, 7501 ×6, 7502 ×1, 9001 ×2, 101 ×1); unc-load-phase (1000 ×1, 1001 ×2, 5501 #2 ×1, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1).

### 35. Two timer reads in uncached code

**Two Timer 2 reads right behind each other are 8 cycles apart; no-ops between add 6 each.** For N = 0 to 8 no-ops: 8, 12, 18, 24, 30, 36, 42, 48, 54 (the fastest of all logs). In cached code: 4, 6, 6, 6, 7, 8, 9, 10, 11.
With one no-op or more the 2 cycles of finding 55's rule for a load right behind a load fall away, so the step from 0 to 1 is only 4.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 46 logs.
Evidence: counter-bracket (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×5, 5501 #2 ×6, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).

### 62. Code in the BIOS ROM

**Fetching an instruction from the BIOS ROM costs 26 cycles, the length of a 32-bit read there (finding 59). A load from RAM comes on top.** The BIOS's `setjmp` is twelve stores in a row. Entered later and later, with a scratchpad buffer, it takes 83 cycles for no store, 109 for one, 135 for two and 395 for twelve: 26 a store, the same for each. With a buffer in RAM every store adds 1 or 2 cycles, in turn: 110, 138, 165, 193, 220, 248 for one to six.
The way in and back costs little: 3 ROM instructions called from cached code take 83 cycles between two timer reads, 2 take 57, an empty function in cached RAM 9.
With the function times below, `strlen`'s loop of four instructions, one of them a load, takes 109.7 cycles a character: 26 each and about 6 more.
Most functions of the A0h table run from the ROM, so they are slow. (Those of B0h and C0h run from RAM.) Fastest of the test's runs, on an SCPH-5501 and an SCPH-101:

| Function | Cycles | | Function | Cycles |
|---|---|---|---|---|
| `A(44h) FlushCache` | 37,620 | | `A(2Ah) memcpy`, 256 / 2,048 bytes | 40,938 / 326,112 |
| `A(0Eh) abs` | 126 | | `A(2Bh) memset`, 256 / 2,048 bytes | 27,225 / 216,120 |
| `A(2Fh) rand` | 338 | | `A(1Bh) strlen`, 256 / 2,048 characters | 28,330 / 224,928 |
| `A(33h) malloc`, 64 bytes | 3,038 | | `A(19h) strcpy`, 256 characters | 34,548 |
| `A(4Dh) GetGPUStatus` | 206 | | `A(31h) qsort`, 16 words, reversed | 129,104 |

The call through A0h and the timer reads are in the figures. Those above 60,000 were read with a clock of 8 cycles a step. (The source is `hwtests/bios-census`, built for one version of these functions.)
Explanation: every ROM instruction is four 8-bit bus cycles.
Corrected 2026-12-25: a draft said that an instruction costs 26, whatever it does. The stores, no-ops and additions tried do; a RAM load doesn't.
Sure: the 26 cycles 3 units, 3 logs of `rom-stores` and 2 of `rom-edge`. The functions' times two other units, one log each.
Noticed by: games that call the BIOS's `memcpy`, `strlen` or `rand` in a loop; loading screens; start-up.
Evidence: rom-stores (1001 ×1, 7001 ×1, 9001 ×1); rom-edge (7001 ×1, 9001 ×1); bios-census-b83b8b64 (5501 #2 ×1, 101 ×1).

## Windows, bus errors and COP0

### 36. Where a bus error is taken

**In cached code the exception comes one to four instructions late, and EPC points behind the access.** Instructions from the access to EPC, by the word of the line the access sits in:

| Code | word 0 | word 1 | word 2 | word 3 |
|---|---|---|---|---|
| uncached | 1 | 1 | 1 | 1 |
| cached, the line is in the cache | 2 | 2 | 2 | 2 |
| cached, the line is being filled | 2 | 1 | 4 | 3 |

So 1 means that EPC is the next instruction, and what lies between has run. A `lw` past the ROM's window, a `lbu` from a hole in the I/O area and a `sw` to addresses from 08000000h on give the same.
Two warm rows of `lw` at 08000000h came later in some logs: 5 instructions behind at word 0 in 18 of 38, 9 at word 2 in 14. They aren't in the table.
Extended 2026-12-25: more units, same numbers.
Sure: 11 units, 38 logs.
Noticed by: a handler that skips the access by adding 4 to EPC skips something else.
Evidence: bios-window (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 37. CAUSE bits 28 and 29 at a bus error

**They hold bits 26 and 27 of the instruction at EPC + 4, not a coprocessor's number.** The faulting access is followed by `ori` and `xori` in turn. CAUSE reads 1000001Ch when an `ori` stands at EPC + 4 and 2000001Ch when a `xori` does; between no-ops it reads 0000001Ch. Over all logs 2,280 of 2,280 rows follow the rule, the late ones of finding 36 with them: where EPC lies 9 instructions behind, the instruction after it is a no-op, and CAUSE reads 0000001Ch.
psx-spx: gives them a meaning only at Coprocessor Unusable.
Corrected 2026-12-25: the old page said "the instruction in hand", which nobody can program. It is the one behind EPC. More units, same values.
Sure: 11 units, 38 logs.
Noticed by: test programs that compare the whole of CAUSE.
Evidence: bios-window (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 38. The BIOS ROM's window

**The size field of 1F801010h (bits 16 to 20) gives the ROM a window of 2^N bytes. Past it is a bus error; inside it the 512 KB chip repeats.** From BFC00000h:

| N | Window | BFC40000h | BFC80000h | BFD00000h | BFE00000h |
|---|---|---|---|---|---|
| 12h | 256 KB | bus error | bus error | bus error | bus error |
| 13h (BIOS) | 512 KB | ROM | bus error | bus error | bus error |
| 14h | 1 MB | ROM | mirror | bus error | bus error |
| 15h | 2 MB | ROM | mirror | mirror | bus error |
| 16h | 4 MB | ROM | mirror | mirror | mirror |

psx-spx: the same.
Extended 2026-12-25: more units, same results.
Sure: 11 units, 38 logs.
Evidence: bios-window (1000 ×1, 1001 ×1, 5000 ×7, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1).

### 60. The expansion regions' windows

**Expansion 1, 2 and 3 obey the size field in the same way: an access whose aligned address lies 2^N bytes or more from the region's start is a bus error (exception 7).** Tried on 682 rows of address, width and setting, with 19 settings; the rule holds for 682. An unaligned width counts by its own start: with a window of one byte, a word read at the region's start still works.
At the BIOS's settings Expansion 2 (1F802000h) has 128 bytes, Expansion 3 (1FA00000h) one byte and so one word, Expansion 1 512 KB. On a console without hardware in the port no exception comes inside the window: the bus reads FFh. (The SCPH-1001's logs of `exp-window` had a cartridge in the port, whose first byte reads 6Ch or 50h.)
A load that ends in a bus error takes 36 cycles in Expansion 2 and 36 in Expansion 1, with the test's short handler.
psx-spx: the same rule in one sentence, without the alignment.
Corrected 2026-12-25: a draft counted the logs with a cartridge as evidence for the empty port.
Sure: the windows 2 units, 4 logs; the empty port's FFh 3 units, one log each.
Noticed by: programs that look for hardware at a wrong address. With no handler for the exception a console hangs where an emulator without windows runs on.
Evidence: exp-window (1001 ×2, 7502 ×2); exp1-open1 (7502 ×1, 9001 ×1, 101 ×1).
Left out: exp1-open1 1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1 (a cartridge was in the expansion port).

### 61. RAM_SIZE's eight memory maps

**Bits 9 to 11 of 1F801060h choose which megabytes answer as RAM, which read FFFFFFFFh and which are bus errors.** Read every 256 KB up to 16 MB, upwards and downwards. In the table a letter is one megabyte: 1 and 2 the RAM's first and second megabyte, F reads FFFFFFFFh, - bus error from there on. Bit 8 was set throughout, as the BIOS has it.

| Bits 9 to 11 | Megabytes from 00000000h |
|---|---|
| 0 | `1 -` |
| 1 | `1 2 1 2 -` |
| 2 | `1 F 1 F 1 -` |
| 3 | `1 2 1 2 F F F F -` |
| 4 | `1 2 -` |
| 5 (BIOS) | `1 2 1 2 1 2 1 2 -` |
| 6 | `1 2 F F 1 2 F F 1 2 -` |
| 7 | `1 2 1 2 1 2 1 2 F F F F F F F F` |

Bit 9 is the lowest of the three.
The BIOS writes 0B80h on the SCPH-1000 (read by `machine-id`) and 1001 and 0B88h on the others, both the map with four copies of the 2 MB.
Explanation: bits 9 and 11 give the first bank's size (1, 4, 2 or 8 MB for maps 0, 1, 4 and 5). Bit 10 switches a second bank on, whose size bits 8 and 11 give in the same way: with bit 8 set, 4 MB for maps 2 and 3 and 8 MB for 6 and 7. No chip is in it, so it reads FFh. The address bit right above the first bank's size picks the bank: in maps 2 and 6 the banks therefore alternate, and the bus errors begin at the sum of both sizes.
psx-spx: gives both sizes and the bit that picks the bank (its page on the memory control registers). For bit 8 set that is this whole table.
Not tried: bit 8 clear, and the SCPH-1000, where only the value of the register was read.
Corrected 2026-12-25: a draft of this finding gave bit 10 the second bank's size and said that psx-spx didn't explain maps 2 and 6.
Sure: 7 units, 14 logs, all alike.
Noticed by: programs that look for more RAM by writing past 2 MB. On a console with 0B88h they find copies up to 8 MB and must catch the exception after it.
Evidence: ram-window2 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); ram-window1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1).

### 39. Running code from I_STAT and I_MASK

**A jump to 1F801070h runs I_STAT and I_MASK as instructions. The upper half of each is the last word read from RAM (finding 32), so how it ends depends on the program before it.** The word behind them, 1F801078h, is an instruction bus error (exception 6) if the CPU gets that far:

| What came before the jump | Exception | EPC |
|---|---|---|
| `cpu-code-in-irq`, a bare jump and one behind a copy | 6 | 1F801078h |
| the cache line with the jump ends in a no-op, or a no-op's word was just loaded | 6 | 1F801078h |
| the line ends in a `jal`, or a `jal`'s word was just loaded | 6 | 1F801074h, and `ra` is changed |
| ps1-tests' own case | 4 in 45 of 46 logs, 6 in one | 1F801070h, in the one 1F801078h |

Copying a `jr ra` there first doesn't help: storing the word clears bits of I_STAT instead. In ps1-tests' case I_STAT then read 8C420001h, which is a `lw` from an odd address: that is the exception 4.
**On the SCPH-1000 the test sees something else:** a data bus error (exception 7) at EPC 00000C9Ch, inside the kernel's RAM. That is a second error, made by the exception handler of its BIOS (version 1.0): when bits 2 to 5 of the program's `v0` are 0, that handler reads the word at EPC, and in the hole this read fails as well. The first exception isn't seen then, and nothing speaks against the same instruction bus error as elsewhere. This follows from the ROM's code and fits the steps of `code-in-io-irqsplit`; it wasn't tried. Why the console never came back in both logs of `cpu-code-in-irq` isn't explained by it.
Corrected 2026-12-25: the old page said that all consoles stop at 1F801078h. That is true for one program's residue only. A draft said that the SCPH-1000 gives no instruction bus error there; the logs don't show that.
Sure: 11 units, 93 logs. The SCPH-1000's part is one unit.
Noticed by: ps1-tests' `cpu/code-in-io`, which hangs on consoles for this reason.
Evidence: cpu-code-in-irq (1000 ×2, 1001 ×1, 5000 ×6, 5501 ×3, 5501 #2 ×6, 7001 ×6, 7501 ×6, 7502 ×1, 9001 ×4, 9001 #2 ×2, 101 ×1); code-in-io-safe (1001 ×6, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1); code-in-io-irqsplit (1000 ×1, 1001 ×1, 5501 #2 ×3, 7001 ×1, 7502 ×3).

### 66. Running code from other registers

**A register that holds a word gives it to an instruction fetch as well. Through KUSEG and KSEG0 it is even cached, through KSEG1 each fetch costs 4 cycles.** `jr ra; nop` in DMA channel 0's BCR and CHCR, called from cached code; cycles a call, the call's own 2 included:

| Code in | First entry (2 words) | One word earlier (3 words) |
|---|---|---|
| RAM, cached | 4.06 | 5.06 |
| registers, KUSEG | 4.06 | 5.06 |
| registers, KSEG0 | 4.06 | 5.06 |
| registers, KSEG1 | 10.03 | 14.03 |
| RAM, KSEG1 | 14.15 | 20.28 |

Where it goes wrong: the scratchpad gives an instruction bus error at once (EPC 1F800000h), the MDEC's ports on the third word (1F801828h). Code in an SPU voice's registers and in the DMA control registers runs.
psx-spx: the scratchpad can't be executed; it says nothing about registers.
Sure: the times 4 units, 6 logs; which code runs 10 units, 46 logs. They hold no SCPH-1000; a sister test, `code-in-io-rest`, froze there in the SPU case.
Noticed by: ps1-tests' `cpu/code-in-io`.
Evidence: code-in-io-time (1001 ×1, 5501 #2 ×2, 7001 ×1, 101 ×2); code-in-io-safe (1001 ×6, 5000 ×7, 5501 ×6, 5501 #2 ×3, 7001 ×6, 7501 ×8, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×1).

### 63. An interrupt that was waiting when it is unmasked

**After the store to I_MASK that lets a waiting interrupt through, 3 more one-cycle instructions run before it is taken, if the store's line is in the cache. While that line is being filled it is 2, 1, 4 or 3, by the store's word in it. A slower instruction right behind the store can make it 1. RAM stores that wait ahead of it add up to 10.** A VBlank is already in I_STAT; then a store to I_MASK and a row of `addiu`. How many of the `addiu` still run, with the store queue empty:

| The store's line | word 0 | word 1 | word 2 | word 3 |
|---|---|---|---|---|
| is in the cache | 3 | 3 | 3 | 3 |
| is being filled | 2 | 1 | 4 | 3 |

The second row is finding 36's for a bus error in a cold line. In the first pass of `irq-unmask3`, with every line cold, it gives 28 of 28 sequences in every log: the 16 without RAM stores (0 to 15 no-ops before the store), and the 12 with two RAM stores and 4 to 15 no-ops. With 0 to 3 no-ops the two RAM stores are still waiting.
In its later passes the sequences read 3, but for a few that keep the cold number (at 0, 1, 2, 4 and 15 no-ops before the store; behind two RAM stores at 8, 11, 14 and 15, and in two logs once at 12): their lines are thrown out again between the passes, most of them by the test's other sequences.
The other tests fit: `irq-unmask`'s `sw` stands at word 2 and gives 4, `irq-unmask2`'s at word 1 and gives 1, an `sh` at word 0 2 the first time and 3 later. Why the first two show the cold number in every pass isn't known.
**What stands behind the store matters.** The table is for `addiu`. In `irq-unmask2` a `mult` and its `mflo`, or I_STAT reads and `addiu` in turn, make it 1 in every pass. RAM loads and `addiu` in turn make it 2 the first time and 1 later. One RAM load with only `addiu` behind it makes it 7 the first time and 3 later. In a row of taken branches the interrupt always comes in a delay slot.
**With RAM stores ahead of it** the store to I_MASK reaches the bus later. Two of them make 6, 5, 4 and 5 instructions at 0 to 3 no-ops behind them, three 3 to 13, mostly 8.
In uncached code one instruction runs: the interrupt comes sooner, counted in instructions, since six cycles pass with each.
A case from a game (MLB 99): `lhu` from I_MASK, `sh` to I_MASK, `jr ra`, no-op. There one instruction runs, the `jr`, and the interrupt comes in its delay slot: EPC is the `jr`, BD is set.
psx-spx: nothing about it.
Corrected 2026-12-25: a draft of this finding said that no rule gives these numbers, and that the code was cached in every row. It wasn't. The next one left out that the numbers are for one-cycle instructions.
Sure: 7 units, 31 logs.
Noticed by: MLB 99, which later uses what the interrupted address left in a register; any code that unmasks and returns.
Evidence: irq-unmask3 (1000 ×1, 1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); irq-unmask (1000 ×1, 1001 ×1, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1); irq-unmask2 (1000 ×1, 1001 ×1, 5501 #2 ×2, 7001 ×1, 7501 ×2, 7502 ×2, 101 ×1).

### 64. COP0's registers

**`mfc0` from registers 0, 1, 2, 4 and 10 is a reserved instruction (exception 0Ah). 3, 5 to 9 and 11 to 15 can be read.**
- **CAUSE:** of bits 8, 9 and 11 to 15 only 8 and 9 can be written: writing FFFFFFFFh leaves 0300h of them. The test doesn't look at the others.
- **BadVaddr** is set by address errors only: exception 4 for an unaligned `lw`, `lh` or `lhu`, 5 for `sw` or `sh`. It is the access's address, and it stays through later exceptions of other kinds.
- **PRID** is 0 on the SCPH-1000, 1 on both SCPH-1001s and 2 on all others:

| Console | PRID | Logs |
|---|---|---|
| 1000 | 0 | 4 |
| 1001 | 1 | 12 |
| 1001 #2 | 1 | 3 |
| 5000 | 2 | 13 |
| 5501 | 2 | 25 |
| 5501 #2 | 2 | 3 |
| 7001 | 2 | 6 |
| 7501 | 2 | 14 |
| 7502 | 2 | 1 |
| 9001 | 2 | 11 |
| 9001 #2 | 2 | 2 |
| 101 | 2 | 1 |

- **COM_DELAY** (1F801020h) keeps bits 0 to 17; the rest reads 0. **The scratchpad** has 1 KB; the word at 1F800400h is a bus error (7).

psx-spx: the same for the registers, CAUSE and COM_DELAY. For PRID nocash's own text has 1 for the CXD8530BQ and CQ and 2 for the CXD8606CQ; the later page has the 2 only.
Sure: PRID 12 units, 95 logs. All the rest 7 units, one log each, no SCPH-1000 among them.
Noticed by: programs that tell the CPU's revision; test programs.
Evidence: cop0-vals1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×1, 7502 ×1, 9001 ×1, 101 ×1); machine-id (1000 ×4, 1001 ×12, 1001 #2 ×3, 5000 ×13, 5501 ×25, 5501 #2 ×3, 7001 ×6, 7501 ×14, 7502 ×1, 9001 ×11, 9001 #2 ×2, 101 ×1).
Left out: machine-id 5501 ×2, 7501 ×2, 9001 ×2 (an earlier build of the test that didn't print PRID).

### 50. The writable bits of SR

**Of the bits tried, F04DFF3Ch can be written; the others read 0.** Bits 20, 21, 23 to 27 and 6 and 7 stay 0, so there is no reversed byte order (bit 25). Bits 0, 1 and 17 were left out, so that nothing could hang.
psx-spx: lists bits 20, 21 and 25 with their R3000A meanings and a question mark at 25. On consoles all three are fixed at 0.
Extended 2026-12-25: seven units instead of one, all the same. This is no longer a finding from one console.
Sure: 7 units, 11 logs.
Noticed by: test programs.
Evidence: sr-mask (1000 ×1, 1001 ×2, 5501 #2 ×3, 7001 ×1, 7501 ×2, 7502 ×1, 101 ×1).

### 65. The execution breakpoint sees every word

**BPC fires on any word of a cache line, whether the line is being filled, in the cache, or uncached.** It fired three times of three, with EPC the word's own address: at each of the four words with the line cold, hot, and through KSEG1, and at words 2 and 3 of a cold line entered at word 2.
The setting was BPCM = FFFFFFFFh and DCIC = E1800000h; the CPU goes to 80000040h.
psx-spx: gives the condition, not whether the cache matters.
Sure: 3 units, 3 logs.
Noticed by: cheat devices, which hook a game with this breakpoint, and debuggers.
Evidence: cpu-brk-line (5501 #2 ×1, 7501 #2 ×1, 9001 ×1).

## Open

- **How long a new interrupt takes.** Finding 63 is about one that was already waiting. From the moment I_STAT changes to the handler's first instruction nothing here was measured. A test would let a timer reach its target at a known cycle and store the EPC, one no-op more each time.
- **A store or a line's fill first?** Rules 4 and 9 of finding 54 settle most of it: stores in a row (`cold-save`), a store between two loads (`cold-lsl`). What they still get wrong is in the random blocks of `cold-fresh`, `cold-slot`, `cold-blocks` and `full-queue`, and above all in `cold-ties`, blocks picked because such models fail there: 269 of 316 exact. Ruled out: "at the end of the running store block the bus chooses once between a read and the fill". It is worse on every one of the cold grids. `blocks.js` prints each miss with its block (`SHOW=1`).
- **How long an on-chip store keeps its place** (finding 53, rule 8). The rule says 3 cycles. 4 cycles, and 3 only right behind another on-chip store, fits better: `next-rules` 1,258 of 1,356 for 1,206, `cold-fresh` 1,728 for 1,716, `warm-blocks` 1,661 for 1,658; `three-rules` loses 2, and nothing else moves. ("Right behind" is taken here as 2 cycles after its start.) Always 4 is wrong: `gp0-store` and `slow-store` lose. The idea was read off `next-rules` itself, so it needs a test of its own before it is a rule.
- **A rule that is still missing.** Another program for the same tests, written apart from this one, was compared with it number by number. In 157 places both give the same wrong number, so something is missing from both. Most are in four tests: 48 in `cold-fresh`, 31 in `cold-ties`, 22 in `full-queue` and 32 in `three-rules`. And 66 numbers of `cold-slot` and 12 each of `cold-jump` and `cold-entry2` are right only in that other program. These are leads, no more, and only the writer has counted them.
- **What `full-queue` still shows wrong** (finding 53): 1,574 of its 1,600 numbers are exact. The others are in 15 of its 510 result lines, from 11 of its 255 blocks. No rule has been looked for in them yet; `blocks.js` prints them.
- **Four and more stores in a row in uncached code** weren't timed (finding 55). Of three only two pair up.
- **Seven, nine or eleven stores in one 1 KB** in a loop (finding 16) don't come out exactly by finding 53's rules, and two of the sequences of `ram-store-io5` read 10 cycles more than they give, as if they always met a refresh.
- **Loads and stores through KSEG1 and the store queue.** psx-spx says that any of them empties the queue first. For reads of on-chip registers behind stores to such registers it is so (finding 53, rule 10). The likely rule for the next edition is wider: a load through KSEG1 waits for every older store, stores to RAM too. The programs `gtwait1` to `gtwait6` have a load of RAM through KSEG1 behind up to four stores to RAM. Worked out with the GTE's rules added, 567 of their 690 cold times come out if the load waits only as rule 10 says, and 629 if it waits for all; the cached times are exact either way. (Every program is taken to start with the same refresh, which adds 3 cycles; it was fitted to these logs.) In `next-rules` the two forms part in 22 result lines, register reads behind stores to RAM: the wider one is right in 20, the present one in none, and in all it gives 1,248 numbers instead of 1,206. But that test had been read by then, and no unseen one was left to judge the wider rule by, so it isn't in the rules. The tests of findings 16 to 20 touch RAM through KSEG0. The same tests with KSEG1 addresses would settle it.
- **One reading of `imask-upper`** (finding 32), a store to Timer 2's target seen through KSEG0, is 5A5Ah or 8001h, on the same consoles. Both are words the program had just loaded.
- **Two warm rows of finding 36** (`lw` at 08000000h): the exception comes 2 instructions behind in most logs and 5 or 9 in others, again on the same consoles.
- **RDPRI, NOPAD, BGNT and INTP** (FFFE0130h bits 12 to 15) and RAM_SIZE bits 0 to 6 were not changed by any test here. psx-spx says that INTP, RDPRI and NOPAD change no timing.
- **How long a store holds a slow region's bus.** Finding 59 is about reads. Finding 9 gives what stores cost in a loop.
- **Bits 0, 1 and 17 of SR,** user mode, data breakpoints and the masks of BPC.
- **The SCPH-1000 and 1F801078h** (finding 39): the explanation comes from its BIOS's code. A test with bits 2 to 5 of `v0` set at the jump would show the first exception.
- **RAM_SIZE with bit 8 clear** (finding 61).

Settled since the old page: the delay-slot store of `refresh-store7` (finding 67), and the results that had come from one console (findings 14, 15, 25 and 50).


## Moved to other chapters

These findings of the first edition were worked out anew there:

- **[The GTE](gte.md):** 10, 46, 47, 48, 49 and 52, under the same numbers.
- **[DMA](dma.md):** 40, 41, 42 and 43, now D40 to D43.
- **[Timers](time.md):** 44, 45 and 51, under the same numbers.

`cpu-extras` also holds rows for the GTE; those belong to that chapter.


### Tests this page does not use

In the public checkout are 263 more tests of the CPU, the bus and memory that have a log and their source and aren't cited here. Most are steps on the way to a test that is cited, or mix the CPU with DMA or the GTE. Of about 50 of them a part of a log was read beside the findings, and nothing seen there contradicts them. None was scored against the rules, so they may hold cases where the rules of findings 53 to 55 fail. 60 more have logs but no source there and can't be cited.

## What cost us the most time

**A load's price.** We first charged each load its region's time in full and nothing afterwards, which fits a plain loop of loads. Then a bus recording showed readers of a loaded register running later than that, and other code earlier. `load-use` moved the first reader of the register step by step and showed why: the same `lw` costs 2 to 6 cycles, by what the code behind it needs. The well-known access time table gives one loop's figure (findings 2, 27 and 53).

**A table that prints 5.7 and means 5.07.** ps1-tests' access time program leaves out the zero behind the point. Read as printed, 16-bit loads from RAM look dearer than 32-bit ones. They cost the same (finding 27).

**Two loads, one register.** We had a rule early that a load right behind another waits a cycle more when both load the same register. It fitted those rows, but it was only one case of a wider one, and what it didn't cover stayed open as oddities: `refresh-store7` showed one cycle more for a store standing between two such loads, and the old page listed it as an effect without an explanation. The wider rule is that the CPU compares register fields, and a load has its target in one. It explains all of that test's rows (findings 57 and 67).

**Which words a cold loop leaves in the cache.** A cold loop costs the same on its way out after two passes as after one, although the second pass should find its code in the cache. So we took the branch's line to be incomplete, cut short by the branch. The first test that read the words back left its loop through that same line, and so filled it again itself. `icache-iblksz1` then planted a `jr ra` in the word entered: the words behind it were there although nothing had run them. What costs the time is the jump, which waits for the whole line (findings 12, 54 and 58).

**Ten cycles that belonged to a line further on.** A store and a timer read, both cached, cost 10 cycles more on a loop's last turn. Three tests looked for a word the store had thrown out of the cache; none was missing. The line that cost the time was the next one, which the loop fell into for the first time while the store was still waiting. In cached code, look at what is fetched a few instructions later before you suspect the instruction you time (finding 54).

**A refresh that costs 10.** Loops of stores to several rows lost about 10 cycles a refresh, although it is only 5 long. Charging every waiting store some cycles more fitted those loops and broke three other tests. A loop's mean can't say where in a run of stores the refresh falls. `refresh-store` moved a single run over it cycle by cycle: in the middle of a store it cuts the run, which must start again; anywhere else it doesn't (finding 24).

**A breakpoint that never fired.** A cheat cartridge's hook on one instruction of a game didn't come, and the suspicion was that BPC sees only fetches from memory, not from the cache. `cpu-brk-line` tried every word of a line cold, hot and uncached: it always fires (finding 65). The reason had to be somewhere else.

**A test that hangs where the author's console passes.** ps1-tests' `cpu/code-in-io` stopped on several of our consoles right after its third case. We first suspected our loader, which also uses the interrupts. But `cpu-code-in-irq`, the fourth case alone, ran through. That case jumps into I_STAT, and the upper half of what is fetched there is the last word read from RAM. When that makes a `jal`, the return address is gone, and `code-in-io-safe` caught two (findings 32 and 39).

**A hang that was a window.** A random program with one `lb` from 1F8025F5h froze two consoles, and only a search through the program's instructions led to that one. The address lies in Expansion 2's area, so nothing seemed wrong with it. But the BIOS gives that region a window of 128 bytes, and past it is a bus error, which the program didn't handle (finding 60).


## Against other emulators

What two emulators do differently from the consoles, read in their source, **by reading, not run**. Only points that stand in one place of the source and that software could notice.


### A1. PCSX-Redux

**Commit bcf5b3ea403926dd17688ab152bd28d552cd4efc, `src/core`.** Its interpreter follows the consoles in much of this chapter: the load delay's values (56), multiply and divide that take over (8), the cache's valid bits (58), where bus errors come from, SR and CAUSE. What differs:

| Where | What it does | Consoles |
|---|---|---|
| `execBlock` | every instruction costs 2 cycles, one from the BIOS ROM 22; a cold line and uncached RAM add nothing | findings 11, 53, 55 and 62: 1 cycle warm, 5 more a cold line, 6 an uncached instruction, 26 from the ROM |
| `Memory::read8`, `read16`, `read32` | a load costs 1 cycle on top of that, from any region | findings 2, 27 and 59: by region, and by what follows the load |
| bus errors | EPC is always the next instruction | finding 36: 1 to 4 behind the access in cached code |
| `Memory::setLuts` | RAM_SIZE maps the first bank only: map 2 answers in the first megabyte and reads FFh behind it | finding 61: the first bank answers again behind the second |
| `R3000Acpu::readICache` | with IBLKSZ 0 a miss at word 1 makes only word 1 valid | finding 58: words 1 to 3 |
| the read of 1F801074h | returns I_MASK with 0 above | finding 32: the last word read from RAM, or a store's right behind it |
| `InterpretedCPU::psxMFC0` | returns a value for registers 0, 1, 2, 4 and 10 | finding 64: reserved instruction |

### A2. DuckStation

**Commit b09d761f37907686ed7598c05eefd361e4cc29f0, `src/core/cpu_core.cpp` and `bus.cpp`.** What differs:

| Where | What it does | Consoles |
|---|---|---|
| the handlers of `mult`, `multu`, `div`, `divu`, `mthi`, `mtlo` | wait for a multiply or divide that still runs | finding 8: they take over at once |
| `RAMReadHandler` | every RAM load stalls the CPU for 6 cycles | finding 2: 2 cycles when nothing needs it, up to 6 when something does |
| the handlers of on-chip registers | every load stalls for 2 cycles | finding 53: it runs beside the code |
| `GetICacheFillTicks` | a line's fill from RAM costs a cycle a word | finding 11: 5 cycles more than warm for a whole line, 8 when it jumps out at word 0 (finding 12) |
| `CalculateMemoryTiming` | COM0 and COM2 lengthen the first bus cycle | finding 59: only what follows it |
| `MEMDELAY::memory_window_size` | is not used | findings 38 and 60: bus errors past the window |
| RAM_SIZE | both banks answer as RAM | finding 61: the empty second bank reads FFFFFFFFh |
| `SR::WRITE_MASK` | keeps bits 20, 21 and 25 | finding 50: they read 0 |
