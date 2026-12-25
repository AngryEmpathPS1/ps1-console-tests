# dma-tie24 on the SCPH-7001 and 9001, two runs each (2026-12-24, spu-fuzz) - A READING, not a rule. src is not to be changed for it before the bus rules' round has answered (main)

Logs: console-logs/2026-12-23-SCPH-7001-dmatie24-r1, -r2, 2026-12-23-SCPH-9001-dmatie24-r1, -r2. `node hwtests/dma-tie24/read.js <logs>`: with one DMA4 block, E is the same in all four in 1,808 of 1,976 numbers
(the rest 5 apart at most), b in 1,244 of 1,378. With two DMA4 blocks the second waits for the SPU's FIFO, so its time follows the sample: up to 113 apart. `o` moves by up to 25 between entries of one row: read E, not E + o.

**1. The test's own words need correcting: E IS THE LAST BLOCK'S START, NOT ITS END.** One block alone: E 4 for DMA2 and for DMA4 alike, while the bus stays the DMA's to b 34 and b 148. DMA2 alone with 1 / 2 / 4 blocks:
E 4 / 31 / 85, 27 a block. f, asked by DICR's bits 0-6, comes later in a block: DMA2's first at 20, DMA4's at 111-117. (So DICR bits 0-6 do ask an interrupt a block, where this core has none.)

**2. The CPU runs on behind its second store.** o is 17-40 in every row, never b: the store waits in the write queue and cached code goes on. This core holds the CPU until both transfers are done.

**3. Who goes first is settled within 2 cycles of the first store** (one block each; the second store 0-12 nops behind):

| stored first | DMA2 above | DMA4 above | equal (3 and 3) |
|---|---|---|---|
| DMA2 | 2 at every distance | **4 at 0-1 nops**, 2 from 2 on | 2 at every distance |
| DMA4 | **2 at 0-1 nops**, 4 from 2 on | 4 at every distance | 4 from 2 nops on; at 0-1 nops 2 (al 0) or 4 (al 1) |

DPCR decides only while neither has begun; a block under way is never broken. At equal priority a near tie does not go by the store's order nor always by the channel (with four DMA2 blocks DMA4 has it, in either order). Perhaps
who was served last; not shown.

**4. The other channel gets in between two blocks, against its priority.** Four DMA2 blocks, DMA2 above, one DMA4 block: DMA4 starts at 27 (its store 0-3 nops behind) or 49 (4 nops on), between DMA2's first and second, or
second and third; DMA2's last then starts at 218, not 85. So the bus is given again at every block, and DMA2 is not asking again yet when its block ends.

**5. One after the other, never together.** DMA2's block behind DMA4's: E 141 (4 + 137). DMA4's behind DMA2's: E 27 (4 + 23).

**6. A CPU read is let in between them** (b 148 in the rows where DMA4 goes first and DMA2 waits): the read is served before the waiting DMA2 block.

**7. The RAM load behind the second store (one block each) changes nobody's place.** Who starts first is the same at every distance, order and priority as without it. E reads 3-5 lower, about the length of the load's own four
instructions, though the bus is the DMA's until b 148 where DMA4 is first: so the CPU runs on behind a load whose word it has not used yet. b (a Timer 2 read behind the load) is 37 / 151-156 with the second store 0 nops behind -
the load and the read both fit between the two blocks - and 173-189 from 1 nop on, behind both blocks. NOT SHOWN there: whether the load itself still went in between and only the Timer 2 read waited, or both waited.

**8. Point 3's near ties at equal priority are answered by hwtests/dma-tie24p:** the channel served last goes second. This test never set who that was. And its table from 2 nops on is no arbitration at all: the second CHCR store
waits in the CPU's write queue while the first block has the bus, so the second channel was not asking yet.
