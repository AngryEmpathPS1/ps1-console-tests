# mdec-oddmono, frozen 2026-12-26 before any console ran it (the MDEC session)

Four printouts, all of v0.377.554: **base** (src: nothing counts mono blocks), and experiments/mdec1/oddmono.js from outside:
**rule** (fresh-dma-b M59: in a command that starts with an odd number of mono blocks put out since the reset, row r of a block is made from its own
coefficients at places 0 .. 16r-3 and the block before's at the rest), **off3** (one place fewer), **arr** (the cut by order of arrival, not by place).
The model's IDCT is the reader's own decoder's on 100 of 100 blocks.

| lines | base against rule | what it decides |
|---|---|---|
| A, B N 1 and 3, second command; C N 1, third; D commands 1 and 3; Q N 1, second | all 26 differ | the rule at all, at 8 and 4 bpp |
| A, B N 0, 2, 4; C N 0; every first command; D commands 0, 2, 4 | the same | controls: must print base |
| Q N 1 | rule and arr part here alone (4 lines) | by place or by arrival |
| A, B, C, D, Q | rule and off3 part in 25 of the 26 | where the cut sits |
| E N 1, the colour macroblock behind one mono block | all three print base | no forecast: nobody has seen it; it is what a movie would meet |

I expect: rule or off3 on every one of the 26 lines, the controls as base. Least sure: that the parity is taken once at a command's start (N 3 shows
its own 2nd block, D its 3rd command); that the block before a command's first is the last one of the command before.
If the controls fail the test is broken, not the rule. If the 26 print base, the odd count of qbias / round came from the old words left in the input
buffer and not from the count.
