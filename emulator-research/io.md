# Controller ports, memory cards, Multitap and serial ports

What a PlayStation's controller and memory card port (SIO0) and its serial port (SIO1) do on the wire: when flags change, when a pad or a card answers, how a memory card reads and writes, how the PocketStation differs, and how two consoles talk to each other. Everything was measured on real consoles with test programs. **Most of what happens on SIO0 is the accessory's doing, not the console's.** So each finding says which accessory answered, and how well we know that.

Each finding names its tests (`hwtests/<name>`) and its logs (`consoles/<model>/<session>/<name>-...txt`; for tests between two consoles `two-consoles/<session>/<name>-SCPH-<model>.txt`). Findings 1 to 19 stood without numbers on the ports page of 2026-10-27 and are numbered here in that page's order; 20 to 33 are new. A line that starts with "Corrected" or "Extended" says what changed.

`io.json` holds the same findings for programs to read. For every number it names the logs, the way to get the number out of them, and, where one line of a log holds the number, that line. `node check.js io` opens the logs again and checks every number. `io/sampler.js` holds the rule of finding 30 as code.

**Who checked what.** An AI wrote this chapter from the logs and the tests' sources. Two more AI readers, who had not seen it before, then checked each finding against the logs and sources, one reader each. They found a real fault in 21 of the 33 findings: a length given in the wrong unit, a condition left out, a count too high. The same two then read the corrections and found five of them still wrong, above all the rule for a new start in finding 30. These are corrected as well. A third AI reader, who had never seen the page, then checked what that last round had changed and found one more sentence to correct, on pads that answer 00h (Open). **No human has read the page against the logs.** `check.js` checks numbers, not sentences.

## What an emulator should do

1. **Raise the receive flag about 1,430 cycles after the write at BAUD 0088h** (1,334 to 1,495, by the place of the baud timer), and /ACK later still. (1)
2. **Give each accessory its own /ACK time.** A digital pad's comes at one place a byte, a DualShock's in digital mode at one of two, which move with the pause before the byte. (2, 28)
3. **Keep JOY_STAT bit 7 a level:** low for some 42 to 104 cycles, by accessory and console. Bit 9 is the latch. (3)
4. **Hold back a Sony card's /ACK of byte 7 of a read:** 32,000 or 57,000 cycles, by card. The byte itself, 5Ch, comes on time. (4, 20)
5. **Take the pad's select away with a JOY_CTRL reset, not the card's /ACK:** a card's comes all the same if its byte was in. (24)
6. **Read JOY_MODE back with 013Fh, JOY_CTRL with 3F2Fh.** (25)
7. **JOY_MODE bit 5: 0 is odd parity, 1 is even.** A bad parity bit sets JOY_STAT bit 3, on received bytes. (26)
8. **Let a DualShock act on 43h at the last byte of its own reply:** it leaves config mode with the ninth byte, not the fifth. (27)
9. **Store a memory card write at the byte that answers 5Dh, if the checksum was right,** and judge the checksum before the sector number. Keep the card silent for some 10 ms after a write. (22)
10. **Answer the Multitap's full read after a request through slot B too.** (7)
11. **SIO1: SR.0 one bit after the write, SR.2 after the stop bit, the byte in the FIFO in the middle of the first stop bit.** (9)
12. **SIO_STAT bits 11 and up:** count down once a cycle from BAUD / 2. (15)
13. **An overrun overwrites the newest entry:** the first seven bytes and the last one stay. (10, 33)
14. **Hold a byte written while CTS is off** and start it about one bit after CTS comes on (241 to 324 cycles at 288 a bit, 622 at 576). One or two bytes still arrive after the receiver drops RTS. (13, 31)
15. **Take the start bit's first sample between a tick early and the middle,** by where the start edge falls in the receiver's tick. After every stop bit wait two ticks (a tick is BAUD cycles), then take a low line as a new start edge. If it is high at the first sample, there was no start. (30)
16. **Keep SIO_CTRL bit 7 only while the factor in SIO_MODE isn't 0;** a factor of 0 clears it for good. (29)


## Contents

- **What an emulator should do**
- **Conventions**
- **The port itself**
  - 1: The receive flag
  - 5: An empty port
  - 28: What the /ACK is timed from
  - 2: The place of a pad's /ACK
  - 3: How long /ACK stays low
  - 24: A port reset while an /ACK is on its way
  - 25: What the SIO0 registers read back
  - 26: Parity on SIO0
- **Memory cards**
  - 20: How long a card fetches a sector
  - 4: A Sony card's bytes in a read
  - 21: Get ID (53h)
  - 22: When a card stores a write
  - 23: A third-party card that breaks the rules
- **Pads and their config mode**
  - 6: A DualShock's config replies and its ANALOG button
  - 27: When config mode ends
- **The Multitap (SCPH-1070)**
  - 7: Full mode without a pad in slot A
  - 8: The tap's own bytes
- **The serial port SIO1**
  - 9: When SR.0, SR.2 and the byte come
  - 10: The receive FIFO
  - 11: SIO1's interrupts
  - 12: DSR and CTS
  - 13: CTS and the transmitter
  - 14: A new BAUD while a byte is under way
  - 15: The timer field of SIO_STAT
  - 29: SIO_CTRL bit 7, and what the registers read back
  - 30: Where the receiver samples a bit
  - 31: After RTS drops, and after it comes back
  - 32: The highest rate tried
  - 33: Overrun and round trip between two consoles
- **The PocketStation as the console sees it**
  - 16: Its commands and their times
  - 17: A write to it
  - 18: Its write protection
  - 19: In stand-by
- **Per-console summary**
- **Open**
- **Against other emulators**
- **What cost us the most time**
- **How this page was checked**
- **How to check**

## Conventions

- **Cycles** are CPU cycles (33.8688 MHz), read with Timer 2 on the system clock, interrupts off. A time "after the write" starts when the program writes JOY_DATA (or TX_DATA) and ends when it sees the flag. The poll takes 20 to 40 cycles a pass, in the card tests 48 to 57, so a time is up to a pass late. `pad-ack-slide` alone measures to the cycle.
- **SIO0 runs at JOY_BAUD 0088h** in all tests here unless a finding says otherwise: a bit is 136 cycles, a byte 1,088.
- **Byte 1** is the first byte sent after select: 01h for a pad, 81h for a card.
- **/ACK** is the accessory's acknowledge. JOY_STAT bit 7 shows its level (1 = low), bit 9 is the latch that asks for IRQ7.
- **How we know an accessory:** *named by the owner*: the owner said what was plugged in for that session. *On record*: it stood in the project's list of what is in each console, last checked with the owner on another day. That is weaker: on 2026-12-25 this list and what answered didn't match on five consoles. *Recognised only by its answers*: nobody wrote it down. A finding about a pad's /ACK never uses the /ACK to say which pad it was.
- **Sony card** is an official Sony memory card. Three others appear: the **PSxMemCard**, an SD-card replacement; one **third-party** card, make unknown; and the **PocketStation**.
- **PSone DualShock** is a white DualShock made for the PSone; **DualShock** alone is the older one.
- **Units:** SCPH-1000, 1001, 5000, 5501, 7001, 7501, 7502 (PAL), 9001 and 101. "#2" is a second unit of a model.
- **Nocash's text** is his psx-spx as it came with no$psx 2.3. **The dev text** is the version kept by the psx-spx project on GitHub, branch `master`, looked at on 2026-12-25; `stable` is the older branch.
- "Sure" gives the number of units and logs. An evidence line lists logs as `model ×count`.
- How exactly the two clocks of a console and its partner agree is in [the timing chapter](time.md), not here.


## The port itself

### 1. The receive flag

**JOY_STAT bit 1 rises 1,334 to 1,495 cycles after the write of a byte, whatever answers, or nothing.** The eight bits alone take 1,088. The rest is the wait for the next edge of the baud timer, which runs all the time, plus about two bits. The spread is that wait. An empty port gives the flag at the same time as a full one (finding 5). For the first byte of a pad poll, where the write always meets the timer alike, `pad-ack-hist` saw the flag at 1,421.35 to 1,422.39 cycles in its mean on every console.

Evidence: ack-per-device (1000 ×1, 1001 ×6, 5000 ×7, 5501 ×8, 5501 #2 ×6, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1); pad-ack-hist (1000 ×2, 1001 ×10, 1001 #2 ×1, 5000 ×6, 5501 ×6, 5501 #2 ×13, 5501 #3 ×1, 7001 ×7, 7501 ×8, 7501 #2 ×2, 7502 ×1, 9001 ×12, 9001 #2 ×2, 101 ×8)
Sure: 14 units, 135 logs
psx-spx: it gives the bit time but no time for the flag.
Extended 2026-12-25: the PSone and the SCPH-1000 behave the same.

### 5. An empty port

**A port without an accessory gives FFh, the receive flag, and no /ACK.** Seen in controller port 2 and in card slot 2. That nothing was plugged in there is partly concluded from the silence itself: for the second SCPH-5501 the owner remembered a pad in port 2. The program waited about 4,000 cycles for an /ACK. Don't take FFh alone for "empty": a PocketStation in stand-by answers the same (finding 19), and byte 1 of every pad and card gets FFh too.

Evidence: ack-per-device (1001 ×6, 5501 ×8, 5501 #2 ×3, 7001 ×6, 7501 ×10, 7502 ×1, 9001 ×8, 9001 #2 ×2, 101 ×1)
Left out: ack-per-device 5000 ×7, 5501 #2 ×3 (something was plugged into port 2); ack-per-device 1000 ×1 (nothing was in port 2, but one of 16 polls of its pad side got an /ACK, late and short. Most likely the Sony card in slot 1 sent it, still busy with a read that the test had cut short).
Sure: 9 units, 45 logs

### 28. What the /ACK is timed from

**A digital pad and a PSone DualShock count their /ACK from the end of the byte, not from the write and not from their last /ACK. A DualShock doesn't.** The test waits an extra gap before each write. The write then meets the baud timer at another place, and the byte ends earlier or later. For the first two pads the receive flag and the /ACK move together:

| Extra gap | /ACK after the receive flag, byte 2 | byte 3 | byte 4 | PSone DualShock, bytes 2-4 |
|---|---|---|---|---|
| 0 | 281.90 | 282.97 | 274.03 | 286.27, 284.31, 283.85 |
| 17 | 279.98 | 282.17 | 278.31 | 285.53, 285.96, 283.42 |
| 34 | 281.63 | 278.93 | 278.63 | 287.21, 283.07, 281.54 |
| 102 | 279.32 | 277.72 | 275.30 | 282.13, 283.84, 281.05 |
| 119 | 280.28 | 276.06 | 278.11 | 284.91, 280.44, 280.86 |
| 272 | 278.13 | 276.70 | 278.97 | 283.82, 279.62, 282.45 |
| 680 | 287.47 | 275.12 | 281.51 | 292.10, 280.01, 284.58 |

Mean cycles, Sony digital pad on the SCPH-101 unless named. On the second SCPH-5501 a digital pad gives 287.07 for a gap of 34 and byte 2. For byte 1, which follows the select, it is 307.87 to 310.96 (digital) and 309.04 to 311.43 (PSone DualShock) over all ten gaps. The gaps 51, 68 and 85 are left out of the table: there /ACK and flag, read in separate polls, fell to different sides of a bit edge, so their difference means nothing.

**A DualShock doesn't count from the byte's end.** The longer the gap, the earlier its /ACK, cycle for cycle, until it jumps up by about 240. Byte 2 on the second SCPH-5501, two logs:

| Extra gap | /ACK after the write, byte 2 |
|---|---|
| 17 | 1,760 to 1,791 |
| 34 | 1,736 to 1,767 |
| 68 | 1,704 to 1,735 |
| 102 | 1,664 to 1,695 |

Without a gap, and with one of 680, byte 2 has both places. Two pads that nobody wrote down slide the same way: on the SCPH-7001 from 1,736 at a gap of 34 to 1,672 at 102, on the SCPH-9001 (two logs) from 1,736 to 1,664. **Explanation:** the pad looks for the byte only once every 240 cycles or so, on a clock that it starts with its last /ACK. When a byte ends near such a look, the /ACK falls now before, now after it. That makes the two places of finding 2.

Evidence: pad-ack-gap (1001 ×1, 5501 #2 ×4, 7001 ×1, 9001 ×2, 101 ×2)
Left out: pad-ack-gap 1001 ×1 (no pad answered); gaps 51, 68 and 85, as said above.
Sure: 5 units, 10 logs. The digital pads and the DualShock were named by the owner, the PSone DualShock is on record.
psx-spx: only the driver's time-out. `stable`: "within 100 µs from the last SCK pulse"; the dev text: "about 104 µs from the end of the first byte, or about 76 µs" after later ones.

### 2. The place of a pad's /ACK

**In digital mode a DualShock's /ACK falls in one of two places about 230 cycles apart. A Sony digital pad's and a PSone DualShock's fall in one.** 256 polls a log. The test writes each byte 400 cycles after the last /ACK ended; the table holds for this pause only, because a DualShock's places move with it (finding 28).

| Byte | DualShock, first place | share in it | second place | digital pad | PSone DualShock |
|---|---|---|---|---|---|
| 1 | 1,552 to 1,639 | 6 to 12% | 1,720 to 1,839 | 1,728 to 1,751 | 1,728 to 1,759 |
| 2 | 1,560 to 1,599 | 45 to 52% | 1,800 to 1,831 | 1,712 to 1,751 | 1,712 to 1,751 |
| 3 | 1,520 to 1,543 | 67 to 80% | 1,752 to 1,783 | 1,728 to 1,767 | 1,728 to 1,759 |
| 4 | 1,480 to 1,511 | 12 to 22% | 1,720 to 1,751 | 1,728 to 1,759 | 1,720 to 1,759 |

Cycles after the write, in steps of 8. The DualShock here was in the second SCPH-5501, the digital pad in the SCPH-101; both named by the owner. The PSone DualShock was in an SCPH-1001, on record. In nearly every log of these two one poll of the 256 comes early at bytes 1 and 2. Byte 1's write always meets the baud timer at the same place. The later ones do so within some 30 cycles behind a digital pad's /ACK, but anywhere in a bit behind a DualShock's.

- *More DualShocks.* The white one in an SCPH-5000, named by the owner, has the same two places but another mix: byte 1 came early in 23 to 29% of its polls, against 6 to 12%. So do the pads of 35 logs on seven more units, all from before 2026-10-26, when the owner said that every pad so far had been a DualShock: two places each time, 8 to 30% early at byte 1.
- *The same digital pad kind in three more consoles* (the second SCPH-5501, named by the owner; the third SCPH-5501 and the second SCPH-7501, on record) gives 1,741 and 1,740 for byte 1, where the SCPH-101 gives 1,739.
- *One digital pad is quicker.* The one on record for the SCPH-7001 answers at 1,605, 1,616, 1,605 and 1,607, in one place. Six logs of another test, sixteen days earlier, have it as quick: IRQ7 for byte 1 at 1,626 to 1,635, against 1,760 to 1,772 for the PSone DualShock on the SCPH-1001.

**In analog mode** (one DualShock, second SCPH-5501, 3 logs) byte 1 and bytes 5 to 8 have two places. Bytes 2 and 3 have one, at 1,715 and 1,732. Byte 4 comes at 1,712 to 1,751, and in 2 to 4% of the polls near 1,470. A pad that nobody wrote down, on an SCPH-9001, took the same commands and has the same places (2 logs), but there 2 to 3% of byte 3's polls came near 1,470 too, and 10 to 12% of byte 4's.

Evidence: pad-ack-hist (1001 ×10, 5000 ×6, 5501 ×6, 5501 #2 ×10, 5501 #3 ×1, 7001 ×7, 7501 ×8, 7501 #2 ×2, 7502 ×1, 9001 ×6, 9001 #2 ×2, 101 ×6); pad-ack-hist-analog (5501 #2 ×3, 9001 ×2); sio-joyreset (1001 ×6, 7001 ×6)
Left out: pad-ack-hist 1000 ×1, 5501 #2 ×2, 101 ×1 (no pad answered); pad-ack-hist 1000 ×1, 1001 #2 ×1, 5501 #2 ×1, 9001 ×6, 101 ×1 (nobody named the pad; for the second SCPH-1001 see Open).
Sure: 12 units, 82 logs. Every pad here was named by the owner or on record, but for the SCPH-9001's in analog mode.
psx-spx: nothing on this.
Corrected 2026-12-25: the old page called the two places the way of "a DualShock" on seven consoles. That was right for them, but it read as the port's way, and later sessions named their pads from the /ACK itself. A digital pad and a PSone DualShock have one place.

### 3. How long /ACK stays low

**An /ACK lasts about 42 to 104 cycles, by accessory and also by console.** A test loops until it sees /ACK low, runs N waiting instructions and reads JOY_STAT once more:

| Accessory | console | always low up to N = | never low from N = | length, cycles |
|---|---|---|---|---|
| Sony card | SCPH-101 | 20 | 32 | 43 |
| PSxMemCard | SCPH-7001 | 53 | 65 | 76 |
| PSxMemCard | SCPH-5501 #2 | 66 | 78 | 89 |
| digital pad | SCPH-101 | 70 | 82 | 93 |
| pad nobody wrote down | SCPH-7001 | 69 | 81 | 92 |
| DualShock | SCPH-5501 #2 | 81 | 93 | 104 |
| digital pad | SCPH-5501 #2, port 2 | 81 | 93 | 104 |

N isn't the length in cycles. The loop around the two reads adds 11 more cycles, and the first read sees the /ACK 0 to 11 cycles late. So the length is the last column: "never low from" plus 11, or, the same within a cycle, "always low up to" plus 23. An emulator whose /ACK was set to 96 and 56 cycles prints 85 and 45 here.

**The console has a part in it.** The first SCPH-1020 of finding 20 ran on the second SCPH-5501 and, a day later, on the SCPH-1000. A poll of some 50 cycles a pass missed its /ACK at 1.6% of the data bytes on the SCPH-5501 and 17.1% on the SCPH-1000. So the same card's /ACK is most likely shorter there. And a digital pad and a DualShock measure alike on the second SCPH-5501, while the digital pad on the SCPH-101 is shorter. How much is the console's and how much the unit's is open.

"Sony card" in the table is one card. The second SCPH-1020 holds longer: that poll missed 0 of its /ACKs. A program that looks at JOY_STAT bit 7 every 50 cycles can miss a Sony card's /ACK. Use the latch, bit 9.

Evidence: pad-ack-slide (5501 #2 ×6, 7001 ×1, 101 ×6); card-fetch2 (1000 ×1, 5501 #2 ×3)
Left out: pad-ack-slide 1001 ×1 (nothing answered); card-fetch2 1001 ×1, 7001 ×3, 7501 ×3, 7502 ×3, 101 ×2 (other cards, see finding 20).
Sure: 4 units, 17 logs
psx-spx: "around 100 clk cycles" in nocash's text, "at least 2 µs" (68 cycles) in `stable`, 46 to 155 cycles in the dev text. The Sony card on the SCPH-101 is below all of them.
Corrected 2026-12-25: the old table came from a poll of 37 cycles a pass and gave each accessory one range for all consoles.

### 24. A port reset while an /ACK is on its way

**Writing 0040h to JOY_CTRL doesn't call back a Sony card's /ACK, but it does a pad's.** The test sends one byte, resets the port at a chosen time, selects again and looks for IRQ7. 16 trials a row:

| Reset | card, IRQ7 | pad, IRQ7 |
|---|---|---|
| before the byte is in (200 to 900 cycles after the write) | 0 | 0 |
| at the receive flag | 16 | 0 |
| 60 cycles later | 16 | 0 |
| no reset | 16 | 16 |

The card's /ACK comes also if the port isn't selected again after the reset. The table has the lowest count of any log for a card with the reset at the flag or later, highest for a pad. A reset before the byte is in ends the byte: no receive flag comes and nobody answers. **Explanation:** a pad drops its answer when its select line goes up. The card has taken the byte and goes on.

Evidence: sio-joyreset (1001 ×6, 7001 ×6)
Sure: 2 units, 12 logs. The pads, a PSone DualShock (SCPH-1001) and a digital pad (SCPH-7001), were on record, and so was the SCPH-7001's Sony card. The SCPH-1001's list said "no card"; the project's notes of that day call the card that answered an official Sony one.
psx-spx: nothing on this.

### 25. What the SIO0 registers read back

**JOY_MODE keeps bits 0-5 and 8 (013Fh). JOY_CTRL reads back bits 0-3, 5 and 8-13 (3F2Fh). JOY_BAUD keeps all 16.** Bits 7, 14 and 15 read 0. All logs agree. Bits 4 and 6 of JOY_CTRL, acknowledge and reset, were never written by this test, so that they read 0 is psx-spx's word. Bits 8 and 9, 10 and 11, 14 and 15 went in pairs.

Evidence: sio0-regs1 (1001 ×1, 5501 #2 ×1, 7001 ×1, 7501 #2 ×2, 7502 ×1, 9001 ×2, 101 ×1)
Sure: 7 units, 9 logs
psx-spx: the same bits, listed as used or unused.
Emulators: DuckStation and PCSX-Redux use the same two masks.

### 26. Parity on SIO0

**JOY_MODE bit 5 = 0 means odd parity, 1 means even, and JOY_STAT bit 3 reports a wrong parity bit on what comes in.** **Explanation:** no pad sends a parity bit, and in front of its first answer the line is high, so the console reads a 1. Behind FFh (eight ones) that 1 is a wrong bit for even parity and a right one for odd. The measurement: JOY_STAT bit 3 was set for FFh with MODE 003Dh and not with 001Dh, on every console. Writing the acknowledge bit clears it.

So the test's own labels "E" and "O" are the wrong way round. A pad doesn't follow the extra bit: from byte 2 on its answers come shifted (A0h for 41h) or as FFh, by pad and console, and are useless.

Evidence: sio0-parity1 (1001 ×7, 5501 #2 ×1, 7001 ×7, 7501 #2 ×7, 7502 ×7, 9001 ×7, 101 ×7)
Sure: 7 units, 43 logs
psx-spx: nocash's text has "0=Even, 1=Odd (seems to be vice-versa...?)". It is vice versa. The `stable` text says so for SIO1. Finding 30 shows the same for SIO1.

## Memory cards

The byte numbers count from select: 81h is byte 1, 52h byte 2, the sector number bytes 5 and 6. In a read, byte 7 answers 5Ch, byte 8 5Dh, 9 and 10 the sector number, 11 to 138 the data, 139 the checksum, 140 the end byte 47h.

### 20. How long a card fetches a sector

**A Sony card lets the console wait before it acknowledges byte 7 of a read: 32,288 to 32,570 cycles on most cards, 57,178 to 57,426 on one.** The byte 5Ch itself comes on time; only its /ACK is late. Two SCPH-1020s in the same console, the second SCPH-5501, named by the owner, differ this way, so the time belongs to the card. All cards measured:

| Card | where | /ACK of byte 7 | /ACK of byte 8 |
|---|---|---|---|
| SCPH-1020, first | SCPH-5501 #2, slot 1 | 32,376 to 32,526 | 1,532 to 1,804 |
| SCPH-1020, second | SCPH-5501 #2, slot 2 | 57,178 to 57,426 | 1,570 to 1,760 |
| the first SCPH-1020 again | SCPH-1000 | 32,288 to 32,529 | 1,570 to 1,678 |
| Sony, on record | SCPH-7001 | 32,296 to 32,478 | 1,532 to 1,759 |
| Sony, on record | SCPH-101 | 32,334 to 32,516 | 1,525 to 1,717 |
| not written down | SCPH-7501 | 32,289 to 32,564 | 1,525 to 1,810 |
| not written down | SCPH-7502, slot 1 | 32,289 to 32,570 | 1,525 to 1,812 |
| not written down | SCPH-7502, slot 2 | 32,289 to 32,529 | 1,525 to 1,815 |
| not written down, as a PSxMemCard | SCPH-7001 in November | 1,330 to 1,434 | 1,330 to 1,429 |
| PSxMemCard, on record | SCPH-101 | 1,330 to 1,386 | 1,330 to 1,426 |
| third-party, named | SCPH-7001, slot 2 | 1,795 to 1,944 | 19,902 to 20,052 |
| third-party, by its answers | SCPH-101, slot 2 | 1,795 to 1,953 | 19,871 to 20,024 |

The frames were 0, 1, 2, 63, 64, 512 and 1023, eight reads each; the time doesn't depend on the frame. The third-party card fetches one byte later, at byte 8. The PSxMemCard doesn't fetch at all.

Evidence: card-fetch2 (1000 ×1, 5501 #2 ×3, 7001 ×3, 7501 ×3, 7502 ×3, 101 ×2)
Left out: card-fetch2 1001 ×1 (no card in either slot); an older test, card-fetch, read only the level of /ACK, missed short pulses and broke off most Sony reads. It gives no number here.
Sure: 6 units, 15 logs
psx-spx: "circa 31000 cycles" extra after the seventh byte of a read, "only on original Sony cards, not on cards from other manufacturers". That fits the quicker Sony cards; the third-party card here waits as well, a byte later and not so long.
New. The old page had this as open.
Emulators: DuckStation says in a comment that it has no such wait; PCSX-Redux has none either.

### 4. A Sony card's bytes in a read

**Outside the fetch a Sony card acknowledges about 1,400 to 1,800 cycles after each write.** The first SCPH-1020 on the second SCPH-5501, all reads: byte 1 1,573 to 1,779, byte 2 1,525 to 1,812, bytes 3 to 6 1,385 to 1,721; the data 1,509 in the mean. The second SCPH-1020 is slower on the data: 1,563. A PSxMemCard is quicker: bytes 2 to 6 1,286 to 1,433, data 1,350. The end byte gets no /ACK.

FLAG (the answer to 52h) was 08h or 00h on the same kind of card. **Explanation:** bit 3 says "not written since the card was plugged in", as psx-spx has it; a card that a test had written gave 00h.

Evidence: card-fetch2 (5501 #2 ×3, 101 ×1)
Left out: card-fetch2 1001 ×1, 7001 ×3, 7501 ×3, 7502 ×3, 101 ×1 (other cards, see finding 20); card-fetch2 1000 ×1 (the first SCPH-1020 again, on another console).
Sure: 2 units, 4 logs. Three cards.
psx-spx: IRQ7 "circa 1500 cycles after sending a byte", from the first bit on, and none after the last byte. That fits.
Corrected 2026-12-25: the old page said the byte after the sector number gets no /ACK within 4,000 cycles. It does, but only after the fetch of finding 20: the test gave up too early.

### 21. Get ID (53h)

**A Sony card answers 53h with FLAG, 5Ah, 5Dh, 5Ch, 5Dh, 04h, 00h, 00h, 80h, as psx-spx says. The third-party card answers 5Ah, 5Dh, 00h, 00h and then FFh.** The byte 53h itself takes a Sony card longer than 52h does:

| Card | 53h acknowledged after | 52h after |
|---|---|---|
| Sony, SCPH-1001 | 1,787 to 1,817 | 1,619 to 1,642 |
| Sony, six other consoles | 1,771 to 1,839 | 1,615 to 1,716 |
| PSxMemCard, SCPH-5501 #3 | 1,415 | 1,418 |
| on record as a Sony card, but quick as a PSxMemCard, SCPH-9001 | 1,416 | 1,414 |
| third-party, SCPH-101 slot 2 | 1,876 to 1,912 | 1,919 to 1,936 |

Means of 16 tries a log, in cycles. An SD-card replacement gives a Sony card's answers byte for byte, so the ID doesn't tell the two apart; the time does.

Evidence: card-getid (1000 ×1, 1001 ×4, 5501 #2 ×1, 5501 #3 ×1, 7001 ×2, 7502 ×1, 9001 ×6, 101 ×2)
Left out: card-getid 7501 #2 ×2 (nothing answered in either slot); card-getid 1001 #2 ×1 (the card acknowledges but answers FFh to everything, see Open).
Sure: 8 units, 18 logs. The Sony cards were on record, most of them confirmed by the owner on the day. The SCPH-9001's quick card stood there on 2026-12-22 only; three days later a card with a Sony card's times was in it.
psx-spx: the same answers. No times.

### 22. When a card stores a write

**One Sony card, on an SCPH-1001: it stores nothing until the byte answered 5Dh has been clocked, two bytes after a right checksum. The end byte isn't needed.** The write (57h) was cut short at different places and the frame read back:

| The console stopped after | the frame then holds |
|---|---|
| 1, 64, 127 or 128 data bytes | the old bytes |
| the right checksum | the old bytes |
| the byte answered 5Ch | the old bytes |
| the byte answered 5Dh, before the end byte | the new bytes |
| the whole write with a wrong checksum | the old bytes; the end byte was 4Eh |

**The checksum is judged before the sector number.** At sector 400h and FFFFh, past the end, a right checksum ends in FFh, a wrong one in 4Eh. At frames 63 and 1023 it is 47h and 4Eh. The bad checksums were off by 01h, 80h and FFh.

**After a good write the card is deaf for almost 10 ms.** 81h got no /ACK up to 9,200 microseconds after the end byte and one from 9,250 on, three times alike. The test itself resets and selects for some 635 microseconds before the 81h, which comes on top.

The bytes of a write are acknowledged at (means, cycles): 57h 1,737 to 1,770, sector number 1,626 to 1,679 and 1,618 to 1,624, 5Ch 1,513 to 1,527. There is no long wait before the end byte: the card programs its memory afterwards.

Evidence: card-commit (1001 ×2); card-badsum1 (1001 ×1); card-busy (1001 ×1); card-wtime (1001 ×3)
Left out: card-commit 1001 ×2 (these runs only read); card-commit 101 ×5 (the third-party card, finding 23); card-busy 1001 ×1 (the run only read); card-wtime 101 ×1 (the third-party card); card-busy's figures leave the reset and the select time out, because the test's own delay counts from the end byte.
Sure: one unit (SCPH-1001), 7 logs. One card.
psx-spx: the write command and its end bytes 47h, 4Eh and FFh; not which wins. It says that the data seem to be "written on the fly", and one "doesn't need to do any write-busy handling". Neither holds for this card.
Emulators: DuckStation stores every byte as it arrives and judges the sector first; PCSX-Redux stores after a good checksum, and judges the sector first. Neither has the busy time.

### 23. A third-party card that breaks the rules

**One card of unknown make, in slot 2 of an SCPH-101, accepts a write with a wrong checksum, answers 47h and keeps the wrong checksum with the frame.** A later read sends the stored checksum, so the read ends in 47h too, but its checksum doesn't match. Probably the same card was in the SCPH-7001 in November (named by the owner as third-party, same timing). On both, frames 512 and 1023 read with a wrong checksum every time.

- **It has no protection against a cut write.** When the console stopped a write after n bytes behind the sector number (n = 1 to 130), the next read broke off after 132 - n answers, in 7 of 7 cases, and the frame then held the new bytes and, behind them, others. **Explanation:** the card took the next command's bytes as the rest of the write.
- **Cut one byte before the end it keeps the old frame.** When the console stopped after the byte answered 5Dh, the frame held the old bytes and the next read was whole. A Sony card stores just then (finding 22).
- **It takes any sector number.** It confirms the number as sent and sends 128 bytes; frames 1000h, 1001h, 1041h and 1050h read as 0, 1, 41h and 50h, so it knows 4,096 frames. Frame 400h isn't frame 0 again: it reads FFh throughout.
- **It is quicker after a write:** no answer at once, but one after 2 ms.

Evidence: card-commit (101 ×1); card-wrap (101 ×2); card-wrap2 (101 ×1); card-fetch2 (7001 ×1, 101 ×1)
Left out: card-commit 101 ×2 (these runs only read); card-commit 101 ×1 (the card could not be read through); card-commit 101 ×1 (the read back failed after the cut writes); card-commit 1001 ×4 (the Sony card, finding 22); card-fetch2 1000 ×1, 1001 ×1, 5501 #2 ×3, 7001 ×2, 7501 ×3, 7502 ×3, 101 ×1 (other cards).
Sure: 2 units, 6 logs. One card, perhaps two.
psx-spx: third-party cards "typically" AND the sector number with 3FFh. This one takes two bits more.

## Pads and their config mode

### 6. A DualShock's config replies and its ANALOG button

**One DualShock, on an SCPH-9001, gives the config replies that psx-spx lists. Once config commands have been used, a press of the ANALOG button makes its second reply byte 00h instead of 5Ah until the next 43h.** A pad that was never in config mode wasn't tested. The replies, after the first byte FFh:

| Sent | Answer |
|---|---|
| 42h, digital | 41h 5Ah and two button bytes |
| 42h, analog | 73h 5Ah, two button bytes, four stick bytes |
| 45h outside config mode | 41h, then no /ACK |
| 43h with 01h | as a poll; from the next packet on F3h 5Ah |
| 45h | F3 5A 01 02 LED 02 01 00; LED is 00h in digital, 01h in analog mode |
| 46h with 00h or 01h | F3 5A 00 00 01 02 00 0A / 00 00 01 01 01 14 |
| 47h | F3 5A 00 00 02 00 01 00 |
| 4Ch with 00h or 01h | F3 5A 00 00 00 04 00 00 / 00 00 00 07 00 00 |
| 4Dh 00 01 FF FF FF FF | FF six times the first time, 00 01 FF FF FF FF the second |

*Pressed outside config mode,* the button switches between 73h and 41h, and the 5Ah reads 00h. *Pressed inside,* the LED byte of 45h changes and the 5Ah reads 00h as well. The next 43h packet still shows the 00h; the one after it shows 5Ah again.

Evidence: pad-config (9001 ×3)
Left out: pad-config 9001 ×1 (its window closed before the button was pressed outside config mode).
Sure: one unit (SCPH-9001), 3 logs. One pad. Two logs show both presses.
psx-spx: the same replies; the 00h is its "Caution 3", which begins "If config commands were used".

### 27. When config mode ends

**A DualShock acts on 43h at the last byte of its own reply: it leaves config mode with the ninth byte of the packet, and enters it from digital mode with the fifth.** Entering from analog mode wasn't tested. One pad, one run, on an SCPH-5501. The test sends the packet cut short, then polls:

| Bytes clocked | 43h 00h in config mode | 43h 01h in digital mode |
|---|---|---|
| 9 | out | in |
| 5 to 8 | **still in** | in |
| 3 and 4 | still in | not in |

A program that sends only five bytes to leave config mode, as a digital poll would take, stays in it: its next polls answer F3h.

Evidence: pad-short-exit (5501 ×1)
Sure: one unit (SCPH-5501), 1 log
psx-spx: "Transfer length in Config Mode is always 9 bytes", which says what to send, not what happens otherwise.
Emulators: PCSX-Redux leaves config mode at the fourth byte already.

## The Multitap (SCPH-1070)

Findings 7 and 8 rest on **one run** of one test on an SCPH-5000, with an analog pad in digital mode (41h) in slot B, nothing in the other pad slots, and a memory card in the tap's slot A. Take them as a first look.

### 7. Full mode without a pad in slot A

**One run: a request for full mode through slot B works while slot A is empty, and the next full read answers all 35 bytes.** One through the empty slot A gets one byte and no /ACK, and so does a full read after it.

| Sent | Answer |
|---|---|
| 02h 42h 01h 00h 00h (slot B, request) | FF 41 5A FF FF |
| full read, 42h for each slot, asking again | 35 bytes, also the second time |
| full read, 42h, not asking again | 35 bytes |
| full read with 02h as the address | 35 bytes, slot A's first, as with 01h |
| full read with 00h for each slot | 35 bytes |
| the full read after that one | 4 bytes: FF 80 5A FF |
| the one after that | 35 bytes |

An empty slot reads as eight times FFh. The commands sent in one full read act in the next: the read after the one with 00h breaks off.

Evidence: multitap-modes (5000 ×1)
Sure: one unit (SCPH-5000), 1 log
psx-spx: "possible ONLY if there is a controller in Slot A". Here slot B did. The dev text's table fits the rest, except the last row: it expects garbage once more.
Emulators: DuckStation takes the request through any slot, but starts a full read only through slot A's own pad and only with address 01h.

### 8. The tap's own bytes

**One run: the tap acknowledges its own bytes after 1,215 to 1,327 cycles, a few hundred sooner than a pad.** These are bytes 7 to 34 of a full read, 196 in all. Bytes 4 to 6, which wait for slot A, take 1,495 to 1,777, the address byte 2,559 or 2,699, one bit apart. The last byte gets no /ACK.

**Buttons are fresh.** The test alternated single and full reads and looked which saw a press first. In eight presses the full read was one transfer later or one transfer earlier, never three later. A tap that hands out what it read the time before would be later every time.

Evidence: multitap-modes (5000 ×1)
Sure: one unit (SCPH-5000), 1 log
psx-spx: no times.

## The serial port SIO1

Findings 9 to 15 come from a **loopback plug** (TXD to RXD, DTR to DSR, RTS to CTS): the console heard itself. All but one of them rest on one SCPH-9001. In 30, 31 and 33 two consoles talked to each other, the second SCPH-5501 and the first SCPH-7501, through a small board (a Raspberry Pi Pico) that passes the lines on. How far the clocks of the two agree is in [the timing chapter](time.md).

### 9. When SR.0, SR.2 and the byte come

**One SCPH-9001: SIO_STAT bit 0 rises about one bit after a write to an idle port (0.7 bit at factor 1), bit 2 after the last stop bit, and the byte is in the receive FIFO in the middle of the first stop bit.** One byte sent, "bit" is BAUD times the factor:

| Format | bit, cycles | bit 0 after the write | bit 2 after bit 0 | byte in the FIFO after bit 0 |
|---|---|---|---|---|
| 8N1, factor 16 | 576 | 563 to 620 | 10.0 bits | 9.59 to 9.65 bits |
| 8N2 | 576 | 598 to 610 | 11.0 | 9.57 to 9.63 |
| 8N1.5 | 576 | 598 to 612 | 10.5 | 9.57 to 9.63 |
| 8 bits and parity | 576 | 598 to 612 | 11.0 | 10.61 to 10.62 |
| 5N1 | 576 | 570 to 607 | 7.0 | 6.60 to 6.67 |
| 8N1, factor 64 | 1,024 | 1,027 to 1,056 | 10.0 | 9.52 to 9.54 |
| 8N1, factor 1 | 256 | 181 to 192 | 10.0 | 10.95 to 11.00 |

- **More stop bits delay bit 2, not the byte.** The receiver takes a byte in its first stop bit.
- **The factors 16 and 64 deliver at 9.5 bits and a little,** factor 1 a bit later still, after bit 2.
- **BAUD 0100h and 0101h at factor 1 can't be told apart here:** ten cycles in a byte are less than a pass of the poll. The dev text gives 257 cycles a bit for 0101h. (The old page said that 0101h runs like 0100h.)
- **The start doesn't wait for a fixed place of the baud timer.** Writes 37 to 743 cycles behind a BAUD write set bit 0 after 638 to 672 cycles in every case. (These times start just before the write, the table's just after it.)

Evidence: sio1-loopback (9001 ×5)
Left out: sio1-loopback 9001 ×3 (broke off before the first number); the poll takes some 30 cycles a pass, so nothing here is closer than that. In one log (pad2) the test took the plug for missing and stopped looking before the byte came at factor 1.
Sure: one unit (SCPH-9001), 5 logs
psx-spx: "Bit 0 gets set after sending the start bit". It rises when the start bit begins, one bit after the write: bit 2 follows ten bits later, which is the whole frame.

### 10. The receive FIFO

**One SCPH-9001: eight bytes fit. A ninth replaces the newest, and SIO_STAT bit 4 reports it.** Nine bytes sent and none read gave 01 02 03 04 05 06 07 09, then 00h. (Finding 33 shows the same between two consoles.) Two oddities nocash describes hold here as well:

- The sixth of six bytes fills the two unused places behind it too: 11 12 13 14 15 16 read back as 11 to 16, then 16 twice more, then 00h.
- A 16-bit read shows two bytes and takes one. A 32-bit read shows four and takes four.

Evidence: sio1-loopback (9001 ×4)
Left out: sio1-loopback 9001 ×4 (no plug seen, or broke off).
Sure: one unit (SCPH-9001), 4 logs
psx-spx: the same.

### 11. SIO1's interrupts

**One SCPH-9001: the receive interrupt comes again at once when it is acknowledged with a byte still in the FIFO.** With the FIFO empty the acknowledge holds. The transmit interrupt asks at once when the port is idle, and the DSR interrupt when DSR goes on, not while it is off.

Evidence: sio1-loopback (9001 ×3)
Left out: sio1-loopback 9001 ×1 (the loader's own handler took the interrupts first); sio1-loopback 9001 ×4 (no plug seen, or broke off).
Sure: one unit (SCPH-9001), 3 logs
psx-spx: the same.

### 12. DSR and CTS

**One SCPH-9001: DSR (SIO_STAT bit 7) and CTS (bit 8) show the level of their pins, and an open CTS pin reads 1.** With the plug complete, DSR followed DTR and CTS followed RTS. In two logs CTS followed nothing and read 1 whatever RTS did, and the port sent as usual. That the plug's CTS wire was open then stands in the project's notes, not in the logs. So a cable without CTS doesn't stop a console.

Evidence: sio1-loopback (9001 ×4)
Left out: sio1-loopback 9001 ×4 (no plug seen, or broke off).
Sure: one unit (SCPH-9001), 4 logs
psx-spx: the bits, not the open pin.

### 13. CTS and the transmitter

**One SCPH-9001, one run: with CTS off a written byte waits, and starts 622 cycles after CTS comes on.** That is about one bit (576). SIO_STAT bit 0 stayed 0 for 40,000 cycles; bit 2 read 1 already some 56 cycles after the write. Between two consoles, with 288 cycles a bit, the wait is 241 to 324 cycles (finding 31).

**A byte on its way isn't stopped.** CTS dropped 1,798 cycles after a write, about two bits into the byte: the byte arrived whole, and SIO_STAT bit 2 rose at the usual time. A second byte already queued when CTS dropped went out right behind the first. **Explanation:** CTS is looked at when the byte is written, or when the port is idle, not at the end of a frame.

Evidence: sio1-loopback (9001 ×1)
Left out: sio1-loopback 9001 ×7 (without the CTS part, or broke off).
Sure: one unit (SCPH-9001), 1 log
psx-spx: "SIO_STAT.8" must be on to send; not when it is looked at.
Emulators: DuckStation and PCSX-Redux let a queued byte wait for CTS at its start.

### 14. A new BAUD while a byte is under way

**One SCPH-7501, one run: rewriting SIO_BAUD before or inside a byte never spoiled it.** The rate went from 576 to 288 cycles a bit, from 288 to 1,152, and with four bytes sent one behind the other from 32 to 1,152. Every byte came back right, without a flag. A loopback can only show that both ends agree, not which rate the byte had: one timer for both, or two that take the new BAUD together, would look the same.

Evidence: sio1-mismatch (7501 ×1)
Sure: one unit (SCPH-7501), 1 log. Two passes, alike.
psx-spx: nocash first thinks of two timers, for sending and receiving, then: "Or... maybe there is only ONE timer". This log can't tell.

### 15. The timer field of SIO_STAT

**One SCPH-9001 and one link between two consoles: SIO_STAT bits 11 and up count down once a CPU cycle, from BAUD / 2 to 1, and start again. The factor doesn't show in them.** Right after BAUD 0100h with factor 16 was written the field read 111 to 125, some 535 cycles later 84 to 105. That is four full rounds of 128 and 20 to 23 more; the field shows 20 to 27 fewer. In the log of finding 33 (SCPH-7501, BAUD 18) the field reads 1 to 9 in 42 words, every value in between, so it starts at 9 there.

Evidence: sio1-loopback (9001 ×4); sio1-cannon (7501 ×1)
Left out: sio1-loopback 9001 ×4 (no such row, or broke off); sio1-cannon 5501 #2 ×1 (the sending side prints no such words).
Sure: 2 units, 5 logs
psx-spx: the dev text has it so, "Reload/2", "from 128 down to 1 on SIO1"; nocash's text says that the reload isn't multiplied by the factor.
Corrected 2026-12-25: the old page said that the field doesn't count at the CPU clock. It compared with a start at 2,048 and missed the four full rounds between the two readings.

### 29. SIO_CTRL bit 7, and what the registers read back

**SIO_CTRL bit 7 can be read back only while the factor in SIO_MODE (bits 0-1) isn't 0. Writing a factor of 0 clears it for good.** So SIO_CTRL reads back with the mask 1F2Fh at factor 0 and 1FAFh at factors 1 to 3. Bits 4 (acknowledge) and 6 (reset) read 0, and a write with bit 6 set clears the register whatever else it holds.

It isn't a mask on reading: with bit 7 set at factor 1, a change to factor 0 and back to 1 leaves it 0. Between the factors 1, 2 and 3 the bit survives. SIO_MODE keeps its low eight bits, SIO_BAUD all 16.

Evidence: sio1-ctrl1 (7001 ×2, 7502 ×1, 9001 ×1); sio1-ctrl2 (7001 ×1, 7502 ×2, 9001 ×2); sio1-ctrl3 (7001 ×1, 7502 ×1, 9001 ×1); sio1-ctrl4 (7001 ×1, 7502 ×1, 9001 ×1)
Sure: 3 units, 15 logs. All logs of a test agree.
psx-spx: "read/write-able when FACTOR non-zero"; that a factor of 0 loses it stands in the dev text only.
Emulators: DuckStation always reads bit 7 back, PCSX-Redux never.

### 30. Where the receiver samples a bit

**The receiver takes its first sample 126 to 144 cycles after the start edge at factor 16 and BAUD 18, where the middle of the bit is 144; all later samples follow one bit apart.** So it samples up to one tick (18 cycles) before the middle. At factor 64 (BAUD 5, 320 cycles a bit) it is 155 to 160, where the middle is 160: again up to a tick of 5 cycles early.

*How it was found.* The sender's bit was made longer or shorter in steps of 2 cycles, by up to 40. The bytes then show which sample fell into a neighbouring bit. Any first sample explains only a narrow set of bytes. The bytes need all of 127.5 to 140.0 cycles at factor 16, and 155.5 to 160.0 at factor 64.

*The rule tried:* first sample s anywhere in that tick, then s + k bits for data bit k and for the stop bit.

| | bytes of a log | right with the rule | right with the exact middle |
|---|---|---|---|
| factor 16, SCPH-7501 receiving | 1,312 | 1,292 | 1,009 |
| factor 16, SCPH-5501 #2 receiving | 1,312 | 1,292 | 997 |
| factor 64, SCPH-7501 receiving | 1,312 | 1,298 | 1,164 |
| factor 64, SCPH-5501 #2 receiving | 1,312 | 1,298 | 1,155 |

The rule was made from these same logs. Every byte it misses is in the slowest rows with 8 data bits, and has another reason, the way the next start is found.

**After the sample of a stop bit, good or bad, the receiver doesn't look for two ticks (a tick is BAUD cycles). If the line is low then, that is a start edge, and the first sample follows 7 ticks later at factor 16, 31 at factor 64. If the line is high at that first sample, there was no start, and the receiver waits for the next falling edge.** That puts the sample 162 cycles after the stop's at BAUD 18 and factor 16, and 165 at BAUD 5 and factor 64. So the rest of a slow byte can become a false byte (ADh with a bad stop, 5Fh, EDh for three times 55h).

- *Bad stops without a false byte.* With 320 cycles a bit at factor 16 and 354 at factor 64 every stop bit read 0 while the line was low, but the line rose before the first sample of a new start. No false byte came in 16 and 16 bytes. One step slower they begin.
- *The slow rows again.* The rule follows all 80 bytes of the five slowest rows at each factor. The pause between two bytes isn't in the logs and was fitted.
- *Two consoles, other rates and formats* (sio1-rates, 16 bytes back to back, 17 rows a console): 515 of 515 bytes, each row counted up to the first byte that the rule can't explain. The clocks of the two consoles are taken as 36 ppm apart, as measured the same day; taken as equal, 499.
- *A Pico as the sender* (sio1-stim, SCPH-1001, factor 16, BAUD 18), at 15 rates from 6% slow to 6% fast and with two bad stop bits: 173 of 173 bytes. Nothing is fitted here.
- *Other waits do worse.* One tick gives 339 and 157, three 460 and 153, no wait 266 and 154. The two ticks were chosen by these scores, so they are the rule's one fitted number.

`io/falsestart.js` holds this rule.

**The parity sense:** SIO_MODE bit 5 = 0 sends odd parity, 1 even. A sender at 8 bits with parity into a receiver without it shows its parity bit in the stop bit's place. With bit 5 = 0 the byte 00h left a 1 there and 01h a 0. **One stop bit is enough** for a receiver set to two.

Evidence: sio1-sample (7501 ×1); sio1-sample (5501 #2 ×1); sio1-sample64 (7501 ×1); sio1-sample64 (5501 #2 ×1); sio1-rates (7501 ×1); sio1-rates (5501 #2 ×1); sio1-stim (1001 ×17)
Left out: sio1-stim 1001 ×1 (its bytes were left unread on purpose, finding 33); sio1-sample 5501 #2 ×1 (the sending side prints no bytes); sio1-sample 7501 ×1 (the sending side prints no bytes); sio1-sample64 5501 #2 ×1 (the sending side prints no bytes); sio1-sample64 7501 ×1 (the sending side prints no bytes); sio1-rates 5501 #2 ×1 (the sending side prints no bytes); sio1-rates 7501 ×1 (the sending side prints no bytes).
Sure: 3 units, 23 logs. The two linked consoles received once in each test. The rule for the samples was made from sio1-sample and sio1-sample64, the two ticks were chosen on all four tests.
psx-spx: nothing on the sampling point; for bit 5 "0=Even, 1=Odd (seems to be vice-versa...?)" in nocash's text, "0=Odd, 1=Even" in `stable`.

### 31. After RTS drops, and after it comes back

**Between two consoles, one or two bytes still arrive after the receiver drops RTS; after it raises RTS again the next byte is in 3,233 to 3,573 cycles later.** 16,384 bytes at 288 cycles a bit, RTS dropped for 20 ms or a little more after every 1,024. No byte was lost or wrong in 6 + 2 transfers. A byte in the FIFO is one the sender's port had begun, or held behind it; so keep room for two when you drop RTS.

- *The sender's part* (its poll took some 60 cycles a pass, up to 107): from its CTS coming on to the start bit 241 to 324 cycles, about one bit, on both consoles.
- *The whole* depends on the direction. In the newer test, with the SCPH-7501 receiving 3,242 to 3,267, with the second SCPH-5501 3,533 to 3,573. Since the sender's part is the same, the 300 cycles lie in the line or in the board between them. Open.

**A write to TX_DATA while SIO_STAT bit 0 is 0 replaces the byte that waits.** Sixteen bytes written without a wait: only the last one crossed, in both directions.

Evidence: sio1-transfer (5501 #2 ×2, 7501 ×2); sio1-transfer2 (5501 #2 ×6, 7501 ×6); sio1-rates (7501 ×1); sio1-rates (5501 #2 ×1)
Left out: sio1-rates 5501 #2 ×1 (the sending side); sio1-rates 7501 ×1 (the sending side).
Sure: 2 units, 18 logs
psx-spx: the port doesn't drop RTS by itself; a write while busy "causes the old value to be overwritten".

### 32. The highest rate tried

**SIO1 runs without a fault at BAUD 0001h with factor 16, 2,116,800 bits a second, both ways.** 32 KB went from a PC to the console and then 32 KB back, one direction at a time, at BAUD 18, 9, 6, 4, 3, 2 and 1; every byte that reached the console was right. Seen on two units. At the top the console received 212,019 bytes a second. The program read by polling, with interrupts off and nothing else to do.

In the first run on the second SCPH-5501 the PC missed bytes at the three highest rates. The next run, on the same day, lost none. The project's notes say that the serial adapter had got newer firmware in between; the logs don't show it. Factor 1 could go higher and wasn't tried.

Evidence: sio1-speed (5501 #2 ×2, 7502 ×1)
Sure: 2 units, 3 logs
psx-spx: the formula for the rate; nocash names a game that uses about 2 million bauds.

### 33. Overrun and round trip between two consoles

**Of a burst into a console that doesn't read, the first seven bytes and the last one stay.** One run between two consoles, and one with a Pico as the sender. The second SCPH-5501 sent bursts of 1 to 16 bytes to the SCPH-7501, which read only after 40 ms. All 12 bursts of up to 8 bytes were whole, without the overrun flag. All 9 of the 9 longer ones left seven bytes from the front and the newest, with SIO_STAT bit 4 set.

A byte there and its answer back took 6,260 to 6,405 cycles, 6,272 in the median, at 288 cycles a bit. The answering console needed 62 of them. The board's own delay is in it, so a cable would be quicker.

**The same on a third console.** A Pico sent 20 bytes to an SCPH-1001 that read none until the end: the first seven were left and the 20th.

Evidence: sio1-cannon (7501 ×1); sio1-pingpong (5501 #2 ×1, 7501 ×1); sio1-stim (1001 ×1)
Left out: sio1-stim 1001 ×17 (read as they came, finding 30); sio1-cannon 5501 #2 ×1 (the sending side).
Sure: 3 units, 4 logs
psx-spx: "the last FIFO entry will by overwritten by the new byte". It is so.

## The PocketStation as the console sees it

One PocketStation, nearly always in slot 2 of an SCPH-5501, with an SD-card replacement (PSxMemCard) in slot 1 for comparison. Everything below is that one unit's.

### 16. Its commands and their times

**One PocketStation: it answers the card commands and nocash's extra commands as psx-spx lists them, but acknowledges later than a card.** The replies after the first FFh:

| Command | Answer |
|---|---|
| 53h | FLAG, then a Sony card's ID |
| 58h | FLAG 02 01 01; the last without /ACK |
| 5Ah | FLAG 12h, then 18 bytes: file number (2), four flags, serial number (4), day, month, year, century, second, minute, hour, weekday |
| 5Bh with 00h | FLAG FF 00 08, eight bytes of date and time, FF |

/ACK, cycles after the write: byte 1 1,877 to 1,970. The PSxMemCard beside it: 1,323 to 1,440. Two bytes take much longer:

- **a read's byte 7** (5Ch), the sector fetch: 29,313 to 29,556, a little less than a quick Sony card's (finding 20);
- **byte 4 of 5Bh:** 3,366 to 3,609.

**59h starts a program,** but not at once. The test asked with 5Ah about every 21 ms. After 59h with 0000h (its own menu) the new number was there at the second look, 22 to 23 ms after the command; after 59h with 0001h (a file) at the third, 43 ms. So it was in five of five runs. At 22 ms three of the looks after a file start still gave the old number, and two broke off. Around the start one look now and then broke off without an /ACK, and in every file start one did so later, when the new number was already there: 85 ms after the command, once 337 ms. So ask again after a silence.

Evidence: pocket-cmds (5501 ×4); pocket-start (5501 ×1)
Left out: pocket-cmds 5501 ×2, 7501 ×1 (the unit was silent, finding 19); the old page's length of its /ACK, 26 to 57 cycles: a poll can't measure that so closely.
Sure: one unit (SCPH-5501), 5 logs
psx-spx: the same answers, no times.

### 17. A write to it

**One PocketStation: a write ends in 47h, one with a wrong checksum in 4Eh and stores nothing; a read right after a write can fail.** The data bytes were acknowledged after 1,549 to 2,076 cycles. In both runs the read straight behind the third write failed and the same read once more was right. **Explanation:** it was still programming its flash. How long that takes wasn't measured.

Evidence: pocket-write (5501 ×2)
Sure: one unit (SCPH-5501), 2 logs
psx-spx: the same end bytes.

### 18. Its write protection

**One PocketStation, one run: with protection on, a write to frames 16 and 55 ends in FDh.** The frames beside them, 15 and 56, took it (47h). Protection on is 5Dh with 00 00 00, off 5Dh with 00 01 00; off, 16 and 55 took it too. The test wrote every frame back with the bytes it already held, so it doesn't show that a refused write stores nothing.

**A write to the directory can end in FEh.** On the same unit every write to frames 1 to 15 did, three tries a frame, in 4 logs: once with a program running, three times after asking the program to stop. It hadn't stopped: 5Ah still named it in the two logs that asked again. The test program for this isn't public; its logs are in `consoles/SCPH-5501/2026-10-24-pocketpa3`.

Evidence: pocket-protect (5501 ×1)
Left out: pocket-protect 5501 ×1 (the unit was silent, finding 19).
Sure: one unit (SCPH-5501), 1 log
psx-spx: the dev text has the same codes, FDh for frames 16 to 55 and FEh for the directory entries of a running file; nocash's text has the two the other way round.
Corrected 2026-12-25: the old page said that the refused write changed nothing, and that psx-spx differs. The first the test can't show; of psx-spx only the older text differs.

### 19. In stand-by

**One PocketStation on one console, an SCPH-5501: in stand-by it doesn't answer at all.** Byte 1 of every command gets FFh and no /ACK, as from an empty slot. So a program that finds "no card" should ask again later. That the unit was in stand-by, and that it answered at once after its button was pressed, stands in the project's notes, not in the logs.

**A unit that has hung is just as silent.** Two more logs, not counted below, on the SCPH-5501 and the SCPH-7501, show the same after test programs of our own had hung it. By the notes only its RESET helped then.

Evidence: pocket-cmds (5501 ×1); pocket-protect (5501 ×1)
Left out: pocket-cmds 5501 ×4 (the unit was awake, finding 16); pocket-protect 5501 ×1 (awake, finding 18); pocket-cmds 5501 ×1 and 7501 ×1: the unit had hung.
Sure: one unit (SCPH-5501), 2 logs
psx-spx: nothing on the port in stand-by.

## Per-console summary

**The port itself is the same everywhere we looked.** The receive flag, the empty port, the registers and the parity bit show no difference between models. What differs from log to log is the accessory, with one exception: how long /ACK stays low depends on the console too (finding 3).

| Console | tested here |
|---|---|
| SCPH-1000 | a pad nobody wrote down, the first SCPH-1020 of the second SCPH-5501 |
| SCPH-1001 | the only Sony card that was written to; a PSone DualShock |
| SCPH-1001 #2 | a pad and a card nobody can name, see Open |
| SCPH-5000 | a white DualShock, the Multitap |
| SCPH-5501 | the PocketStation, the config mode's end |
| SCPH-5501 #2 | two SCPH-1020 cards, the DualShock with the most logs, one end of the link |
| SCPH-7001 | the quicker digital pad, a third-party card |
| SCPH-7501 | the other end of the link, BAUD changes |
| SCPH-7502 (PAL) | cards in both slots, the highest SIO1 rate |
| SCPH-9001 | the loopback plug, the config replies |
| SCPH-101 | a digital pad to the cycle, the third-party card |

## Open

- **The pad on the second SCPH-1001** acknowledges at 1,689, 1,626, 1,633 and 1,623 cycles in the mean, like none of the kinds in finding 2. The list said no pad was plugged in. A look at it would settle this.
- **The card on the same console** acknowledges like a card and answers FFh to everything, also to Get ID. A bad contact, or a dead card?
- **How much of the /ACK's length is the console's** (finding 3). `pad-ack-slide` with one card carried from console to console would tell.
- **Pads that answer 00h:** in all 11 logs of `ack-per-device` with a Sony card beside the pad, a pad poll got 00h for FFh 41h 5Ah (SCPH-1000, SCPH-5000, second SCPH-5501), or the byte before (01h for 42h). **Explanation:** the card answers into the poll. The test polls the pad and cuts a card read off at its byte 7, 16 times in turn, and prints the last reply. By its waits, reckoned from the source, a card that fetches for 32,500 cycles is done some 7,000 cycles into the next poll, in the fourth byte. There the 00h turns into FFh. In the port with the 00h the fifth byte got an /ACK in 15 of 16 polls, in all 11 logs. In port 2 of the second SCPH-5501, with the slow SCPH-1020 (57,000), the poll ends before the fetch does: there bytes 4 and 5 stay 00h, and the fifth gets no /ACK. The one that ended as a pad's should is most likely the first, before any card read; the logs don't say which. Beside a card that doesn't fetch, the pad answered as it should. The pad alone after such a cut read, or a pause before the poll, would settle it.
- **The full Multitap,** with four pads and with cards behind it, and a second run of findings 7 and 8.
- **How early SIO1 samples at factor 1.**
- **Why SIO1's restart takes 300 cycles more in one direction** (finding 31).
- **How long a PocketStation is busy after a write** (finding 17).
- **IRQ7's own delay.** All SIO0 tests polled; none took the interrupt.
- **Not measured at all:** light guns, mouse, NeGcon, DualShock 2, the link cable itself without a board in between.
- **Tests without a log:** six programs in `hwtests/` for these ports (`multitap-full`, `guncon-xy`, `card-io`, `sio1-gun`, `obs-dma-sio`, `obs-rfr-sio`) have none in public. Nothing here rests on them, nor on six more of our own that aren't public.
- **Logs not used:** `card-dir` (lists a card), `card-fetch` (see finding 20), `pad-ack-joint` and `pad-ack-joint-ana` (five logs with a pad; their times from one /ACK to the next agree with finding 28), `pad-short-exit-ackprobe` (a probe for one store of finding 27's test).

## Against other emulators

Read in the sources, not run: PCSX-Redux bcf5b3ea4039 and DuckStation b09d761f3790. Only points where we are sure of the reading.

| | consoles | PCSX-Redux | DuckStation |
|---|---|---|---|
| /ACK of a pad and a card (2, 4, 28) | by accessory, some 1,400 to 1,800 cycles after the write | IRQ7 at one fixed time for every device | 450 cycles after the byte for a pad, 170 for a card |
| JOY_STAT bit 7 (3) | low for some 42 to 104 cycles | never set | stays set until JOY_STAT is read |
| a card's sector fetch (20) | 32,000 or 57,000 cycles | none | none, said in a comment |
| Get ID, 53h (21) | answered | not there | answered as by a Sony card |
| what a write stores (22) | nothing before a good checksum | the same | each byte as it comes |
| which error wins (22) | the checksum | the sector number | the sector number |
| a port reset (24) | a card's /ACK still comes | stops the waiting IRQ7 for every device | ends the transfer for every device |
| leaving config mode (27) | with the ninth byte | with the fourth | not looked at |
| Multitap request (7) | through slot B too | not looked at | request through any slot, full read only through slot A |
| SIO_CTRL bit 7 (29) | reads back at factors 1 to 3 | never | always |

## What cost us the most time

**Naming a pad by its /ACK, then measuring the /ACK of that pad.** Later sessions' lists said "DualShock" because the /ACK had two places. So for them "a DualShock has two places" rested on itself. The first 35 logs were sound, because the owner had said what was plugged in, but we had forgotten that too. A swap of pads by hand on one console, a digital pad for a DualShock, broke the circle. (2)

**Calling an accessory's habit the console's.** The first page gave one table for "the port", with an SD-card replacement in nearly every slot. A real Sony card was in one console only, and its test broke off too soon to show the fetch. Which card answered now stands beside every number. (4, 20)

**A test that gave up too soon.** The older card test waited 4,000 cycles and reported "no /ACK" after the sector number. The answer came at 32,000. A timeout belongs into the sentence about a silence. (20)

**A pulse shorter than the poll.** Another card test looked at the level of /ACK every 53 to 56 cycles and lost bytes here and there, on Sony cards only. The latch, bit 9, had seen them all. (3)

**A count taken for a time.** Our test for the length of /ACK prints how many waiting instructions it ran. We read that as cycles, though the loop around them takes 11 more. The test's own notes had a known length in them that would have shown it. (3)

**A poll that answers for somebody else.** A digital pad seemed to answer 00h, and the old page suspected the pad, a contact or the card. It was most likely the card: the one in the slot beside it was still busy with a read that the test had cut short, and the times fit. Both share one data line. (Open)

**A clock edge between two polls.** Subtracting the mean receive flag from the mean /ACK gave jumps of a whole bit at some gaps. The two had been taken in separate polls, and one of them had started a bit later. Those gaps are left out now. (28)

## How this page was checked

Every number that stands for a measurement is computed from the public logs when the page is built, and `check.js` computes it again from the recipes in `io.json`. Quoted lines are looked up the same way. A second program, `recheck.py`, shares no code with these. It reads the raw logs of 15 findings (1, 2, 3, 4, 9, 15, 20, 21, 22, 24, 26, 28, 30, 31, 33) and got the page's numbers. In it both rules of finding 30 are programmed once more from the page's sentences, and they score the same. The second was wrong twice before: a second reader found what was missing, and only a log that nobody had made the rule from showed it. Rules made from the same logs they were tried on say so. Two more readers have read the page against the logs, one for each finding, and then the corrections. A third read what was changed after that.

## How to check

`node check.js io` in this folder. For one finding: open `io.json`, look up its number, and follow `logs` and `line` to the file.
