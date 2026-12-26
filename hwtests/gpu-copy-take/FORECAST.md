# gpu-copy-take: what is expected, written before any console ran it (2026-12-26, GPU timing 2; exe a1b7a787d2b1)
Read with `node hwtests/gpu-copy-take/read.js <log>`: words taken off the ring early, per front, command and delay N.

**Behind a fill (the control):** as this core: dot 2, rectangle 2, line 0, triangle 0, fill 2, copy 1, E1h 1, NOP 3, sprite 3, at every N.
(A NOP's 3 is itself and the dot behind it; a dot's and a sprite's one more than the core takes is how the overwritten word shows here.) If this half is off, the reading is wrong before the copy's half says anything.

**Behind a copy, three ways it can come out:**
- A, by the command: the dot 1 or more at every N, the 60h rectangle 0 at every N.
- B, by the time: 60h and dot alike, as behind a fill at N 0 and 2, 0 from some N on.
- C, both taken at every N, as behind a fill: then gpu-nop's 64 words of 60h must leave the GPU waiting, and what it was read to say is wrong.
The core as it is (0 for all but E1h and NOP) is not among them: fifo-burst's 9 dots exclude it at N 0.

**I expect B**, by a little over A: gpu-nop stores three timer registers between the copy and its words, fifo-burst nothing. All consoles alike, old GPU and new, as fifo-burst's 9 dots are.
