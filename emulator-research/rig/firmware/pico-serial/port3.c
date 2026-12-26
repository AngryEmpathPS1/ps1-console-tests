/*
 * pico-serial's THIRD PORT (2026-11-07): the PSone (SCPH-101, PM-41 board) on the same Pico - a UART in PIO (pioport.c since
 * 2026-11-13, which holds the code and arms this port as pads or as a socket by what its pins read; was port3.pio: the
 * RP2350's two UARTs are ports 1 and 2), its own USB serial port (CDC interface 3, "PSX SIO1 C"), the plain bridge only.
 * The PSone is wired once: no wires moved between tests.
 *
 * THE PSONE HAS NO SERIAL SOCKET: its six SIO signals are solder pads on the CPU's own pins 70-75 (psx-spx "PSone Serial
 * Port": RTS 70, CTS 71, DTR 72, DSR 73, TxD 74, RxD 75 - on our board the five-pad cluster under D101 and the lone pad
 * under pin 100, the rig's pages). So it has none of a socketed console's circuit:
 *   - TxD and RxD are the CPU's own levels, as at a socket (through 22 ohm there, not inverted - the same polarity as ports 1-2);
 *     RxD has a 1K pull-up to 3.5 V, so the Pico's TX is OPEN DRAIN (pioport.pio: driven low or released, never high);
 *   - the four handshake lines are the CPU's side of the socket's inverting transistors: ACTIVE LOW. A socketed console's CTS /
 *     DSR read "ready" with nothing plugged in (the socket's 1K pull-ups, the transistor inverting them); the PSone's pads hold
 *     the CPU's CTS / DSR LOW through 1K pull-downs - the same "ready". So here asserted = released (the PSone's pull-down) and
 *     not asserted = driven HIGH - the mirror of ports 1-2 (released / driven low). The CPU's RTS / DTR come out active low too:
 *     a pad read low is the line asserted (reported as DCD / DSR set).
 *   KNOWN-OPEN: the handshake polarity is the circuit's reading (psx-spx's PU-23 schematic, the bridge's own 7501 measurement
 *   of the socket side, 2026-10-23), not yet a PSone measurement; the data lines need none of it.
 *
 * WIRING (pins 21-27, the right-hand edge's bottom - ports 1 and 2 are pins 1-7 and 11-17 on the left; colours are the first
 * link-cable half's, the rig's pages):
 *   pin 21 GP16  TX   -> PSone RxD pad (orange)     pin 22 GP17  RX   <- PSone TxD pad (black)
 *   pin 23 GND        -- PSone ground (blue)        pin 24 GP18  RTS  -> PSone CTS pad (green)
 *   pin 25 GP19  (in) <- PSone RTS pad (brown)      pin 26 GP20  DTR  -> PSone DSR pad (yellow)
 *   pin 27 GP21  (in) <- PSone DTR pad (red)
 * (The bridge's own RESET-servo code moved from GP16 to GP22 for this: our servo sat on the TAS Pico.)
 *
 * IT LISTENS FIRST, as port 2: every pin an input with a weak pull-down until a powered PSone reads right for 200 ms - RxD high
 * (its 1K pull-up, GP16), TxD idling high (GP17), CTS and DSR low (their 1K pull-downs, GP18, GP20); RTS / DTR are the CPU's
 * outputs and either level. The PSone's TxD idles high once Unirom has set its SIO up, so the port arms with Unirom at its menu.
 * A PSone that is off reads all low and the port waits.
 * 8N1 at the host's rate (any; parity and other formats are not in the PIO programs - Unirom, the runner and the link games use
 * 8N1). STATUS: the port opened at 1,203 baud gets "P3 LISTENING|ARMED PADS|ARMED SOCKET GP16..21=b b b b b b" every half second (tools/pstatus.js).
 */
#include "port3.h"
#include "pioport.h"

/* TX, RX, RTS out, RTS in, DTR out, DTR in: GP16-21 (pins 21-27) */
static pioport P3 = { .name = "P3", .num = 3, .pin = { 16, 17, 18, 19, 20, 21 }, .itf = P3_ITF, .epNotif = 0x87 /* usb_descriptors.c */,
                      .commItf = 6 /* SERIAL_STATE's wIndex */, .statusBaud = 1203 };

void port3_init(void) { pioport_init(&P3); }
bool port3_task(void) { return pioport_task(&P3); }
void port3_line_state(bool dtr, bool rts) { pioport_line_state(&P3, dtr, rts); }
void port3_line_coding(cdc_line_coding_t const *lc) { pioport_line_coding(&P3, lc); }
