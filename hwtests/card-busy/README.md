# card-busy: an official memory card's busy time after a write

card-commit (hwtests/card-commit) with its mode 1 swapped for a sweep: a whole good write to one sector, then D us after its end
byte a select and 81h, D = 8,600-10,400 us in 50 us steps, three sweeps; it prints `B rep r: D:<A|-|E><reply>` (A = /ACK, - = none)
and writes the sector back as it was.

## IT WRITES TO A REAL CARD: which card, and on whose say

Run it only through `experiments/card-commit-job.js card-busy`, never bare: the job reads the card twice (stops if they differ),
saves a backup under `REAL CONSOLE/1 MEMORY CARD/backups/`, writes only where its guard allows, and afterwards reads the card again
and writes back whatever differs.

- **The card used, 2026-12-17: the SCPH-1001's slot-1 card, an official Sony card (SCPH-1020).** It is a rig card: it holds the
  1001's FreePSXBoot boot image and nothing else - no game saves of AngryEmpath's (experiments/CARD-COMMIT.md, 2026-12-09: "it held
  only a FreePSXBoot image"; the job's directory read on 2026-12-17 found the same). `--boot-card --target=230`: frame 230h, an
  empty frame of block 8, outside the boot image. Backup `2026-12-17-17-41-14-card-commit-slot1-before.mcd`; the job found the card
  byte for byte as it was after (console-logs/2026-12-17-SCPH-1001-card-busy-r2).
- The job's guard writes only to a card whose directory is empty, or (with `--boot-card`) whose only save is FreePSXBoot; any other
  card gets the reads, nothing written (card-busy-r1 is that refusal).
- **A card holding anything of AngryEmpath's - game saves, a card he plays on - needs his OK before this test runs on it**, whatever
  the guard would allow. Say which card, in which console's slot, before the run.
