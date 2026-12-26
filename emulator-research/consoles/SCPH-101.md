# SCPH-101

Generated from the chapters and the logs. [All consoles](README.md), [side by side](../comparison.md), [search](https://angryempathps1.github.io/ps1-console-tests/#/console/101).

One unit was measured. One unit is not a model: what is said here may be true of this one console only.

|  | SCPH-101 |
| --- | --- |
| Start-up program (BIOS) | 4.5 05/25/00 A |
| CD drive's controller | a1/03/06 version C3 |
| CD drive's region | for U/C |
| CD drive's chips | CXD2941R |
| Graphics chip, asked for its version | 2 |
| Processor's revision number | 2 |
| Logs | 1,443 in 412 sessions, 2026-11-08 to 2026-12-26 |
| Where | [consoles/SCPH-101](../../consoles/SCPH-101/README.md) |

- SCPH-101: The small, redesigned console, the PSone.

## What is different on this console

Findings in which this console stands apart, alone or with a few others (half of the consoles or fewer). So far only these say it in a form that a program can read: the chapter CD-ROM drive.

Nothing so far.

### Where others stand apart and this one does not

| Finding | In plain words | This console | The others |
|---|---|---|---|
| [CD 3](../cd.md#3-the-drive-runs-from-its-own-oscillator-and-on-the-oldest-boards-it-is-slower) | The drive has its own clock, separate from the main processor's. On the oldest consoles it runs at about 4.00 MHz, and on the two of them where it was measured, the drive's waits take about 5% longer. | The drive's waits are about 5% shorter than on the 1001 and the 5000. This clock was not read directly. | 1000, 1001, 1001 #2, 5000: own clock, about 4.00 MHz |
| [CD 2](../cd.md#2-a-commands-first-response-arrives-05-to-64-ms-after-the-write-and-the-spread-is-wide) | The drive takes its time to answer a command: half a millisecond at best, between one and two on average, and now and then more than 6. | Getstat's fastest answer is 18,392 to 18,789 cycles, by unit (finding 3). | 1001, 5000: 19,328 / 19,474 cycles at best |
| [CD 4](../cd.md#4-second-responses-come-at-fixed-delays-after-the-first) | Some commands give a second answer. It follows the first after a nearly fixed time, a few percent longer on the SCPH-1001 and 5000. | GetID's second answer takes about 19,850 cycles (19,835 to 20,068 on average, by unit). | 1001, 5000: about 5% longer |
| [CD 18](../cd.md#18-the-interrupt-flag-can-read-half-set-on-early-consoles) | On three early consoles, a program that looked at just the wrong moment saw a message from the drive half-written and could take it for another one. It is rare. | Not seen in 22 runs. That does not prove that it never happens. | 1000, 1001, 5000: seen, 1 to 3 times in 6,000 |
| [CD 11](../cd.md#11-a-getstat-written-just-before-a-sector-is-due-beats-it-only-if-it-is-early-enough) | When a status request and a sector come at about the same moment, timing decides which is answered first. The request needs a head start of about 1.4 ms to win half the time. | Half of the requests win with a head start of about 46,000 cycles. | 1001, 5000: half win at about 50,000 cycles |
| [CD 12](../cd.md#12-a-sector-that-waited-behind-a-commands-int3-is-announced-about-16000-cycles-later) | When a command was answered first and the program confirms that at once, the sector that had to wait is announced about half a millisecond after the answer. | The waiting sector follows after 15,928 to 16,432 cycles (median by unit). | 1001, 5000: 16,712 to 16,808 cycles |
| [CD 13](../cd.md#13-a-sector-that-is-already-due-follows-a-commands-int3-at-once-if-the-int3-is-acknowledged-within-about-2500-cycles) | A sector that is already waiting is announced right after a command's answer, but only if the program confirms that answer within about 0.07 ms. Otherwise it takes about twice as long. | Half of the tries are lost at about 2,550 cycles after a Setloc or Setmode and 2,850 after a Getstat. | 1001, 5000: 100 to 150 cycles more allowed |
| [CD 48](../cd.md#48-a-short-seek-ends-when-the-disc-brings-the-target-round-a-rule-for-its-time) | How long a short seek takes depends on where the laser is in its circle at that moment. At normal speed one rule gives the time of about nine seeks in ten in one test and three in four in another; at double speed it does not work yet. | A seek for which the laser has to jump lasts at least about 5.2 sector times. | 1001, 5501, 5501 #2: least time 6.2 sectors<br>5000: 6.2, and a sector later |
| [CD 30](../cd.md#30-spin-up-time-differs-by-model-from-12-s-to-22-s) | Getting a stopped disc up to speed takes 1.2 to 2.2 seconds on average, by console. The SCPH-1001 and 5000 are the quickest, unless the disc was stopped at double speed. | About 2 s: 1.97 to 2.23 s on average, by unit. | 1001, 5000: 1.24 / 1.55 s |
| [CD 31](../cd.md#31-after-a-stop-made-at-double-speed-the-1001-and-5000-take-17-to-18-times-as-long-to-spin-up-again) | Stop a disc that was running at double speed, and the SCPH-1001 and 5000 take 1.7 to 1.8 times as long to start it again. The others do not. | The two times are within 0.13 s of each other. | 1001, 5000: 1.7 to 1.8 times as long |
| [CD 27](../cd.md#27-readtoc-takes-06-s-from-the-start-of-the-disc-and-up-to-90-s-from-90-of-the-way-out-with-a-foreign-disc-more-than-10-s) | Reading the disc's table of contents takes about 0.6 seconds at best, mostly 0.7 to 1.1, from the start of the disc and up to 9 seconds from near its outer edge. | 0.69 to 1.07 s on average from the start of the disc, by unit. | 7502: about 6 s more (foreign disc) |
| [CD 53](../cd.md#53-a-foreign-disc-costs-the-pal-console-about-6-s-nearly-each-time-the-table-of-contents-is-read-and-getid-then-refuses-it) | With an American disc, the European console spends about 6 extra seconds nearly every time it reads the table of contents. Then it refuses the disc. | 0.71 to 1.00 s in the same case, with a disc of their own region. | 7502: 6.93 s, then refused (foreign disc) |
| [CD 40](../cd.md#40-test-19h04h--05h-behave-two-ways-by-drive-family) | The test command that counts licence codes works in two ways. Older drives go on counting. Newer ones stop by themselves. On both the drive then starts to read by itself, only the order differs. | Counting stops by itself. The answer comes first, the sectors after it. | 1001, 5000, 5501, 5501 #2, 7001: goes on, sectors come first |
| [CD 41](../cd.md#41-a-european-drive-counts-the-strings-of-an-american-disc-but-matches-none) | The European console sees the licence codes on two American discs but never takes them for a match. | The codes of The X-Files, a disc of their own region, match with the head at 00:02:00 (finding 39). | 7502: none match (foreign disc) |
| [CD 57](../cd.md#57-a-plays-seek-bit-shows-after-about-2-9-or-300-ms-and-sending-the-play-again-does-not-move-it) | When a program starts music, the drive shows that it is looking for the place after 2 to 30 ms, and sometimes only after about 300. Sending the command again does not make it start over. | Usually 20 to 31 ms after a read at normal speed. | 1001: about 2.4 ms after 1x |

## CD drive

**SCPH-7501, SCPH-7501 #2, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101**: no difference found between them. 36 of the 71 findings were measured on all of them.

**Measured here, 59 of 71:** [1](../cd.md#1-the-controller-reports-a-version-date-a-region-and-three-chip-names-and-they-separate-the-models), [3](../cd.md#3-the-drive-runs-from-its-own-oscillator-and-on-the-oldest-boards-it-is-slower), [42](../cd.md#42-the-drives-tick-counter-ram-60h-runs-at-839-to-1008-a-second), [2](../cd.md#2-a-commands-first-response-arrives-05-to-64-ms-after-the-write-and-the-spread-is-wide), [4](../cd.md#4-second-responses-come-at-fixed-delays-after-the-first), [9](../cd.md#9-a-command-written-behind-an-unacknowledged-interrupt-waits-for-the-acknowledge-then-takes-about-its-usual-time), [44](../cd.md#44-a-second-response-held-behind-a-late-acknowledge-comes-016-to-57-ms-after-the-acknowledge-not-at-once), [18](../cd.md#18-the-interrupt-flag-can-read-half-set-on-early-consoles), [5](../cd.md#5-init-written-with-parameters-is-refused-int5-error-byte-20h), [6](../cd.md#6-motoron-sent-during-a-read-is-refused-and-the-next-sectors-carry-the-error-bit), [59](../cd.md#59-register-details-that-need-no-timing), [60](../cd.md#60-a-store-to-a-cd-register-costs-the-cpu-nothing-until-the-write-queue-is-full), [10](../cd.md#10-sectors-arrive-on-a-steady-clock-with-up-to-about-34000-cycles-of-jitter-per-interval-at-both-speeds), [11](../cd.md#11-a-getstat-written-just-before-a-sector-is-due-beats-it-only-if-it-is-early-enough), [12](../cd.md#12-a-sector-that-waited-behind-a-commands-int3-is-announced-about-16000-cycles-later), [13](../cd.md#13-a-sector-that-is-already-due-follows-a-commands-int3-at-once-if-the-int3-is-acknowledged-within-about-2500-cycles), [17](../cd.md#17-after-a-long-held-int1-is-acknowledged-the-next-one-follows-about-32000-cycles-later-with-a-wide-spread), [14](../cd.md#14-the-buffer-holds-eight-sectors-int1-shows-the-slot-after-the-last-one-read-then-the-newest-sector), [15](../cd.md#15-getlocl-after-a-delay-reports-the-newest-sector-not-the-one-whose-int1-is-pending), [16](../cd.md#16-how-much-of-a-sector-is-read-3-bytes-or-most-of-it-does-not-change-which-sectors-come-next), [58](../cd.md#58-a-sector-left-half-read-stays-in-front-of-the-next-one-even-across-an-init), [64](../cd.md#64-a-setmode-and-a-reads-without-waiting-for-the-answer), [19](../cd.md#19-a-pause-takes-one-turn-of-the-disc-less-a-fixed-number-of-sectors-so-it-is-longer-farther-out), [8](../cd.md#8-a-pause-is-refused-until-the-reads-first-sector-or-the-seeks-int2-has-come-int5-error-80h), [65](../cd.md#65-getlocp-is-answered-slowly-at-several-moments-after-a-pause-before-the-head-jumps-back-up-to-73-ms), [20](../cd.md#20-a-readn-after-a-pause-resumes-one-sector-before-the-last-one-except-in-one-state-after-a-hand-start), [21](../cd.md#21-a-new-read-started-a-few-sectors-ahead-of-a-reading-drive-arrives-when-the-sector-comes-round-or-a-turn-later-if-it-was-just-missed), [43](../cd.md#43-sectors-per-turn-turn--8973--00012058-x-lba), [45](../cd.md#45-the-subchannel-q-runs-about-15-or-26-sectors-ahead-of-the-data-depending-on-how-the-disc-was-pressed), [24](../cd.md#24-the-idle-head-plays-a-stretch-of-about-one-turn-over-and-over), [47](../cd.md#47-the-hold-after-a-seekl-the-head-reads-to-target--2-or-on-some-spin-ups-only-to-the-target-then-jumps-back-one-turn), [46](../cd.md#46-when-a-seekls-int2-comes-getlocp-is-usually-one-sector-before-the-target-and-getlocl-two), [48](../cd.md#48-a-short-seek-ends-when-the-disc-brings-the-target-round-a-rule-for-its-time), [22](../cd.md#22-a-seekl-a-few-sectors-ahead-waits-for-the-sector-int2-comes-about-n---02-sectors-after-the-command), [23](../cd.md#23-the-same-seek-takes-one-of-a-few-separate-times-sectors-and-disc-turns-apart), [49](../cd.md#49-seekl-times-by-distance-speed-and-place), [26](../cd.md#26-long-seeks-take-02-to-16-s-and-repeat-only-loosely), [50](../cd.md#50-a-seek-of-up-to-about-790-tracks-is-hops-only-a-longer-one-a-sled-move-that-lands-short-or-past-then-hops-of-100-to-125-tracks), [25](../cd.md#25-where-the-first-jump-of-a-medium-seek-lands-depends-on-the-unit-and-on-most-units-on-a-long-seek-made-before), [7](../cd.md#7-a-command-written-during-a-seekl-cancels-the-seekls-int2), [29](../cd.md#29-whether-getlocl-is-answered-during-a-seekl-is-a-state-of-the-drive-a-read-turns-it-off-some-restarts-of-the-disc-turn-it-on), [28](../cd.md#28-the-lead-out-of-pressed-discs-can-be-sought-far-past-the-end-the-table-of-contents-gives), [35](../cd.md#35-a-read-or-seek-sent-soon-after-a-speed-change-completes-at-a-fixed-time-after-the-setmode-not-after-its-usual-time), [51](../cd.md#51-after-setmode-changes-the-speed-getlocp-stands-still-until-the-disc-has-reached-it-02-to-06-s), [30](../cd.md#30-spin-up-time-differs-by-model-from-12-s-to-22-s), [31](../cd.md#31-after-a-stop-made-at-double-speed-the-1001-and-5000-take-17-to-18-times-as-long-to-spin-up-again), [32](../cd.md#32-spin-up-times-fall-in-clusters-one-disc-turn-apart), [33](../cd.md#33-an-init-sent-right-after-another-init-takes-about-124-ms-right-after-a-read-or-a-seek-longer-and-after-a-stop-the-spin-up-time), [34](../cd.md#34-an-inits-int2-comes-about-a-whole-number-of-turns-after-the-last-inits-int2-after-one-second-idle-that-is-either-5---9-ms-or-107---161-ms), [27](../cd.md#27-readtoc-takes-06-s-from-the-start-of-the-disc-and-up-to-90-s-from-90-of-the-way-out-with-a-foreign-disc-more-than-10-s), [53](../cd.md#53-a-foreign-disc-costs-the-pal-console-about-6-s-nearly-each-time-the-table-of-contents-is-read-and-getid-then-refuses-it), [39](../cd.md#39-the-licence-strings-match-only-with-the-head-near-the-start-of-the-disc-and-how-near-depends-on-the-disc), [40](../cd.md#40-test-19h04h--05h-behave-two-ways-by-drive-family), [41](../cd.md#41-a-european-drive-counts-the-strings-of-an-american-disc-but-matches-none), [57](../cd.md#57-a-plays-seek-bit-shows-after-about-2-9-or-300-ms-and-sending-the-play-again-does-not-move-it), [62](../cd.md#62-leaving-a-movie-stream-pause-setmode-setloc-setmode-readn-always-lands-on-the-right-sector-at-2x-008-to-035-s-later), [56](../cd.md#56-with-no-disc-in-init-completes-in-about-22-ms-and-most-commands-fail-with-80h), [68](../cd.md#68-a-file-search-pause-seekl-one-to-four-sectors-on-readn-pause), [69](../cd.md#69-reading-a-few-sectors-back).

**Not measured on this one:** [52](../cd.md#52-where-a-40-track-jump-lands-swings-by-several-tracks-with-the-angle-of-the-disc), [63](../cd.md#63-a-cd-r-at-double-speed-some-drives-cannot), [36](../cd.md#36-lid-open-and-shut-the-motor-stops-within-half-a-second-and-the-drive-answers-again-64-to-66-s-after-the-lid-shuts), [37](../cd.md#37-after-the-lid-shuts-the-first-position-comes-at-61-to-78-s-and-a-byte-of-the-drives-ram-shows-a-stage-before-it), [38](../cd.md#38-a-european-console-with-an-american-disc-took-14-to-15-s-to-answer-after-the-lid-shut), [71](../cd.md#71-asked-in-the-middle-of-a-disc-the-counters-match-no-licence-string), [55](../cd.md#55-a-lone-56h-locks-the-drive-again), [54](../cd.md#54-a-music-disc-getid-says-0ah-90h-data-commands-fail-after-86-s-with-06h-04h-and-the-motor-stays-on), [61](../cd.md#61-the-xa-filter-bit-alone-keeps-real-time-audio-from-the-host-and-an-xa-sector-is-heard-before-the-next-int1), [66](../cd.md#66-dma3-starts-about-four-instructions-after-its-chcr-store-a-timer-read-before-that-goes-first), [67](../cd.md#67-turning-the-channel-off-in-dpcr-right-after-the-chcr-store-freezes-the-transfer), [70](../cd.md#70-dooms-menu-and-level-loads).

## Graphics and video

Which consoles differ is said in the chapter's text, not yet in a form that this page can use. Asked for its version, the graphics chip answers: "no answer" on SCPH-1000 and SCPH-1001; "2" on SCPH-1001 #2, SCPH-5000, SCPH-5501, SCPH-5501 #2, SCPH-7001, SCPH-7501, SCPH-7502, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101; not asked on SCPH-5501 #3 and SCPH-7501 #2.

[The chapter](../gpu.md) has 53 findings on this part. The evidence of 0 names this model.

## Movies (MDEC)

Which consoles differ is said in the chapter's text, not yet in a form that this page can use.

[The chapter](../gpu.md) has 7 findings on this part. The evidence of 0 names this model.

## Sound

Which consoles differ is said in the chapter's text, not yet in a form that this page can use.

[The chapter](../spu.md) has 43 findings on this part. The evidence of 0 names this model.

## Processor, memory, DMA, timers

Which consoles differ is said in the chapter's text, not yet in a form that this page can use. The processor gives its revision as: "0" on SCPH-1000; "1" on SCPH-1001 and SCPH-1001 #2; "2" on SCPH-5000, SCPH-5501, SCPH-5501 #2, SCPH-7001, SCPH-7501, SCPH-7502, SCPH-9001, SCPH-9001 (borrowed) and SCPH-101; not asked on SCPH-5501 #3 and SCPH-7501 #2.

[The chapter](../cpu.md) has 52 findings on this part. The evidence of 0 names this model.

## Ports, cards, start-up, other

Which consoles differ is said in the chapter's text, not yet in a form that this page can use.

[The chapter](../io.md) has 26 findings on this part. The evidence of 0 names this model.
