# The Pico programs

Programs for the Raspberry Pi Pico 2 and Pico 2 W. A `.uf2` file is a ready-made program: hold the BOOTSEL button while you plug in the Pico, and copy the file onto the drive that appears. Read [the safety part](../README.md#read-this-first-safety) before you connect one to a console.

| Folder | What it does | Ready made | How to use it |
|---|---|---|---|
| `pico-serial` | the bridge between USB and the console's serial port | for the Pico 2 W, and for the Pico 2 (built from the same source, not used by us) | [the serial link](../serial-link.md) |
| `pico-tas` | plays button presses into the controller port | for the Pico 2 W | [the controller player](../extras.md#the-controller-player-pico-tas) |
| `pico-dbcap` | records the bytes from a cheat cartridge's printer socket | for both, `_ro` is the one that only listens | [the cartridge recorder](../extras.md#the-cartridge-recorder-pico-dbcap-and-cartrom) |
| `cartrom` | our program for the cartridge | nothing, source to read | the same page |
| `pico-audio` | sound recorder | nothing, **never tried** | [never switched on](../extras.md#never-switched-on-pico-audio-and-pico-sync) |
| `pico-sync` | picture timer | nothing, **never tried** | the same page |

There are no files for the original Pico. Its pins need extra parts that these pages do not cover.

## Is the file the right one?

The SHA-1 sums of the ready-made files. On Windows `certutil -hashfile <file> SHA1` prints the sum of yours.

```
d499d1aaf2a134911cac0bd0d484199a1e023e49  pico-serial/pico_serial_pico2.uf2
c0ad71be0d828a33c76ad0892c19f88488e54874  pico-serial/pico_serial_pico2_w.uf2
810d147ff296c926ac320c9b4af36c0ed5c6aaf6  pico-tas/psx_tas_pico2_w.uf2
672edd7007d1690efd0cf818ac7f9bb3d2210ef0  pico-dbcap/pico_dbcap2_pico2.uf2
989619fdda0cf466d63fd31b8908da0d6a31df1e  pico-dbcap/pico_dbcap2_ro_pico2.uf2
```

They hold no network name and no password. The Wi-Fi in the `_w` files is off until somebody gives them a network.

## Build them yourself

With Docker running, in the top folder of this repository: `node emulator-research/rig/firmware/build.js pico-serial`. In its place you can put `pico-tas`, `pico-dbcap`, `pico-audio`, `pico-sync` or `all`. The first run makes a Docker image of about 4 GB with the compiler and Raspberry Pi's Pico SDK 2.1.1, which takes a while.

**You should see** the names of the new files in a folder `build`, and behind each that it is the same program as the ready-made file. Only the date inside may differ. We did this with every program here on 2026-12-26.

## Comments in the sources

The code is what runs on our Picos. In the comments we took out names and notes that mean nothing outside. Some still name tools or tests that are not here. Ignore those.

## Licences

Our own code is under the [MIT licence](../../../LICENSE) of this repository. The ready-made files also hold the Pico SDK, TinyUSB and, in the `_w` files, lwIP and the Wi-Fi driver with its firmware. Their terms are in [NOTICES.txt](NOTICES.txt) and [newlib-copyright.txt](newlib-copyright.txt). If you pass a `.uf2` file on, pass these two on with it. **The `_w` files may only be used on boards with a chip by Raspberry Pi.**
