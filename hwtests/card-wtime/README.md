# card-wtime: an official memory card's write, byte by byte

card-commit (hwtests/card-commit, by way of hwtests/card-busy) with its mode 1 swapped for timing: the target sector read and
kept, then eight times a timed read of it and a timed write of the same 128 bytes back, 30 ms apart; every byte's /ACK time from
its write and its pulse, as hwtests/card-fetch2 (the /ACK level or latch, Timer 2). It prints card-fetch2's form, a block for the
read and one for the write, then whether the sector reads back as it was (and restores it if not).

## IT WRITES TO A REAL CARD: which card, and on whose say

The data written is the sector's own, so the card keeps what it held; still, run it only through
`experiments/card-commit-job.js card-wtime` (the backup, the guard, the read-back and restore), never bare.

- **The card used, 2026-12-17: the SCPH-1001's slot-1 card, an official Sony card (SCPH-1020), the rig card card-busy used** - the
  1001's FreePSXBoot boot image and nothing else, no saves of AngryEmpath's (hwtests/card-busy/README.md).
  `--slot=1 --boot-card --target=230`: frame 230h, an empty frame of block 8, outside the boot image.
- **A card holding anything of AngryEmpath's - game saves, a card he plays on - needs his OK before this test runs on it.**

`node tools/consolequeue.js submit --tool=experiments/card-commit-job.js --exe=card-wtime --consoles=3415 --args="--slot=1 --boot-card --target=230" --timeout=900`
