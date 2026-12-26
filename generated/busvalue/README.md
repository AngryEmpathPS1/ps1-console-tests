# What a read gets when nothing answers: bv1 to bv10

These ten programs ask what word stands on the main bus when a read has no answer of its own, above all a read of the video decoder's data port (1F801820h) while the decoder has nothing to give. The console then returns what went over the bus last: a loaded word, an instruction the cache was just filled with, a stored word, or a DMA's. The cases put one access (a RAM load or store, a timer or GPUSTAT access, a multiply, a DMA) and a few filler instructions in front of the empty read, at each place of a cache line, and print what the read got. Every filler carries its own number, so a word that came from the instruction stream names its place.

- `../bv1.exe` to `../bv10.exe`: the programs, `hwtests/fuzz-all`'s with these cases in it. `../bv1.json` to `../bv10.json`: every case with its instruction words and the registers to look at.
- `bvcases.js` says what each group of cases asks (its comments), `bvlib.js` how a case is laid out. They are here to be read: to build the programs they need the project's fuzzer, which is not in this package.
- Logs: `bv1-runner.txt` and so on in `consoles/`. `bv1-again` is the same program run a second time.
