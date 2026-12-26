/*
 * pico-serial's FOURTH PORT (2026-11-13): a fourth console on the same Pico - up to seven consoles on two bridge
 * Picos. A UART in PIO (pioport.c, the same code as port 3), its own USB serial port (CDC
 * interface 4, "PSX SIO1 D"), the plain bridge only. It arms as a SOCKETED console (a cut link-cable half, port 2's levels) or
 * as a PSONE'S PADS (port 3's), whichever its pins read - see pioport.c.
 *
 * THE PINS: the only six left. Ports 1-3 hold GP0-5, GP8-13 and GP16-21; GP22 is the RESET servo's (servo.c); a Pico 2 W's radio
 * has GP23-25 and GP29 inside the board. Free: GP6, GP7, GP14, GP15, GP26, GP27, GP28. GP28 stays spare.
 *
 * WIRING (a socketed console's link-cable half: the wire names are the CONSOLE'S socket pins, psx-spx "Pinouts - SIO Pinouts";
 * find each wire's job as the rig's page on the serial link does - the two "3 V" wires CTS / DSR, the two "0 V"
 * wires RTS / DTR):
 *   pin 9  GP6   TX   -> console pin 1 RXD          pin 10 GP7   RX   <- console pin 4 TXD
 *   pin 8  GND        -- console pin 7 GND          (pins 18, 23, 28, 33, 38 are grounds too)
 *   pin 19 GP14  RTS  -> console pin 5 CTS  (3 V)   pin 20 GP15  (in) <- console pin 8 RTS  (0 V)
 *   pin 31 GP26  DTR  -> console pin 3 DSR  (3 V)   pin 32 GP27  (in) <- console pin 6 DTR  (0 V)
 *   console pin 2 (3.5 V out): NOT connected.
 * A pair the wrong way round (a "3 V" wire on GP15 or GP27) never arms: the status line shows which (tools/pstatus.js --port=3385).
 * LEAVE THIS PORT UNUSED unless you know why not: GP26 and GP27 are not failsafe (an RP2350 without power takes at most 0.5 V there), the other pins of ports 1 to 3 are. On an ORIGINAL Pico (RP2040) put 1K in series on the
 * RX wire (main.c: the console's push-pull TXD into an unpowered RP2040).
 */
#include "port4.h"
#include "pioport.h"

/* TX, RX, RTS out, RTS in, DTR out, DTR in */
static pioport P4 = { .name = "P4", .num = 4, .pin = { 6, 7, 14, 15, 26, 27 }, .itf = P4_ITF, .epNotif = 0x89 /* usb_descriptors.c */,
                      .commItf = 8 /* SERIAL_STATE's wIndex */, .statusBaud = 1204 };

void port4_init(void) { pioport_init(&P4); }
bool port4_task(void) { return pioport_task(&P4); }
void port4_line_state(bool dtr, bool rts) { pioport_line_state(&P4, dtr, rts); }
void port4_line_coding(cdc_line_coding_t const *lc) { pioport_line_coding(&P4, lc); }
