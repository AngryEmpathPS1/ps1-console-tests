# spu-noisegrid: the forecast, before any console ran it (spu-fuzz, 2026-12-26)
The probe in the same call reads the boot's envelope phase (mod 512). At that phase, with experiments/land_noisegrid.js on v0.377.553:
- **every line is the core's, to the sample**: 33 of 33 (the last repeats T 8 1 and prints the same numbers). If the counter were the noise's own, the pattern would hold and stand off by one number of samples in every line.
- psx-spx's timer (v0.377.553 as it is) spreads the moves evenly: gaps of 102-103 at T 8 1 where the rule has 64 and 128, and its last line differs from its second.
- What would break the rule: a step's extra ticks at another place of the eight (steps 1 to 3), or a line whose offset is its shift's own.
