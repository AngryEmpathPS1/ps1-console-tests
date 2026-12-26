# mdec-racedraw2, frozen 2026-12-26 before any console ran it (the MDEC session)

Both numbers written down before the run, nothing else changed: a block's writing starts **10** cycles behind the reading of the place before, the next chunk's words are there **45** cycles behind the last use of the one before (experiments/mdec1/race/
drawsim2.js: drawsim.js with this test's draws). Two printouts of the one rule for the open point: **asread** (the end code is used up as it is read, 45) and **behindtail** (behind the block's empty tail, 41: the same for a block without one).
plantedbug: the request rule of drawsim.js's bug put back on purpose; on mdec-racedraw it scores 1,408 of 1,792 where the form without it has 1,725. base: v0.377.555 + land_mdoutcount; mdrace: + land_mdrace.
Scorer: drawcmp.js. Rows of 2,048 alike with asread: behindtail 1964, plantedbug 1650, mdrace 1158, base 509.

**The ladder: DMA0's second to fifth block, cycles behind the first**
| kind | empty tail | as read | behind the tail | core |
|---|---|---|---|---|
| 100 | 0 | 567 1591 2615 3639 | 563 1587 2611 3635 | 49 1068 2137 3163 |
| 105 | 5 | 547 1571 2595 3619 | 563 1587 2611 3635 | 49 579 1579 2621 |
| 110 | 10 | 527 1551 2575 3599 | 563 1587 2611 3635 | 49 579 1579 2621 |
| 115 | 15 | 507 1531 2555 3579 | 563 1587 2611 3635 | 49 579 1579 2627 |
| 120 | 20 | 487 1511 2535 3559 | 563 1587 2611 3635 | 49 579 1579 2627 |
| 125 | 25 | 467 1491 2515 3539 | 563 1587 2611 3635 | 49 579 1579 2621 |
| 130 | 30 | 447 1471 2495 3519 | 563 1587 2611 3635 | 49 579 1579 2621 |
| 220 | 20 | 1511 3559 5607 7655 | 1587 3635 5683 7731 | 49 1579 3627 5675 |
| 230 | 30 | 1471 3519 5567 7615 | 1587 3635 5683 7731 | 49 1579 3645 5675 |
| 240 | 40 | 1431 3479 5527 7575 | 1587 3635 5683 7731 | 49 1579 3629 5677 |
| 249 | 49 | 1395 3443 5491 7539 | 1587 3635 5683 7731 | 49 1579 3627 5675 |

| forecast | how sure |
|---|---|
| R: asread at 92% of the rows or more on each console | 75% (96% on the draws it was chosen on) |
| R: asread nearer than behindtail | 85% |
| T: behindtail nearer than asread; the tail is a SLOPE of 4 cycles an empty place, no floor, no step | 75% |
| T: every time within 25 cycles of behindtail, but for single ones 20 to 60 later (the refresh) | 65% |
| the rows asread misses are mostly row 1 at a q_scale above 0 | 70% |
| N 2: base | 95% |
If both hold, the end code itself is used up at once and something else waits for the tail: DMA0's request goes up only when the block is finished. Then the rows need the words' time and DMA0's request apart.
