# mdec-rules2: the forecast, frozen before any console run (2026-12-23, the MDEC session)

Known from mdec-rules (7001 = 9001): after a CPU read of 1 or 4 words DMA1 got 96 words with 32 left, after 40 words 96 with none left - as if the CPU's words
inside an unfinished quadrant had not been taken. Past the end DMA1 got words that were not zero, laid on in raster order.

- P 1, 4, 31 then 32x3: DMA1's words are 0, 1, 2 ... from the quadrant's FIRST word (the quadrant sent again), rest 96 .. 127. The other answer: DMA1 goes on
  from word n, and 32 words short of 128 - n are left; that needs left = 32 - n, which mdec-rules did not print for 1 and 4.
- P 40 then 32x3: 32 .. 127, as after 32 words. P 32: the core's own row.
- P 4 / 40 then 32x4: P 4 gets 0 .. 127 whole; P 40 waits, or repeats a quadrant. No forecast between those two.
- P 0 then 32x5: waits, as in mdec-rules.
- Z: dc 0 and q0 1 / -1 as the core. dc not 0 under q0 0 with 21 blocks: 20 blocks out; its first words name the block that is missing or merged. 20 blocks: no
  forecast (19 if one is always lost, 20 if the count is capped). dc 1, 100, -100 alike: the DC adds nothing.
