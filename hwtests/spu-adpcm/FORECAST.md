# spu-adpcm forecast (frozen 2026-12-18 before any console run; spu-fuzz)

The core's own output is emu-forecast.txt (src at v0.377.479 + its landers; hwrunner --emu, SCPH-7001 BIOS).

1. B 1 0..14 (filters 0-4, shifts 0 / 4 / 9): EQUAL to the core's, every sample. Redux's silicon goldens score the core exact on
   filters 2 and 4's steady samples (M183) and on every sine / square / loop golden (M186). Its misses there are the key-on
   history transients, which the two silent lead blocks remove here.
2. B 2 0..2 (filters 5, 6, 7): EQUAL (zero taps: Redux's adpcm_edge_invalid_predictor_5_7 golden is exact on the core).
3. B 2 3 (header C4h): UNKNOWN. The core reads a four-bit field, so filter 12 has zero taps. If the console keeps three bits, it is
   filter 4, and the row reads like a filter-4 decode of the same nibbles.
4. B 2 4..6 (filter 1, shifts 13-15, random nibbles): UNKNOWN beyond nibbles -8 and +7. The core's rule (shift 8, sign bit only;
   Mednafen's) was measured on -8 / 7 only (Redux's adpcm_edge_shift_12_15).
5. K start: 60 on the core; the console within 60 +- 2 (the key-on latency of M186). ENVX 7fff, dmadiff 0, R 0 on every console.
6. The same rows on all four consoles (7001, 7501-u2, 9001, 1001), apart from K start.

## Repeats for the key-on start (frozen 2026-12-18 before the runs; spu-fuzz)

Run 1 read K 59 on all four consoles against the core's 60. In the core that is the key-on CLASS (SPU.konParity, the boot's envelope lead):
envPhase 809 / 811 read 59 with every B row equal, 808 / 810 read 60. Candidates that move the data path instead were rejected: KON_DELAY 3
(Redux goldens 355 -> 445) and OUT_LAG 0 (spu-adpcm's own end rows). Three more runs a console, back to back:
- H1 (the runner's start fixes the class): K 59 in every run on every console.
- H2 (a draw left by whatever ran before): 60 in some runs; each console's runs need not agree.
The B rows equal in every run either way, and R / ENVX / dmadiff clean.

## Power cycles (frozen 2026-12-18 before the runs; spu-fuzz; experiments/spuwgap/kon/adpcmboot.sh)

The 16 back-to-back runs (four consoles x 4) all read K 59: the class held within each boot, on every console. Five power cycles on 3405
and 3385, spu-adpcm once after each:
- H1 (the runner's start fixes the class): 59 after every boot, spuRefresh changing from boot to boot.
- H2 (the boot's draw, RHO's parity; spu-bootprobe saw both parities across units): 60 after some boots.

## Same boot: spu-bootprobe's RHO beside K (frozen 2026-12-18; spu-fuzz)

The core at the runner start reads RHO 37 (odd) with odd onsets in spu-bootprobe, and K 60 in spu-adpcm; at envPhase 809 (RHO 38) K 59.
On 3335 (9001) and 3415 (1001), in the boots where spu-adpcm read 59 four times: spu-bootprobe, then spu-adpcm again.
- If the console's RHO is odd: the class agrees with the core's, and K 59 against the core's 60 at that RHO is a DATA-PATH difference.
- If even: the class is the difference, and the core at the console's RHO reads 59.

## spu-adpcm with RHO printed (H row; frozen 2026-12-18 before the runs; spu-fuzz)

spu-bootprobe's nine attack rows, copied unchanged, now run before the passes, and the H row prints RHO. On each of the four consoles, one run:
K = 59 + (RHO & 1) in every rep; H's `bad` 0 (the nine rows agree mod 512); D 0004; the 22 B rows equal to the core's, as before.
