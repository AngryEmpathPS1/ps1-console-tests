# Write a test of your own

You can do this without a console up to the last step. The tests are written in C++ and built with other people's free tools, inside [Docker](https://www.docker.com/), a program that runs a ready-made set of tools in a closed box. Nothing else is installed on your PC.

## Build the example

1. Install Docker Desktop and start it. `docker version` in a command window should show a part called Server.
2. Download [ps1-tests](https://github.com/JaCzekanski/ps1-tests) by Jakub Czekański (on its page: Code, then Download ZIP). Our tests use its `common` library. Unpack it beside the folder of this repository and call the folder `ps1-tests`.
3. Copy the folder `emulator-research/rig/example/hello-rig` into `hwtests`, so that there is a `hwtests/hello-rig`.
4. In the top folder type `node hwtests/build.js hello-rig`

The first time it fetches the tools, a Docker image called `jaczekanski/psn00bsdk`, about 250 MB.

**You should see** `hello-rig OK` and `1/1 built`. The program is `hwtests/build/hello-rig.exe`. It is a PlayStation program and does not run on Windows, in spite of its name.

**If it says** `No ps1-tests source`, the folder of step 2 has another name or place. Set the variable `PS1_TESTS` to where it is. **If the build fails with odd path errors**, your Windows user name may have a space in it. Set the variable `PSX_HWBUILD` to a folder whose path has no space.

If you only want to run it, a built copy lies beside [its source](example/hello-rig/main.cpp).

## Run the example

```
node tools/hwrunner.js hello-rig --link=127.0.0.1:4000 --lock --out=mylogs
```

The log has two lines of five numbers. They say how many processor cycles a row of 100 and a row of 200 "do nothing" instructions took, five times each. The first number in a line should be the largest, because the code still has to come from memory. The other four should be alike. In the second line these four should be 100 more than in the first.

**This example has not run on a real console yet.** So there is no log of ours to compare it with. Yours would be the first.

## Make it your own

Copy the folder `hello-rig`, give it a new name, and put the same name into the first line of its `Makefile`: `TARGET = my-test.elf`. Then change `main.cpp`.

What we learned to stick to:

- **Measure first, print afterwards.** Printing a line takes thousands of cycles and disturbs whatever comes next.
- **End with a line that has `Done.` in it.** The runner takes that as the end.
- **Give every wait a limit.** A console that waits for ever with its interrupts off hears nothing until somebody presses RESET.
- **Print numbers, not pass or fail.** Then the log still means something when you learn more later.
- **Write down what you expect before you run it.** Some tests here have a file `PREDICTED.txt` for that.
- **Stay below address 80130000h.** The runner keeps its things above that. It refuses a program that would reach into them.
- **Put back what you change**, such as timer modes and interrupt masks.

Good ones to learn from are `icache-iblksz1`, `cop0-vals1` and `timer-edge`: they are short, and their heads explain what each line means. How the hardware works is written down in [psx-spx](https://psx-spx.consoledev.net/).
