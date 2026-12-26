# gpu-mdec-cpu, the MDEC session's forecast (2026-12-26, before any console ran it; clock-map's own is separate)

PREDICTED-mdoutcount.txt: v0.377.555 + land_mdoutcount; PREDICTED-mddrain.txt: + land_mddrain (scratch/_cores/chain-d9a228879f).
| forecast | how sure |
|---|---|
| M 0 up 0: 607, 1,807, 3,607 and R 14 a turn: the loops are cached and nothing is on the bus | 98% |
| the words DMA0 and DMA1 moved: those of -mddrain, at M 5 and M 6 | 75% |
| M 0 up 1, no bus access: the CPU stands almost not at all, as in the core (0 to 26 cycles) | 80% |
| M 6 up 1, no bus access: LESS standing than the core's 116 to 502 cycles (clock-map's claim: a block beside the upload does not stop the CPU) | 65% |
| M 6 up 0: the core's 0 to 40 | 60% |
| the SCPH-1001 like the others here, though its upload is slower | 60% |
The upload must still run behind every L and R loop at up 1: "busy 1111".
