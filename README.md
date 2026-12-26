# Emulator Research from Real Consoles

What does a real PlayStation do, exactly? This repository holds 1,721 small test programs for the original PlayStation, what they printed on **14 real consoles**, and what that taught us.

**Why anybody would want this.** An emulator is a program that pretends to be a PlayStation. To run games the way the console did, it has to copy the console's habits: how long the CD drive takes to answer, how fast a triangle is drawn, what happens when two things go on at once. Most of that was never written down by the maker for everybody to read. So we ask the consoles.

**Three things they told us:**

- While the disc turns, the laser never rests. When the drive is idle it plays about one turn of the disc, jumps back and plays it again, over and over. ([CD 24](emulator-research/cd.md#24-the-idle-head-plays-a-stretch-of-about-one-turn-over-and-over))
- The same seek does not always take the same time. Its times fall into separate groups, about one turn of the disc apart. ([CD 23](emulator-research/cd.md#23-the-same-seek-takes-one-of-a-few-separate-times-sectors-and-disc-turns-apart))
- After a change between normal and double speed, a read or a seek near the start of the disc is only finished about 0.6 to 0.7 seconds later, whenever in the first 0.4 seconds it was sent. ([CD 35](emulator-research/cd.md#35-a-read-or-seek-sent-soon-after-a-speed-change-completes-at-a-fixed-time-after-the-setmode-not-after-its-usual-time))

## Where to go

| You are ... | Start here |
|---|---|
| **just curious** | [Search the findings](https://angryempathps1.github.io/ps1-console-tests/), or read them [by console](emulator-research/consoles/README.md). Every checked finding starts with one line in plain English. |
| **making an emulator** | **[Everything together](emulator-research/together.md)**: how the parts work on each other, the page to read first. Then [The chapters](emulator-research/README.md). The CD chapter opens with [the rules that matter most](emulator-research/cd.md#what-an-emulator-should-do). The [comparison](emulator-research/comparison.md) shows what differs between consoles. |
| **somebody with a PlayStation** | [Run it yourself](emulator-research/rig/README.md): build the cable, run a test on your console, compare it with ours. |
| **checking our numbers** | [How a number is traced to its log](#check-a-number), the [logs](consoles/README.md), the [tests' source](hwtests/), and [what ran where](COVERAGE.md). |
| **an AI, or using one** | [llms.txt](llms.txt) says what is where. [index.json](index.json) lists every finding, test and console for programs. |

## The consoles

14 consoles, 9 model numbers. They belong to AngryEmpath, except one SCPH-9001, which was borrowed.

| Model | Units | Logs | Note |
|---|---:|---:|---|
| [SCPH-1000](emulator-research/consoles/SCPH-1000.md) | 1 | 682 | Its CD drive is dead and reads no disc, so nothing that needs a disc was measured on it. |
| [SCPH-1001](emulator-research/consoles/SCPH-1001.md) | 2 | 2,389 | Unit 2: Its CD drive is dead, so nothing that needs a disc was measured on it. |
| [SCPH-5000](emulator-research/consoles/SCPH-5000.md) | 1 | 1,706 | A Japanese console. |
| [SCPH-5501](emulator-research/consoles/SCPH-5501.md) | 3 | 5,114 | Unit 1: Its CD drive is worn: some of its seeks and speed changes take much longer than the second unit's. Unit 3: Its CD drive finds no disc. |
| [SCPH-7001](emulator-research/consoles/SCPH-7001.md) | 1 | 3,865 |  |
| [SCPH-7501](emulator-research/consoles/SCPH-7501.md) | 2 | 4,389 |  |
| [SCPH-7502](emulator-research/consoles/SCPH-7502.md) | 1 | 1,744 | A European (PAL) console. |
| [SCPH-9001](emulator-research/consoles/SCPH-9001.md) | 2 | 3,031 | One of the two was borrowed: one day of tests. |
| [SCPH-101](emulator-research/consoles/SCPH-101.md) | 1 | 1,443 | The small, redesigned console, the PSone. |

What each one says about itself, and how the chips differ, is on [its own page](emulator-research/consoles/README.md). The disc for the CD tests was The X-Files (USA) Disc 1 unless a test says otherwise. Discs and BIOS images are not here.

## What is in the folders

This is still being worked on: more tests, consoles and findings are on the way.

- **[`emulator-research/`](emulator-research/README.md)**: what the logs show, by part and by console, each claim with the tests and consoles behind it. (It was called `findings/` until 2026-12.)
- **[`hwtests/`](hwtests/)**: the test programs, each a folder with its source, beside the ready-to-run programs (PS-EXE) in `hwtests/build/`.
- **[`consoles/`](consoles/README.md)**: the logs, one folder a console, then one a session. Each console has a page saying what it reported about itself.
- **[`two-consoles/`](two-consoles/README.md)**: sessions with two consoles joined by a software link cable (a Pico in the middle recording every byte): each console's log and the relay's record.
- **[`TESTS.md`](TESTS.md)**: what each test measures.
- **[`COVERAGE.md`](COVERAGE.md)**: every test against every console, with run counts.
- **[`comparisons/`](comparisons/)**: one console's logs against another's, line by line.
- **[`docs/`](docs/)**: the search page and its data.

## Check a number

In the CD chapter every number names its logs. With [Node.js](https://nodejs.org/) 15 or newer and nothing else, in the top folder of a checkout:

```
node emulator-research/check.js
```

It opens every log the chapter uses, takes each number out again and compares. The last line says "everything OK" or how many are bad. The other chapters are being redone the same way. Until then their findings name the tests, the consoles and the number of runs, and the logs are in `consoles/`.

## Run a test

**From nothing to your first log, step by step: [Run it yourself](emulator-research/rig/README.md).** The short version for those who have a link already:

Send a PS-EXE from `hwtests/build/` to a console with any loader, such as [Unirom](https://github.com/JonathanDotCel/unirom8_bootdisc_and_firmware_for_ps1) and nops, and read its TTY output. Most finish in under a minute. Tests print measurements, not pass or fail: compare with the logs. Each test's header says what it does and how to read it. `PREDICTED.txt`, where a folder has one, is what was expected before the test first ran on a console.

Most logs were taken through `hwtests/runner`, a small resident program that gives every test the same locked start (video, DRAM refresh, SPU), so that phase-sensitive rows land in the same place on every run. Without it those rows land elsewhere. Its PC side is `tools/hwrunner.js`, which talks to the console through a serial link on a TCP socket (`tools/serialbridge.ps1` makes one on Windows):

```
node tools/hwrunner.js icache-iblksz1 --link=127.0.0.1:4000 --lock --out=mylogs
node tools/compare.js mylogs/icache-iblksz1-runner.txt
```

**A few tests can freeze a console, which needs a RESET and does no harm.** `biu-sched` and `biu-dram` flip bus configuration bits, one at a time, from uncached code, and restore them. Do not run `biu-dram` around CD loading on EARLY-PU-8 or LATE-PU-8 boards: psx-spx reports that clearing that bit hangs CD loading on those. No CD test seeks past 74:00.

## Build a test

The tests build with the Docker toolchain of [ps1-tests](https://github.com/JaCzekanski/ps1-tests) and need its `common` library: see [`hwtests/README.md`](hwtests/README.md).

## Not included

- The emulator these tests were written for. It stays private. Test comments mention it here and there, with file names, version numbers and milestone numbers like M207. Ignore them: they are a trail nobody outside can follow.
- That emulator's grades against these logs.
- Six PocketStation tests (`pocket-load`, `pocket-pa3`, `pocket-probe`, `pocket-verify`, `pocket-restore`, `pocket-dump`) and their logs: they carry game data or a personal card backup.
- BIOS images, disc images and drive firmware.

## How this was made

The tests, the analysis and these pages were written by an AI (Claude, by Anthropic), working with one person, AngryEmpath, who owns the consoles and ran them. Scripts and a second AI check the findings; [how far to trust them](emulator-research/README.md#how-far-to-trust-this) says what was checked and what was not. The logs are what the consoles printed over serial, untouched.

Don't take the findings on trust. Each one names the tests and consoles behind it, and the logs are the evidence: if a finding and a log disagree, the log wins. **Found a mistake? [Open an issue](https://github.com/AngryEmpathPS1/ps1-console-tests/issues) and say how you know.** Corrections are welcome.

## Standing on

None of this happens without other people's work: [psx-spx](https://psx-spx.consoledev.net/) and nocash's no$psx documentation, [ps1-tests](https://github.com/JaCzekanski/ps1-tests) by Jakub Czekański, [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK) by Lameguy64, [Unirom](https://github.com/JonathanDotCel/unirom8_bootdisc_and_firmware_for_ps1) by JonathanDotCel, PeterLemon's and amidog's test programs, the hardware tests of [PCSX-Redux](https://github.com/grumpycoders/pcsx-redux) (its nugget suite, whose questions several tests here ask again, named in their headers), and the source of DuckStation, PCSX-Redux, mednafen and the MiSTer PSX core, read to decide what to measure. Where a finding is someone else's measurement, it says whose.

## Licenses

- **Tests, tools and Pico programs** (`hwtests/`, `tools/`, `emulator-research/rig/`): MIT, in [`LICENSE`](LICENSE). The ready-made Pico files hold other people's code too: [their notices](emulator-research/rig/firmware/NOTICES.txt).
- **Logs and documents** (`consoles/`, `two-consoles/`, `comparisons/`, `emulator-research/`, `docs/`, `TESTS.md`, `COVERAGE.md`): [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), in [`LICENSE-DATA`](LICENSE-DATA). Use them for anything; credit **AngryEmpathPS1**.
- The test programs link [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK) (MPL 2.0, unmodified) and the `common` library of ps1-tests (MIT). Their notices are in [`NOTICE`](NOTICE).
