# Run it yourself

How to build the test rig we use, run our tests on your own PlayStation, and compare what it prints with what ours printed.

The rig is a cable and two programs. A small circuit board (a Raspberry Pi Pico 2 W) sits between the PC's USB and the console's serial port, the socket that was meant for the link cable. The PC sends a test program to the console, the console runs it, and what it measured comes back as text. Nothing inside the console is changed.

**An AI wrote these pages** (Claude, by Anthropic), from the notes, the wiring and the programs of the rig that took the logs here. [What was tried and what was not](#what-was-tried-and-what-was-not) is at the end. If something is wrong or unclear, please [open an issue](https://github.com/AngryEmpathPS1/ps1-console-tests/issues).

## Read this first: safety

You do this at your own risk. A wrong wire can damage a console or a Pico. No program here can tell you that your wiring is safe. Only your meter can.

- **Wire with the console switched off and its power plug pulled.** Check every wire with a meter before you switch on.
- **The Pico works with 3.3 volts.** The console's serial and controller signals are about 3.5 V, which the Pico 2 pins named in these pages take. Do not use an original Pico (the one without a 2 in its name): its pins need extra parts, and these pages do not cover it.
- **The controller socket has a pin with about 7.5 volts** (pin 3, for the rumble motors). It must never touch the Pico. The serial socket has a 3.5 V supply pin. It stays unconnected too. You meet the first one only if you build the [controller player](extras.md#the-controller-player-pico-tas).
- **Never connect the Pico's own supply pins** (3V3, VSYS, VBUS) to the console. VBUS, pin 40, carries 5 volts. The two share only the ground wire and the signals.
- **Switch on in this order: the Pico first** (plug in its USB), **then the console.** Switch off the other way round.
- **Do not open the console's power supply.** Nothing here needs it.

Some tests need care too. The first ones we suggest are harmless.

- **Tests that can hang the console.** `biu-sched`, `biu-dram` and `dma-len00` are known for it, and any test may do it on a console nobody has tried. The console then stops answering. Press RESET, or switch it off and on, and start Unirom again. We have not seen lasting harm from it.
- **Tests that write to a memory card.** `card-commit`, `card-busy`, `card-wtime`, `card-io` (it can do both, read and write), `card-badsum1` (it sends writes that the card should refuse) and `pocket-write` (for a PocketStation). Use a card that holds nothing you want to keep, and take your other cards out. **Take the FreePSXBoot card out too once Unirom's menu is up**: Unirom stays in the console's memory, and `card-badsum1` writes to whatever is in slot 1. `card-fetch` and `card-getid` only read.
- **Tests that move the CD laser.** The CD tests here use the drive's ordinary commands, the same as games do. The drive also has service commands that move the laser and its sled directly, past its own checks. We found none of those in the sources here. If you write one yourself, know that it can drive the sled against its stop.
- **`cart-flash` and `cart-idprobe`: leave these alone.** They send commands to the memory chip of a cheat cartridge. The first is made to overwrite it.
- **`reset-mark` and `reset-read`** go together and need somebody at the RESET button. The first leaves the CD drive in an unusual state. Do not start with them.

## How far do you want to go?

**1. One console, one cable.** An evening. You run one of our tests and see whether your console prints what ours did. This is all most people need.

1. [Build the serial link](serial-link.md): get Unirom onto the console, make the cable, put the program on the Pico.
2. [Run a test and compare](run-a-test.md).
3. If you like, [write a test of your own](build-a-test.md).

**2. Several consoles.** One Pico can serve two. The last part of [the serial link page](serial-link.md#more-than-one-console) says how.

**3. The extras.** A Pico that plays a controller recording into the console, a recorder for the printer socket of an old cheat cartridge, and two circuits that we designed but never switched on. They are on [their own page](extras.md), with an honest word about each. You do not need any of them to repeat our measurements.

## What you need for one console

| Part | What it is for |
|---|---|
| An SCPH-1001, 5501, 7001, 7502 or 9001 | The model number is on the label underneath. The serial socket is on the back, marked SERIAL I/O. [Why only these five](serial-link.md#which-consoles). |
| A Raspberry Pi **Pico 2 W** with its pins soldered on | The bridge between USB and the console. A Pico 2 without the W should do as well, but we have only used the W. |
| A PlayStation **link cable**, any brand | You cut it in half and use one plug. The other half is spare. |
| A breadboard and jumper wires | To join the cable's wires to the Pico without soldering. |
| A multimeter that beeps on contact | To find out which wire is which. The colours in these cables follow no rule. |
| A USB cable that carries data | Many charging cables do not. |
| A way to start **Unirom** on the console | See [the serial link page](serial-link.md#1-get-unirom-onto-the-console). Without a modchip that is a memory card prepared with FreePSXBoot. |
| A Windows PC with [Node.js](https://nodejs.org/) | The programs that talk to the console. The bridge script is for Windows. |

And this repository on the PC: on [its front page](https://github.com/AngryEmpathPS1/ps1-console-tests) click **Code**, then **Download ZIP**, and unpack it. Every command in these pages is typed in the top folder, the one that holds `README.md`, `tools` and `consoles`. To get a command window there, open the folder in Explorer, click into the address bar, type `cmd` and press Enter.

**If a command says `Cannot find module` or that a file `does not exist`**, the window is not in the top folder.

### A few words

- **Modchip**: a small chip that somebody has soldered into a console so that it plays copied discs.
- **Breadboard**: a plastic board with rows of holes. What you push into the same short row is connected.
- **Jumper wire**: a short wire with a pin at each end, made for a breadboard.
- **Resistor**: a small part that limits how much current can flow. **In series** means that it sits in the wire, so that everything has to go through it.
- **COM port**: what Windows calls a serial connection. Each has a number, such as COM5.
- **Checksum**: a number worked out from some data. If it comes out the same on both sides, the data arrived whole.

## What is in this folder

- [serial-link.md](serial-link.md): Unirom, the cable, the Pico, the bridge.
- [run-a-test.md](run-a-test.md): the test runner, how to read a log, how to compare it with ours.
- [build-a-test.md](build-a-test.md): how the tests are built, and [the smallest example](example/hello-rig/main.cpp).
- [extras.md](extras.md): the other circuits.
- [firmware/](firmware/README.md): the Pico programs, ready made and as source, with their licences.
- In the folder `tools`: `serialbridge.ps1` (the bridge), `hwrunner.js` (runs tests), `compare.js` (your log against ours), `wires.js` (shows what the Pico reads on the wires; it cannot see RXD and TXD swapped), `picoports.ps1` (names the COM ports), `padmovie.js` (button presses for the controller player).

## What was tried and what was not

**Used on real consoles:** the wiring of the serial link, the Pico programs `pico-serial`, `pico-tas` and `pico-dbcap` as they are here, the bridge script and the test runner. The logs in this repository came through them, or through an FTDI cable before them. Each part's page names the consoles.

**Tried only without a console**, on 2026-12-26: the commands of these pages, typed as they stand in a copy of the package, against a program that imitates a console running Unirom. The tests ran, and the comparison found our logs equal. The bridge script was joined to that program directly, not through a real COM port. All Pico programs were built again from the sources here. The ready-made files hold the same program, apart from the date of the build. `wires.js` was tried against made-up readings. The movie files of `padmovie.js` were compared with those of the tool that we use ourselves.

**Never tried:** nobody has followed these pages from start to end with a new console and a new Pico. If you do, tell us where you got stuck.
