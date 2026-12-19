# spu-reverb-edge: forecast, frozen before any console run (2026-12-19, spu-fuzz)

Two candidates, both printed in full beside this file. Each comes from `node hwtests/run.js spu-reverb-edge --frames=1500` on
v0.377.504 (scratch/_cores/v0.377.504):
- **emu-forecast-504.txt**: the negate of -8000h saturates to +7FFFh (src rvNeg; mednafen, DuckStation).
- **emu-forecast-negwrap.txt**: it wraps to 8000h (experiments/mutants/spu-rvneg-edge).

| section | saturate (504) | wrap |
|---|---|---|
| CONTROL IMPULSE | 1031 nz, b0a72ea3 | the same |
| APF IMPULSE | 923 nz, a753c11f | 908 nz, dbabd2c8 |
| APF DC | 64 distinct + 693 | 64 + 632 |
| APF1 IMPULSE | 939 nz, a8d5fa05 | 897 nz, 383cc8c9 |
| IIR IMPULSE | 573 nz, 46917f89 | the same |
| IIR DC | 10 distinct | the same |

How to read the console's run:
- **CONTROL** must read spu-reverb's console checksum (the 9001's b0a72ea3; the 7501 reads a step apart). If it doesn't, the run is unsound and nothing else is read.
- **APF / APF1** decide the negate. Equal to a candidate is that rule. Different from both: the first differing row names the stage.
- **IIR** is rvIiasmEven's vIIR = 8000h case (the history times -65536). Neither candidate changes it, so a difference there is a finding of its own.
- The DC sections can't shift by a step; they are the check if an IMPULSE reads a step apart.
- One run decides the negate if its rows equal a candidate's exactly. A row that varies needs the spread runs first (CLAUDE.md rule 3).
