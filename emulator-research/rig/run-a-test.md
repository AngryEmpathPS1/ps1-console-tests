# Run a test and compare

You need [the serial link](serial-link.md): the console shows Unirom's menu, and the bridge window is open on the PC.

## 1. Run it

In the top folder type:

```
node tools/hwrunner.js icache-iblksz1 --link=127.0.0.1:4000 --lock --out=mylogs
```

`icache-iblksz1` is the name of the test. It asks how the processor fills its instruction cache, needs no disc and no memory card, and takes a few seconds.

**You should see** a line like this one, after about ten seconds:

```
== icache-iblksz1: 1094 bytes, 2077140 cycles, ended at its end line (2.5 s), locked after 56 frames at refresh phase 0, ...
```

The log is now in `mylogs/icache-iblksz1-runner.txt`. The TV is not used for the result, so do not wait for anything on it.

**If it did not work:**

- `ECONNREFUSED`: the bridge window is not open, or it has another number behind `-Port`.
- `no answer to V, to Unirom or to a stop`: this comes after about 40 seconds. The console does not hear the PC, or the PC does not hear the console. Is Unirom's menu on the screen? What does `node tools/wires.js --link=127.0.0.1:4000` say?
- `no such program`: the name of the test is misspelled. The names are the files in `hwtests/build`, without `.exe`.
- `unknown flag`: one of the words with `--` is misspelled. Nothing was run.
- `Cannot find module`: the command window is not in the top folder.
- `BAD!` or a checksum error: a wire has poor contact. Try again, then look at the wiring.
- Nothing for minutes: the test hangs. Press RESET, start Unirom again, and run the command again.

## 2. Compare it with ours

```
node tools/compare.js mylogs/icache-iblksz1-runner.txt
```

It looks for the logs of the same test in [`consoles/`](../../consoles/README.md) and puts yours beside them. Each line of yours gets one of three words:

- **same**: one of our consoles printed exactly this.
- **in range**: the words are the same, and each number lies between the smallest and the largest that ours printed.
- **other**: neither.

**You should see** `29 same, 0 in range, 0 other` for this test, and that your log is the same as all seven of ours, letter for letter. All seven models we ran it on printed the same.

Next try `cop0-vals1`, which is as steady, and then `spu-wqread2`, which is not: ten runs on ten consoles gave three different logs.

## 3. What counts as the same

**Consoles do not print the same thing every time, and that is no fault.** Some parts run on their own clock. The sound chip, the CD drive and the refresh of the memory do not wait for a test to begin, so a test meets them at a different moment each time.

- Tests of the processor, the cache, memory, the 3D math and the film decoder mostly print the same, letter for letter, run after run.
- Tests of the CD drive hardly ever do. Tests of the sound chip, of drawing speed, and of two things going on at once often do not.
- So for a test that varies, one log proves little. We take about six runs from a console before we say what it does. Give each run its own folder (`--out=run1`, `--out=run2` and so on), because a log replaces the one of the same name.
- `other` is not an error. It is the interesting case. Run the test again. If the line stays the same, your console may do something ours do not. Models differ, and so do single consoles.
- A test that needs a disc, a memory card or a second console prints something else without it. [TESTS.md](../../TESTS.md) says what each one needs. Our disc for the CD tests was The X-Files (USA), disc 1, unless the test says otherwise.
- What a test finds in the console's memory or in the sound chip can be left over from the program before it. For a careful run switch the console off and on first.

If you find a line that stays different, please [tell us](https://github.com/AngryEmpathPS1/ps1-console-tests/issues): the model, the test, and your log.

## 4. What the runner is, and why

Sending a test with Unirom alone works, but the results are hard to repeat. Unirom sends every printed letter over the cable while the test is still measuring. And each test starts at a random moment.

So the first command sends a small program of ours to the console, the **runner** ([source](../../hwtests/runner/main.cpp), [ready-made program](../../hwtests/build/runner.exe)). It stays in the console's memory until RESET. It loads a test, starts it, keeps everything it prints in memory, and sends the text only after the test has ended.

With `--lock` it also picks the moment. Two things repeat all the time in a console: the picture is drawn line by line, and the memory chips are refreshed about every 256 processor cycles. A test that starts at a different point of either gets different numbers. The runner waits until both stand at the same point as in every other run, and starts the test on that very cycle. We call it the **locked start**. In the line above, `locked after 56 frames` says how many pictures it had to wait.

With `--spu` as well, it waits for the sound chip's clock too. That takes about half a minute. What no start can fix is where the CD drive stands, and the last fraction of a processor cycle.

**Most logs whose name ends in `-runner.txt` were taken like this.** Those with a console's name in place of `runner` are older and were sent through Unirom alone. `compare.js` uses only the first kind.

## 5. Read a log

A log is exactly what the test printed. It has a title, a line that says what is measured, the results, and `Done.` at the end. What each line means is in the head of the test's source, `hwtests/<name>/main.cpp`. The tests print measurements. They do not say pass or fail.

A time in cycles is in processor cycles, 33,868,800 a second, unless the test says something else.

## 6. More than one test

- Several names in one command run one after another: `node tools/hwrunner.js cop0-vals1 timer-edge --link=127.0.0.1:4000 --lock --out=mylogs`
- `node tools/hwrunner.js --help` lists all options.
- The programs are in `hwtests/build`. A path to a program of your own works in place of a name.
