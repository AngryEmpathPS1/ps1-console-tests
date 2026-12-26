# The serial link

This page takes you from a bare console to one that takes programs from your PC. Read [the safety part](README.md#read-this-first-safety) first.

## Which consoles

These pages are for the **SCPH-1001, 5501, 7001, 7502 and 9001**.

- The **SCPH-7501** and the **SCPH-1000** have the same socket, and both have run our tests. But our notes disagree about what two of their signals do while nothing happens. So the check in part 6 may fail with a cable that is right, and we could not tell you why.
- The small white **PSone** has no serial socket.
- For any other model we have not checked whether these pages fit.

## 1. Get Unirom onto the console

[Unirom](https://github.com/JonathanDotCel/unirom8_bootdisc_and_firmware_for_ps1) is a free program by JonathanDotCel. It runs on the console, shows a menu, and takes programs over the serial port. It is not ours and not in this repository. Get it from its own page.

**If your console plays copied discs** (it has a modchip), burn the Unirom boot disc from that page and start it like a game.

**If it does not**, use a memory card. [FreePSXBoot](https://github.com/brad-lin/FreePSXBoot) by brad-lin and others is a memory card image that starts Unirom from the console's own menu. Nothing in the console is changed. This is how we start most of ours.

FreePSXBoot has one image for each version of the console's start program, the BIOS. This is what its list says for the five models:

| Console | BIOS | Look for this in the file's name |
|---|---|---|
| SCPH-1001 | 2.0, 2.1 or 2.2. The label does not say which. Ours has 2.1. | `bios-2.0-1995-05-07-A`, `bios-2.1-1995-07-17-A` or `bios-2.2-1995-12-04-A` |
| SCPH-5501 | 3.0 | `bios-3.0-1996-11-18-A` |
| SCPH-7001, SCPH-9001 | 4.1 American | `bios-4.1-1997-12-16-A` |
| SCPH-7502 | 4.1 European | `bios-4.1-1997-12-16-E` |

1. On the FreePSXBoot page open the folder `images`, then `slot2`. Its authors recommend slot 2. Download the file with `unirom-fastload`, `20220919` (its date, the one we use) and your BIOS in its name. A wrong image does no harm. It just does not start.
2. Put the image on a memory card. The easy way is a memory card that takes an SD card: copy the file onto the SD card as its manual says for PlayStation 1 cards. An ordinary memory card can hold it too, but it has to be written by something that can write whole cards. **Writing the image erases everything on the card**, and the card is then no use for saves.
3. Put the card in **slot 2**. Open the console's lid, with no disc in it. Switch on.
4. In the console's own menu choose **MEMORY CARD** and wait. It takes about 30 seconds.

**You should see** Unirom's menu. **If not:** try the image for another BIOS, and check that the slot is the one the image is made for.

**The BIOS 2.0 of some SCPH-1001 is different.** FreePSXBoot's authors say: take the image from `slot1`, put that card in slot 1, and put any other memory card in slot 2.

Our own consoles start from the slot 1 images, with the card in slot 1. If slot 2 does not work for you, that is the other thing to try.

You do this again after every RESET and every time you switch on.

## 2. Find the wires of the link cable

Cut the cable in the middle and take one half. Take off some centimetres of the outer skin and bare the end of each wire. **The plug is not in the console for any of this.**

The plug has a row of 8 contacts. Set the meter to the setting that beeps. Hold one probe on a contact and touch the wires with the other, one after another, until it beeps. Do that for the whole row, from one end to the other, and write down the colours in order.

One contact has no wire. It is **second from one end**, and it tells you which way round the plug is. Start counting at the end next to it:

| Contact | Name | What it is |
|---:|---|---|
| 1 | RXD | data into the console |
| 2 | (no wire) | the 3.5 V supply. Never connect it. |
| 3 | DSR | a signal into the console |
| 4 | TXD | data out of the console |
| 5 | CTS | a signal into the console |
| 6 | DTR | a signal out of the console |
| 7 | GND | ground |
| 8 | RTS | a signal out of the console |

Go by the names, not by numbers you find elsewhere: many drawings count the row from the other end. A bare wire without a skin is the shield. It beeps to the plug's metal. Tape it off.

**If all 8 contacts have a wire, or more than one has none, stop.** Then this way of telling the two ends apart does not work, and these pages cannot help you with that cable. Use another one.

### Prove that you counted from the right end

Do this before the plug ever goes into a console that is switched on. If you counted from the wrong end, the wire you call GND is really the 3.5 V supply.

1. **Pull the console's power plug out of the wall.** Nothing is connected to the wires, and no two bare ends touch.
2. Plug the cable into the console's SERIAL I/O socket.
3. Set the meter to ohms. Hold the two probes together and remember what it shows. It is close to 0.
4. Hold one probe on the metal edge of the console's **AV MULTI OUT** socket, which is ground. Touch the wire you call GND with the other.

**You should see** the same as in step 3, close to 0, and it stays there. **If it shows anything else, stop.** You counted from the wrong end, or the cable is not wired as we think. Do not use it.

Pull the plug out of the console again.

## 3. Put the program on the Pico

1. Hold down the white button marked BOOTSEL on the Pico and plug its USB cable into the PC. Let go of the button.
2. A drive called RP2350 appears. **If not:** the cable may only charge, or the button was let go too early.
3. Copy [pico_serial_pico2_w.uf2](firmware/pico-serial/pico_serial_pico2_w.uf2) onto it. It is for the Pico 2 W, the one with a metal can on the board. For a Pico 2 without the W take `pico_serial_pico2.uf2`, from the same folder. It is made from the same source, but we have not used it ourselves.
4. The drive goes away by itself. That is right: the Pico has restarted with its new program.
5. Type `powershell -NoProfile -ExecutionPolicy Bypass -File tools/picoports.ps1`

**You should see** a list with the names `PSX SIO1`, `PSX SIO1 B`, `PSX SIO1 C`, `PSX SIO1 D` and `PSX relay`, each with a COM number. Write down the number of **PSX SIO1 B**: that is the Pico's console port 2, and you will use it first.

## 4. Join the cable to the Pico

Unplug the Pico from the PC. The console is off, its power plug is out of the wall, and the cable is not in it.

**Hold the Pico with the chips facing you and the USB socket at the top.** Pin 1 is top LEFT, pin 20 bottom left, pin 21 bottom right, pin 40 top right. **Pin 40 carries 5 volts**, so do not start from the wrong corner. Raspberry Pi has a picture of it: [Pico 2 W](https://datasheets.raspberrypi.com/picow/pico-2-w-pinout.pdf), [Pico 2](https://datasheets.raspberrypi.com/pico/Pico-2-Pinout.pdf).

**Check the corner with nothing joined to the Pico.** Plug it into the PC, set the meter to DC volts, and hold the black probe on pin 3. Pin 40 reads about 5 volts and pin 1 about 3.3. If it is the other way round, you started from the wrong corner. Unplug the Pico again. The names are printed on the underside of the board too: pin 1 is GP0 there, and pin 40 is VBUS.

The Pico has several console ports. **Use port 2.**

| Console's wire | Pico pin, port 2 | (its GP number) |
|---|---:|---|
| RXD, contact 1 | **11** | GP8 |
| TXD, contact 4 | **12** | GP9 |
| GND, contact 7 | **13** | GND |
| CTS, contact 5 | **14** | GP10 |
| RTS, contact 8 | **15** | GP11 |
| DSR, contact 3 | **16** | GP12 |
| DTR, contact 6 | **17** | GP13 |

No resistors are needed with a Pico 2. Nothing else on the Pico is connected.

### Check it with the meter

The cable is still not in the console, and the Pico is not in the PC.

1. Each contact of the plug beeps to its Pico pin, and to no other.
2. **Check RXD and TXD a second time.** Contact 1 beeps to pin 11, contact 4 to pin 12. If these two are swapped, the Pico and the console both drive the same wire, against each other, and that can damage either. **The Pico cannot be relied on to notice this swap, and `wires.js` may still say GOOD. Only your meter finds it.**
3. No contact beeps to pin 40.

## 5. Start the bridge

Keep to this order.

1. Plug the Pico into the PC.
2. Plug the cable into the console's SERIAL I/O socket. The console is still switched off.
3. Now put the console's power plug back into the wall. Switch the console on and start Unirom (part 1). Leave it at its menu.
4. On the PC type the next line, with the number of **PSX SIO1 B** in the place of the x in COMx: `powershell -NoProfile -ExecutionPolicy Bypass -File tools/serialbridge.ps1 -Com COMx -Port 4000`

**You should see** `serialbridge: COMx at 115200 baud on 127.0.0.1:4000`, with your number. Leave that window open. It passes everything between the Pico and the other programs, which reach it at the address `127.0.0.1:4000`. That address exists only inside your PC.

**If it stops with an error**, look for one of these in it:

- `The port 'COMx' does not exist`: the number is wrong, or the Pico is not plugged in. Look at the list of `picoports.ps1` again.
- `Only one usage of each socket address`: another program on your PC uses the number 4000, perhaps an older bridge window. Close that, or take another number here and in all later commands.
- `Access to the port 'COMx' is denied`: another program has that COM port open. Close it.

The script also makes a folder `console-queue` in the top folder and keeps a small status file there. You can delete it when the bridge is closed.

## 6. Check the wires

Open a second command window in the top folder, and with Unirom's menu on the screen type: `node tools/wires.js --link=127.0.0.1:4000`

**You should see** a line that starts with `GOOD`. It means that the Pico has found a console and switched its port on. It does not prove that RXD and TXD are the right way round. That was your meter's job. Go on to [run a test](run-a-test.md).

**If it says NOT YET**, it shows what it read on each wire and which ones are wrong. Before you touch a wire, switch the console off, pull its power plug, then the cable out of the console, then the Pico's USB.

- Everything reads 0: the console is off, or the GND wire has no contact.
- The pairs are swapped: CTS and RTS were taken for each other, and DSR and DTR too. Exchange them.
- Anything else: a loose wire. That was the cause nearly every time it happened to us.

Then do the meter check of part 4 again, and start again at part 5.

**If every wire is right by the meter and it still says NOT YET**, use the Pico's **port 1**, which is on from the start. Our own SCPH-9001 is on that port, and we have not seen one pass the check on port 2.

1. Switch the console off. Pull its power plug, then the cable out of the console, then the Pico's USB.
2. Move the seven wires:

| Console's wire | Pico pin, port 1 | (its GP number) |
|---|---:|---|
| RXD, contact 1 | **1** | GP0 |
| TXD, contact 4 | **2** | GP1 |
| GND, contact 7 | **3** | GND |
| CTS, contact 5 | **4** | GP2 |
| RTS, contact 8 | **5** | GP3 |
| DSR, contact 3 | **6** | GP4 |
| DTR, contact 6 | **7** | GP5 |

Then do the meter check of part 4 again, with these pins: contact 1 to pin 1, contact 4 to pin 2. Start again at part 5, with the COM number of **PSX SIO1**. Leave out part 6, because `wires.js` knows port 2 only.

## Where this has run

The Pico program is version 7.05. This version and the ones before it have carried test runs on an SCPH-1000, 1001, 5501, 7001, 7501, 7502 and 9001, and on a PSone with wires soldered to its board.

## The other way: a ready-made cable

Before the Pico we used a USB serial cable by FTDI, the **TTL-232R-3V3**. The number at the end matters: there is a 5 V model that looks alike. It needs only three wires and no Pico, and many of our older logs came through it.

| FTDI wire | Console's wire |
|---|---|
| black (ground) | GND |
| orange | RXD |
| yellow | TXD |

Tape off every other wire by itself. The FTDI's red wire carries 5 volts from the USB socket and must touch nothing. Prove the count of part 2 first, and check the three wires with the meter. Then start the bridge with the cable's COM number and go straight to [run a test](run-a-test.md). `wires.js` is only for the Pico.

A few tests need the signals CTS, RTS, DSR and DTR, or a speed that this cable cannot make. Those need the Pico.

## More than one console

One Pico serves two consoles, on its ports 1 and 2. The pins are in the two tables above. Each console gets its own cable, and each cable gets all the checks.

- **Before you join or move any wire, switch both consoles off, pull their power plugs and both cables, then the Pico's USB.** Afterwards the Pico goes in first, then the consoles.
- `wires.js` is for the console on port 2. Give it that window's number.
- Each console has its own bridge window and its own number. Start the first with `-Port 4000` and the second with the COM number of its port and `-Port 4010`. Keep the numbers apart like that: each bridge uses the two numbers after its own as well.
- Say which console a test is for with `--link=127.0.0.1:4010`, and give each its own `--out` folder.
- Label the cables. We have mixed up consoles more than once. The test `machine-id` prints what a console says about itself.
- For more than two consoles take a second Pico.

The program has ports 3 and 4 too. Leave them alone. Port 3 guesses what kind of console is on it, and a swapped pair of wires can make it guess wrong. Two pins of port 4 can be harmed by a console that is on while the Pico is off.

The Pico 2 W can also do all this over Wi-Fi. We left that out here, because it has no protection: anybody in the same network could run programs on your console.
