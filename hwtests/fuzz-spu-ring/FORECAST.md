# fuzz-spu-ring: the forecast, before any console ran it (spu-fuzz, 2026-12-25)

fuzz-spu's 36 wrong modulated voices at the sample where they part. The known answer first: this core (v0.377.548, envelope phase 458) gives fuzz-spu's own line for 45 of the 46 ids; id 173's voice 1 carries what the id before it left.

- **Hashes.** The consoles repeat fuzz-spu's own hashes for all 46 ids that do not hang on the boot's envelope phase. If not, the test is not the same program and the rest is void.
- **If the modulator's envelope or sample is taken one sample off** (experiments/_mkpmv2_548.js): the core's wrong voices part within the first 10-60 samples, while the modulator's attack moves, and the
  console's position differs by a fraction of a source sample that stays the same afterwards.
- **If a single event is wrong** (the modulator's end, its cut, a loop, a clamp): the voices agree up to that event and part there, at the same event in every id.
- **If a value rule is wrong** (rounding, a clamp of the step or of the product): they part at whichever sample the value is first reached, early or late, and the difference grows with each one.
