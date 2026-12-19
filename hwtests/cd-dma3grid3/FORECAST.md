# cd-dma3grid3: forecast, frozen before the console run (2026-12-18, spu-fuzz)

Exe: experiments/spuwgap/cd-dma3grid3-eedcefb2.exe. Cores, as the SCPH-7001: emu-forecast-next.txt (next feec0a1822) and emu-forecast-stpre.txt
(the same + experiments/_mkstpre.js, STPRE -3 / STPREIO 1).

## What the cores say

- **Cached, next:** every probe but T waits the whole transfer (about 790) from N0, mtc2 + read (M) and swc2 (S) included; T beats at
  N0-N3.
- **Cached, stpre:** as next, except that G beats at N0-N1 (8, 9) and S at N0 (9): a GTE store counts as a RAM store.
- **Uncached, both cores:** every row waits the transfer from N0, T included. Each fetch goes over the bus, so the code waits for the
  DMA; t climbs with N, from 802 to 865.

## Shapes against the console

- **r4 900015-302 (mtc2, then the stat read; the console's read doesn't wait):** if that holds here, cached M beats at small N where C
  waits. If M waits, the r4 beat needs the fuzz host's own layout (a fetch crossing a line, the case's I-cache state).
- **r4 900016-302 (cold swc2 waits on the console, not in the core):** the cold pass runs uncached. If the console's uncached S waits
  and the core's does too here, the core's ladder miss lies in the fuzz host's cold path, not the DMA rule.
- **Round 1 and 2's store window:** cached G beats at N0-N1, as before. If cached S beats at N0, a GTE store follows the RAM store's
  window and stpre's forecast holds.
- **Not forecast by either core:** an uncached row that beats. That would mean an uncached fetch can go ahead of a paced DMA3.

## The read

SCPH-7001 x3 (console-logs/2026-12-18-SCPH-7001-cddma3grid3-r1..r3): stpre's shape holds in every row and every run.
- **Cached store window:** G beats at N0-N1 (console 6 / 8, stpre 8 / 9) and S (swc2) at N0 (console 6, stpre 9); next waits on both.
  A GTE store follows the RAM store's window.
- **A small offset in the beat:** stpre's beating store reads 1-3 cycles over the console's. The core makes the timer read after the
  store wait for its drain (q.push(t + L)); the console's on-die read doesn't. A detail for the lander.
- **Uncached:** every row waits on the console, as both cores forecast, t within about 10 at each N. No uncached fetch beats a paced
  DMA3.
- **M (mtc2 then the CD read) waits at every N, as C does.** So r4 900015-302's stat beat on the console isn't "a GTE op between", and
  900016-302's cold swc2 wait isn't the DMA rule: the uncached S row waits in both cores here. Both need something of the fuzz host's
  own path (a line fill crossing, the case's I-cache state, the host's jump back), and the next step is its own case run under
  `tools/discriminate.js --inside` on the stpre core.
