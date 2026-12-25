# SPU store trains on the SCPH-7001 (recorded 2026-12-20, archived 2026-12-25, spu-fuzz)

Five probes on the fuzz host, one console, no emulator number in here. A row is `c <case> <cold time> <warm time> <state hashes>`; a case's own time is its `spu` row less the `none` row of the same shape
(the same code with every SPU access replaced by a nop). Case names, in order of the case number:

| probe | cases | names | what it holds |
|---|---|---|---|
| qd | 576 | experiments/spuwgap/miss522/qd.json | 1-24 SPU stores, 0-3 nops between them (p), 0 or 1 nop in front (l); `ld` = the same train, then one SPU read. **The warm column has no missing line behind the train** |
| spl | 120 | experiments/spuwgap/miss522/spl.json | A: 16 / 32 / 64 stores at p 0-2; B: 32 stores to other registers; C: stores with every 4th an SPU read |
| spl2 | 136 | experiments/spuwgap/miss522/spl2.json | R: 1-8 SPU reads at p 0-3; Q: k stores, then a read at word w of its line |
| spcold2, spcold4 | see experiments/coldio/spcold/mk2.js, mk4.js | the same | cold-io's cold trains, 4 leads |

What v0.377.547 gets wrong in them (old CPU, no longer to be mended there): a tight cold train stalls at store 7 on the console, at 9 in the core; spcold2's cases 46-88 read 1-11 long; many of spcold2 14-44 and of
spl are exactly 8 short, a whole turn of the store queue. Forecasts: spl-forecast.md, spl2-forecast.md, qd-forecast.md in experiments/spuwgap/miss522.
