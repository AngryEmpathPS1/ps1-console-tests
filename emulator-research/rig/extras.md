# The extras

None of this is needed to repeat our measurements. Read [the safety part](README.md#read-this-first-safety) first. It matters more here.

| What | Has it run on a real console? | What you get here |
|---|---|---|
| [The controller player](#the-controller-player-pico-tas), `pico-tas` | Yes: an SCPH-5501, a PSone | program, source, wiring |
| [The cartridge recorder](#the-cartridge-recorder-pico-dbcap-and-cartrom), `pico-dbcap` | Yes: an SCPH-1000, 1001, 7001 and 7501 | program, source, wiring. It needs a cartridge program that you would have to build yourself. |
| Our cartridge program, `cartrom` | Yes: the same four, and an SCPH-5501 | source to read, nothing ready to use |
| [The sound recorder](#never-switched-on-pico-audio-and-pico-sync), `pico-audio` | **No, never** | source only |
| [The picture timer](#never-switched-on-pico-audio-and-pico-sync), `pico-sync` | **No, never** | source only |

All programs and sources are in [firmware/](firmware/README.md). How to put a program on a Pico is [step 3 of the serial link page](serial-link.md#3-put-the-program-on-the-pico).

## The controller player: `pico-tas`

A Pico 2 W that takes the place of a controller. It answers the console the way a pad does, and presses the buttons from a list, called a movie.

**What it has done.** On 2026-11-06 it played a recording of 2,275 pad readings into an SCPH-5501, through the console's own menus, and the console followed it to the last picture. It also presses a button when the PC asks for it, which is how we start a PSone without a hand on the pad.

**What it cannot do.** It cannot play a game for you. Duke Nukem: Total Meltdown and Doom followed their recordings through the menus and into the level, and then went their own way. The movie counts pad readings, but in play these games go by the clock, and a console's loading times are never quite the same.

### The cable

Cut a controller extension cable and keep the end with the **plug that goes into the console**. **Tape every wire end by itself, and from now on bare only the one or two you are working on.** A probe must never touch two wires at once.

The contacts are numbered 9 to 1 from left to right when you look **into the console's socket**, in three groups: 9 8 7, 6 5 4, 3 2 1. The plug, looked at from the front, is the mirror image of that. It is easy to count from the wrong end, so prove it, in two steps.

**First the ground, with the console's power plug out of the wall.**

1. With the plug in your hand, find the wire of the 4th contact from your number 1 by the beep.
2. Plug the cable into the console. Set the meter to ohms. Hold one probe on the metal edge of the console's AV MULTI OUT socket, which is ground, and the other on that wire. It must show the same as when you hold the two probes together, close to 0.
3. **If it does not, stop.** Try the 6th contact. If that one is the ground, you counted from the wrong end: turn your numbers round and start again.

**Then the 7.5 volts, with the console on.**

1. The ground wire is bare, and one other. All the rest are taped. Put the power plug back and switch the console on. Set the meter to DC volts and hold the black probe on the ground wire.
2. Touch the bare wire with the red probe and write down what it reads. Switch the console off, tape that wire again, bare the next one, switch on, and read that. Do this for each wire. Several may read about 3.5 V. **Only one reads about 7.5 V.**
3. Switch the console off, pull its power plug and the cable.

**Stop here and check your count, before anything goes to the Pico.** 7.5 V must be the 3rd contact from your number 1, ground the 4th, and 3.5 V the 5th. If they are the 7th, 6th and 5th, you counted from the wrong end. Turn the numbers round and check again. Tape off the 7.5 V wire for good.

Find the other wires by the beep, with the plug out of the console. For the Pico's pin numbers hold it as [the serial link page](serial-link.md#4-join-the-cable-to-the-pico) says: chips facing you, USB socket at the top, pin 1 top left.

**Join the wires with the Pico out of the PC and the plug out of the console.** Then check with the meter: each contact beeps to its Pico pin and to no other, and contact 3 beeps to none. Contact 5 goes through its resistor, so it does not beep.

| Contact of the plug | Name | Pico 2 W |
|---:|---|---|
| 1 | DAT | GP6 (pin 9) |
| 2 | CMD | GP2 (pin 4) |
| 3 | about 7.5 V | **NOTHING. Tape it off.** |
| 4 | GND | GND (pin 3) |
| 5 | 3.5 V | GP8 (pin 11), **only through a resistor of 10 kilohm**. You can leave it off, see below. |
| 6 | SEL | GP4 (pin 6) |
| 7 | CLK | GP3 (pin 5) |
| 8 | (not used) | nothing |
| 9 | ACK | GP7 (pin 10) |

The wire to GP8 tells the Pico when the console is switched on, so that a movie starts at the right moment and starts again next time. If you leave it off, start the Pico afresh before each try.

A small lamp helps: GP15 (pin 20) to a resistor between 330 ohm and 1 kilohm, to the long leg of an LED, its short leg to GND. Slow blinking means that it waits for the console. When it stays on, the movie plays.

### Try it

The player goes on the Pico once. It is [psx_tas_pico2_w.uf2](firmware/pico-tas/psx_tas_pico2_w.uf2), for the Pico 2 **W** only.

1. Write a list of presses as a text file, for example `presses.txt`. Each line says for how many readings of the pad, and which buttons. Most programs read the pad 60 times a second. `900` waits for about fifteen seconds, `8 DOWN` holds DOWN for a moment, `60` waits a second, `8 UP` holds UP.
2. Turn it into a movie: `node tools/padmovie.js presses.txt --board=pico2w --out=movie.uf2`
3. Put `movie.uf2` on the Pico the same way as the player: BOOTSEL button, then copy. The player stays on it.
4. Console off, **no memory cards in it**, no disc. Plug the cable into controller port 1.
5. Plug in the Pico's USB first. Then switch the console on.

**You should see** the console's menu, and after a while the pointer moving by itself. **If nothing moves:** check DAT and ACK first. If the presses come too early or too late, change the first number. The menu's start took about 14 seconds on ours.

`node tools/padmovie.js --help` lists the buttons. The movies from `padmovie.js` have not been played on a console yet. Their files are the same, byte for byte, as those of the tool we made ours with.

Without a movie, the Pico can press CROSS when you ask: it shows up as a COM port called `PSX TAS`, and a line with an `X` sent to it presses the button.

## The cartridge recorder: `pico-dbcap` and `cartrom`

Early PlayStations have a socket at the back for cheat cartridges such as the GameShark, and some of those cartridges have a printer socket (25 pins, "DB-25"). We replaced the program in our own cartridges with one of ours. It writes down the state of the console right after power-on, before the console's own start program has changed it. Then it starts our test runner, without Unirom or a memory card. The Pico listens at the printer socket and passes the bytes to the PC. So the serial port is free, and can itself be tested.

**You cannot rebuild this from here, and we do not advise it yet:**

- Putting our program into a cartridge **wipes out the maker's program**. We have no tool that saves it first and is safe for a cartridge we do not know. So there is no ready-made cartridge program here. The source is there to read. The tests `cart-flash` and `cart-idprobe` in this repository send commands to a cartridge's memory chip, and `cart-flash` is the half of our writing tool that runs on the console. Leave both alone.
- The program carries others inside it that are not in this package.
- **We never measured the voltage at the cartridge's printer socket.** Its chips are probably 5 volt types. That is why a resistor sits in every wire.
- The Pico's program stopped a few times for a reason we do not know. It now restarts itself.

If you know what you are doing and have a cartridge program of your own that speaks to the printer socket, this is how ours is wired. A Pico 2, **1 kilohm in series in every signal wire**:

| Printer socket pin | Name | Pico 2 |
|---:|---|---|
| 2, 3, 4, 5, 6, 7, 8, 9 | data 0 to 7, in this order | GP0, GP1, GP2, GP3, GP4, GP5, GP6, GP7 |
| 10 | STB, the Pico's answer | GP9 |
| 11 | ACK, "a byte is there" | GP8 |
| 25 | ground | GND, without a resistor |

- Give the Pico its power first, then the console. Switch the console off before the Pico loses its power.
- Leave **GP10 empty**. The source speaks of a wire from there to the console's RESET. Nobody has fitted one, and the circuit we once drew for it is not safe.
- For the first try use `pico_dbcap2_ro_pico2.uf2`. It only listens: STB is the only line it can drive. The full one is `pico_dbcap2_pico2.uf2`.
- The source has a second socket on other pins. We left its wiring out, because three of those pins do not stand 5 volts.

## Never switched on: `pico-audio` and `pico-sync`

Both are written, build without errors, and passed their tests on the PC. **Neither has ever been on a Pico, let alone at a console.** So there is no ready-made file and no wiring here, only the source, whose heads say what was planned. Treat every pin in them as a plan, not as advice.

- `pico-audio` is meant to record the console's sound without loss, through a converter board with a PCM1808 chip.
- `pico-sync` is meant to write down when each picture of up to eight consoles begins, so that recordings can be laid side by side.
