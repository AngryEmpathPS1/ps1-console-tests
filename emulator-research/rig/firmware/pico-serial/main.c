/*
 * pico-serial - a Raspberry Pi Pico (2) as the PlayStation's serial port bridge to a PC (2026-10-19).
 *
 * WHY. The console's serial port (SIO1) talks to the PC for Unirom and the test runner, and to the page's emulated console
 * over the link cable for link games. The FTDI TTL-232R cable that does it now has RTS and CTS only, and its FT232R
 * cannot make Duke Nukem: Total Meltdown's (and Formula 1's race's) 2,116,800 baud closer than -5.5%; Duke also drives RTS and DTR independently. A Pico has a UART whose
 * fractional divider makes that rate within 0.2% (RP2350, 150 MHz: 150e6 / (16 x 4 27/64) = 2,120,141), and a pin for
 * every line, at the console's 3.3 V.
 *
 * WHAT IT IS. A USB CDC-ACM serial port (a COM port with Windows' own driver). The PC's line coding sets the UART's rate
 * and format; the PC's DTR and RTS (SET_CONTROL_LINE_STATE) drive two pins; the console's DTR and RTS come back as the
 * port's DSR and DCD (SERIAL_STATE - CDC-ACM has no CTS bit, so the console's RTS is reported as DCD: software reads
 * dataCarrierDetect where an FTDI would give clearToSend). Bytes go both ways as they arrive, the USB side flushed at
 * once (a full-speed frame, 1 ms, is the latency - the FTDI's with its latency timer at 1 ms).
 *
 * THE LINES ARE ACTIVE HIGH on the console's connector (SCEA developer BBS, 1995: "the PSX assumes DTR, CTS, etc are
 * active high"; this emulator's SerialPort: a line set reads 1 at the other end), and the bridge is wired as the OTHER
 * CONSOLE of a link cable would be (psx-spx "PSX Serial Port Connection", the PU-23 circuit):
 *   - the console's RTS and DTR leave its socket through transistors to ground (Q105) - OPEN COLLECTOR, nothing on the
 *     console's side pulls them up: the far end's input does (a console's 1K to 3.5 V). So GP3/GP5 have pull-ups, and
 *     read high when the console asserts (its transistor off) and low when it does not;
 *   - the console's CTS and DSR inputs have their own 1K pull-ups to 3.5 V (a socket with nothing in it reads "ready" -
 *     how the three-wire FTDI cable works, the rig's pages). So GP2/GP4 never drive high: asserted = the pin
 *     released (an input; the console's pull-up raises it), not asserted = driven low - a console's own transistor.
 *     At power-on both are released: until a host says otherwise the console sees what the FTDI cable gives it.
 * A HOST MUST ASSERT RTS (and DTR) once it opens the port: SIO1 sends only "when CTS=On" (psx-spx SIO_CTRL bit 0), so a
 * host that opens with RTS off (.NET's SerialPort default) holds the console's output. tools/serialbridge.ps1 asserts
 * both; pyserial and Chrome's Web Serial do on open.
 * RP2350 (Pico 2) pins are 3.3 V-failsafe, so a console that is on beside a Pico that is not back-powers nothing; the
 * console's TXD (push-pull through 22 ohm) into an UNPOWERED RP2040 would - put 1K in series on GP1 for an original Pico.
 *
 * WIRING (pins as the FT232H's D0-D5; the console's from psx-spx "Pinouts - SIO Pinouts"):
 *   GP0  TX   ->  console pin 1 RXD          GP1  RX   <-  console pin 4 TXD
 *   GP2  RTS  ->  console pin 5 CTS          GP3  (in) <-  console pin 8 RTS   (reported as DCD)
 *   GP4  DTR  ->  console pin 3 DSR          GP5  (in) <-  console pin 6 DTR   (reported as DSR)
 *   GND       --  console pin 7 GND          console pin 2 (3.5 V out): NOT connected.
 * The LED (GP25 on a Pico 2) shows USB traffic; the W's, on the radio chip, is wifi.c's: lit on the network, off at traffic.
 *
 * LINK MODE (2026-10-22, link.h): opened at LINK_BAUD, the bridge speaks one in-band stream with a page whose emulated
 * console is the other end of a link cable (our emulator) - the rate, format and lines in order with the bytes,
 * the console's lines back in band, bytes with errors marked. A rate, format or line change waits until the UART has sent
 * every byte before it (the order the page's console made them in) while the console's bytes go on being read; and each
 * event keeps its distance in time from the one before it, both ways (link.h, version 2). Any other rate is the plain
 * bridge above, unchanged.
 *
 * RELAY MODE (2026-11-07, relay.c): the relay's own USB port (CDC interface 2) opened joins the two consoles as a link cable does (PIO wires)
 * and streams every byte and line change, timestamped - see relay.c.
 *
 * A SECOND CONSOLE (2026-11-07, port2.c): UART1 on pins 11-17, the second USB serial port (CDC interface 1), the plain bridge
 * only - armed once its pins read a console wired the crossed way (see port2.c).
 * A THIRD, THE PSONE (2026-11-07, port3.c): its SIO solder pads on pins 21-27, a UART in PIO, CDC interface 3 ("PSX SIO1 C"),
 * the plain bridge only, armed as port 2 is once its pins read a PSone (its handshake lines active low - see port3.c).
 * A FOURTH (2026-11-13, port4.c): GP6/7 + GP14/15 + GP26/27, CDC interface 4 ("PSX SIO1 D"). Ports 3 and 4 are one code
 * (pioport.c) that arms as a PSone's pads or a socketed console by what the pins read - so a second bridge Pico runs this same
 * firmware with four socketed consoles (the rig's page on the serial link).
 *
 * ON WIFI (2026-11-02, wifi.c, the Pico 2 W only): the same bridge on TCP 3335 of the home network, as tools/serialbridge.ps1
 * gives it on a PC, the network kept in flash by tools/picowifi.ps1 (the port opened at WIFI_CFG_BAUD). The console's bytes go
 * to USB and to the network alike; either side's bytes go to the console. A network client holds the console's CTS and DSR on,
 * whatever a USB host does with its lines.
 * THE PORT OPENED AT 1,200 BAUD restarts the Pico as a USB drive for its next .uf2 (the SDK's stdio_usb does the same): new
 * firmware without the BOOTSEL button. The IR port (2026-10-25, ir.c, a second CDC port) was taken out on 2026-11-02.
 *
 * Built by tools/picoserialbuild.js with the TAS player's image (pico-tas/): pico_serial_pico2.uf2 etc. Run on consoles
 * since 2026-10-22 (the link, the runner).
 */
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "tusb.h"
#include "device/usbd_pvt.h"
#include "pico/bootrom.h"
#include "link.h"
#include "servo.h"
#include "port2.h"
#include "port3.h"
#include "port4.h"
#include "relay.h"
#include "uarttx.h"
#ifdef PSX_WIFI
#include "wifi.h"
#endif

#define BR_UART      uart0
#define PIN_TX       0
#define PIN_RX       1
#define PIN_RTS_OUT  2     /* -> console CTS */
#define PIN_RTS_IN   3     /* <- console RTS, reported as DCD */
#define PIN_DTR_OUT  4     /* -> console DSR */
#define PIN_DTR_IN   5     /* <- console DTR, reported as DSR */
#ifdef PICO_DEFAULT_LED_PIN
#define PIN_LED      PICO_DEFAULT_LED_PIN
#endif

#define EP_NOTIF     0x81  /* usb_descriptors.c */

static uint8_t lastState = 0xFF;
static bool linkMode = false, helloDue = false;
static bool cfgMode = false;                         /* the USB port carries the network's settings (wifi.c), not the console */

/* THE CONSOLE'S BYTES BY INTERRUPT, outside link mode (2026-11-02): while the main loop talks to the radio chip (a packet out takes
 * a millisecond and more) the UART's 32-byte FIFO, 2.8 ms at 115,200 baud, overflowed - a run over WiFi lost its log's last 22
 * bytes, and the next stalled. The interrupt empties it into this ring at once; the loop takes from the ring. Link mode polls the
 * UART itself as it always has (each byte's moment is its read: link.h), so there the interrupt is off. */
/* 8 KB since 2026-11-13: at 2,116,800 baud (211 bytes a millisecond) 4 KB was 19 ms of the loop away from USB. */
#define RX_RING 8192
static volatile uint16_t rxRing[RX_RING];            /* the UART's data register: the byte and its error bits */
static volatile uint32_t rxHead = 0, rxTail = 0;
static uarttx tx0;                                   /* the PC's bytes for the console (uarttx.h), plain mode */
static void onUartRx(void) {
    if (relay_has(1)) uarttx_drop(&tx0); else uarttx_irq(&tx0);   /* the relay has the pins (relay.c) */
    while (uart_is_readable(BR_UART)) {
        const uint16_t dr = (uint16_t)uart_get_hw(BR_UART)->dr;
        if (relay_has(1)) { relay_rx(1, dr); continue; }   /* relay.c listens */
        if (rxHead - rxTail < RX_RING) { rxRing[rxHead % RX_RING] = dr; rxHead++; }   /* full: the newest go, as the FIFO would drop them */
    }
}
static void rxInterrupt(bool on) {
    uarttx_drop(&tx0);                                /* plain mode's ring is empty at a switch (link mode writes the UART itself) */
    uart_set_irq_enables(BR_UART, on, false);
    if (!on) rxTail = rxHead;                         /* plain mode's leftovers are no link-mode bytes */
}
/* A RATE OR FORMAT FOR PLAIN MODE waits until the UART has sent what the PC sent before asking (uarttx.h); meanwhile the PC's
 * later bytes stay in USB's buffer. From the PC's line coding and the network's rate port (wifi.c). */
static bool ratePending = false;
static uint32_t pendRate; static uint pendData = 8, pendStop = 1; static uart_parity_t pendPar = UART_PARITY_NONE;
void bridge_rate(uint32_t rate) { pendRate = rate; ratePending = true; }
static void rateApply(void) {
    if (!ratePending || !uarttx_idle(&tx0)) return;
    uart_set_baudrate(BR_UART, pendRate);
    uart_set_format(BR_UART, pendData, pendStop, pendPar);
    ratePending = false;
}
static uint32_t bootselAt = 0;                       /* the 1,200-baud touch: the USB drive, once its answer has gone */
static link_parser lp;
/* LINK MODE'S CLOCK (link.h, version 2): each event the page sends happens no sooner than the gap it carries after the
 * one before it; each event the console makes goes to the page with its gap after the one before it. A data byte's
 * moment is when its stop bit ends. */
static int pendKind = LINK_NONE;             /* the page's next event, waiting for its moment (or for the UART) */
static uint32_t pendVal, pendDue;
static bool pendTimed = false, gapNext = false;
static uint32_t gapUs;                       /* the gap the page's FE 04 gave the next event */
static uint32_t lastInUs, txDoneUs;          /* the page's previous event's moment; when the UART's last byte ends */
static uint32_t lastOutUs;                   /* the moment of the console's last event sent to the page */
static uint32_t frameUs = 87, gapMinUs = 176; /* a frame at the UART's rate and format; a gap worth saying (two frames) */
static uint32_t curRate = 115200, curFmt = 0x0B;

/* SERIAL_STATE to the host: bit 0 DCD (bRxCarrier) = the console's RTS, bit 1 DSR (bTxCarrier) = the console's DTR. */
static void sendState(uint8_t st) {
    if (!tud_mounted() || usbd_edpt_busy(0, EP_NOTIF)) return;
    static uint8_t pkt[10];
    pkt[0] = 0xA1; pkt[1] = 0x20;                 /* bmRequestType (class, interface, to host), SERIAL_STATE */
    pkt[2] = 0; pkt[3] = 0;                       /* wValue */
    pkt[4] = 0; pkt[5] = 0;                       /* wIndex: interface 0 */
    pkt[6] = 2; pkt[7] = 0;                       /* wLength */
    pkt[8] = st; pkt[9] = 0;
    if (usbd_edpt_xfer(0, EP_NOTIF, pkt, sizeof pkt)) lastState = st;   /* the CDC driver leaves this endpoint alone (TinyUSB 0.18 cdc_device.c) */
}

static void pollLines(void) {
    const uint8_t st = (gpio_get(PIN_RTS_IN) ? 0x01 : 0) | (gpio_get(PIN_DTR_IN) ? 0x02 : 0);
    if (st == lastState) return;
    if (!linkMode) { sendState(st); return; }
    /* link mode: in band, after the console's bytes read before it (link.h FE 10 - the same bits as SERIAL_STATE's), with
     * its gap after the event before it */
    if (!tud_mounted() || tud_cdc_write_available() < 7) return;
    const uint32_t now = time_us_32();
    uint8_t b[7]; int n = link_gap(now - lastOutUs, b); n += link_lines(st, b + n);
    tud_cdc_write(b, n); tud_cdc_write_flush();
    lastOutUs = now; lastState = st;
}

/* A console input from the bridge: asserted = released (the console's 1K pull-up), not = driven low (see the top). */
static void driveLine(uint pin, bool on) { gpio_set_dir(pin, on ? GPIO_IN : GPIO_OUT); }

/* The PC's DTR and RTS -> the console's DSR and CTS. In link mode the page sends its lines in band (FE 03); the port
 * closing (both dropped) releases them, as a cable pulled out, and ends link mode. */
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
    if (itf == 1) { port2_line_state(dtr, rts); return; }   /* the second console (port2.c) */
    if (itf == P3_ITF) { port3_line_state(dtr, rts); return; }   /* the PSone (port3.c) */
    if (itf == P4_ITF) { port4_line_state(dtr, rts); return; }   /* the fourth console (port4.c) */
    if (itf == RELAY_ITF) {   /* the relay's own port (relay.c): opened starts it, closed stops it */
        if (dtr && !relay_on()) { if (!relay_start()) { uint8_t r[8] = { 0xA5, 6, 0, 0, 0, 0, 0, 0 }; tud_cdc_n_write(RELAY_ITF, r, 8); tud_cdc_n_write_flush(RELAY_ITF); } }
        else if (!dtr) { if (relay_on()) { relay_stop(); lastState = 0xFF; } relay_reset_pair(); }   /* closed: the next opening is ports 1 + 2 again */
        return;
    }
    if (relay_has(1)) return;   /* the bridge's lines are the relay's while it has port 1 */
    if (cfgMode) { if (!dtr && !rts) cfgMode = false; return; }   /* the settings tool leaves the console's lines be, and closing ends it */
#ifdef PSX_WIFI
    if (!linkMode && wifi_client()) dtr = rts = true;   /* the network's client is talking to the console: a USB host does not stop it */
#endif
    if (linkMode) {
        if (dtr || rts) return;
        linkMode = false; pendKind = LINK_NONE; rxInterrupt(true);
        dtr = rts = true;
    }
    driveLine(PIN_DTR_OUT, dtr);
    driveLine(PIN_RTS_OUT, rts);
    lastState = 0xFF;                             /* a host that just opened the port gets the console's lines */
}

static void setFormat(uint data, uint stop, uart_parity_t par) { uart_set_format(BR_UART, data, stop, par); }

/* The PC's rate and format -> the UART; LINK_BAUD is link mode instead. */
void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *lc) {
    if (itf == 1) { port2_line_coding(lc); return; }
    if (itf == P3_ITF) { port3_line_coding(lc); return; }
    if (itf == P4_ITF) { port4_line_coding(lc); return; }
    if (itf == RELAY_ITF) return;   /* the relay's port has no rate */
    if (relay_has(1)) return;   /* a rate for the bridge waits for the relay to end (the host sets it again) */
    if (lc->bit_rate == 1200) { bootselAt = to_ms_since_boot(get_absolute_time()) + 100; return; }
#ifdef PSX_WIFI
    cfgMode = lc->bit_rate == WIFI_CFG_BAUD;
    if (cfgMode) { linkMode = false; return; }
#endif
    if (lc->bit_rate == LINK_BAUD) {
        if (!linkMode) { rxInterrupt(false); ratePending = false; linkMode = true; helloDue = true; lp.esc = 0; pendKind = LINK_NONE; gapNext = false; lastInUs = lastOutUs = txDoneUs = time_us_32(); }
        return;
    }
    if (linkMode) rxInterrupt(true);
    linkMode = false;
    pendData = lc->data_bits >= 5 && lc->data_bits <= 8 ? lc->data_bits : 8;
    pendStop = lc->stop_bits == 2 ? 2 : 1;   /* 1.5 stop bits: the PL011 has none - 1 */
    pendPar = lc->parity == 1 ? UART_PARITY_ODD : lc->parity == 2 ? UART_PARITY_EVEN : UART_PARITY_NONE;
    bridge_rate(lc->bit_rate);
    rateApply();                                  /* at once when nothing is waiting to go (the common case) */
}

static bool uartSending(void) { return (uart_get_hw(BR_UART)->fr & UART_UARTFR_BUSY_BITS) != 0; }
static void frameTime(void) {
    const uint32_t bits = 1 + 5 + (curFmt & 3) + ((curFmt >> 2) & 1) + ((curFmt & 0x10) ? 2 : 1);
    frameUs = (bits * 1000000u + curRate - 1) / curRate;
    gapMinUs = 2 * frameUs + 2;
}
/* Can the page's pending event happen now: its moment has come, and a change waits for the UART's bytes before it. */
static bool linkReady(void) {
    if (pendTimed && (int32_t)(time_us_32() - pendDue) < 0) return false;
    return pendKind == LINK_DATA ? uart_is_writable(BR_UART) : !uartSending();
}
static void linkDo(void) {
    const uint32_t now = time_us_32(), v = pendVal;
    if (pendKind == LINK_DATA) {
        const uint32_t start = (int32_t)(txDoneUs - now) > 0 ? txDoneUs : now;
        uart_get_hw(BR_UART)->dr = (uint8_t)v;
        txDoneUs = start + frameUs; lastInUs = txDoneUs;
    } else {
        if (pendKind == LINK_RATE) { curRate = v ? v : 1; uart_set_baudrate(BR_UART, curRate); frameTime(); }
        else if (pendKind == LINK_FORMAT) { curFmt = v; setFormat(5 + (v & 3), (v & 0x10) ? 2 : 1, !(v & 4) ? UART_PARITY_NONE : (v & 8) ? UART_PARITY_ODD : UART_PARITY_EVEN); frameTime(); }
        else if (pendKind == LINK_LINES) { driveLine(PIN_RTS_OUT, v & 1); driveLine(PIN_DTR_OUT, (v & 2) != 0); }
        lastInUs = now;
    }
    pendKind = LINK_NONE;
}

int main(void) {
    uart_init(BR_UART, 115200);
    gpio_set_function(PIN_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_RX, GPIO_FUNC_UART);
    gpio_pull_up(PIN_RX);                         /* a console that is off reads as an idle line, not a break */
    uart_set_hw_flow(BR_UART, false, false);
    uart_set_fifo_enabled(BR_UART, true);
    irq_set_exclusive_handler(UART0_IRQ, onUartRx);
    irq_set_enabled(UART0_IRQ, true);
    uarttx_init(&tx0, BR_UART);
    rxInterrupt(true);                            /* plain mode from the start */
    const uint outs[2] = { PIN_RTS_OUT, PIN_DTR_OUT }, ins[2] = { PIN_RTS_IN, PIN_DTR_IN };
    for (int i = 0; i < 2; i++) { gpio_init(outs[i]); gpio_disable_pulls(outs[i]); gpio_put(outs[i], 0); driveLine(outs[i], true); }
    for (int i = 0; i < 2; i++) { gpio_init(ins[i]); gpio_set_dir(ins[i], GPIO_IN); gpio_pull_up(ins[i]); }
#ifdef PIN_LED
    gpio_init(PIN_LED); gpio_set_dir(PIN_LED, GPIO_OUT);
#endif
    servo_init();                                 /* the RESET servo on GP22, limp (servo.c) */
    port2_init();                                 /* the second console's pins, listening (port2.c) */
    port3_init();                                 /* the PSone's pins, listening (port3.c) */
    port4_init();                                 /* the fourth console's pins, listening (port4.c) */
    tusb_init();
#ifdef PSX_WIFI
    wifi_init();                                  /* the kept network, if there is one (wifi.c) */
#endif
    uint32_t ledUntil = 0;
    for (;;) {
        tud_task();
        bool traffic = false;
        /* console -> PC, and -> the network's client (plain mode) */
        /* a host that has the port open (DTR): a mounted port nobody opened fills its 512-byte FIFO and then held the console's
         * last bytes in the UART for ever - a run over WiFi lost its log's last 22 (2026-11-02). Link mode's page opens it. */
        if (relay_on()) {   /* relay.c: the host's bytes are its commands; the consoles' traffic goes as records */
            while (tud_cdc_n_available(RELAY_ITF)) { uint8_t c; if (tud_cdc_n_read(RELAY_ITF, &c, 1) != 1) break; relay_command(c); }
            const bool moved = relay_task();
            if (!relay_has(1)) { traffic = moved; goto bridge; }   /* port 1 is not in the pair (relay.c ANY TWO PORTS): its bridge goes on */
            port2_task();                         /* a port not in the pair keeps its bridge: each task sees relay_has() itself */
            port3_task();
            port4_task();
            servo_task();
#ifdef PSX_WIFI
            wifi_task(moved);
#endif
#ifdef PIN_LED
            gpio_put(PIN_LED, moved);
#endif
            continue;
        }
    bridge:;
        const bool usb = tud_mounted() && (tud_cdc_connected() || linkMode) && !cfgMode;
        if (usb && helloDue && tud_cdc_write_available() >= 3) {
            uint8_t b[3]; tud_cdc_write(b, link_hello(b)); tud_cdc_write_flush();
            helloDue = false; lastState = 0xFF;          /* then the console's lines, in band */
        }
        /* 512 a pass (was 64, ~50 KB/s with the radio's poll in each pass: hwtests/sio1-speed, 2026-11-13); USB moves them
         * in one transfer (tusb_config.h CFG_TUD_CDC_EP_BUFSIZE) */
        uint8_t buf[512]; uint32_t n = 0;
        uint32_t room = usb ? tud_cdc_write_available() : sizeof buf; if (room > sizeof buf) room = sizeof buf;
#ifdef PSX_WIFI
        if (!linkMode) { const uint32_t wr = wifi_room(); if (wr < room) room = wr < 8 ? 0 : wr; }
#endif
        while (n + 8 <= room) {
            uint32_t dr;
            if (linkMode) { if (!uart_is_readable(BR_UART)) break; dr = uart_get_hw(BR_UART)->dr; }
            else { if (rxTail == rxHead) break; dr = rxRing[rxTail % RX_RING]; rxTail++; }
            if (dr & UART_UARTDR_BE_BITS) continue;       /* a break is no byte; FE/PE ones are kept, as the 8251A stores them */
            if (!linkMode) { buf[n++] = (uint8_t)dr; continue; }
            const uint32_t now = time_us_32();
            if (now - lastOutUs > gapMinUs) n += link_gap(now - lastOutUs, buf + n);   /* back to back: no gap said */
            lastOutUs = now;
            const uint8_t err = ((dr & UART_UARTDR_FE_BITS) ? 1 : 0) | ((dr & UART_UARTDR_PE_BITS) ? 2 : 0) | ((dr & UART_UARTDR_OE_BITS) ? 4 : 0);
            n += link_byte((uint8_t)dr, err, buf + n);
        }
        if (n) {
            if (usb) { tud_cdc_write(buf, n); tud_cdc_write_flush(); }   /* with no host the bytes go to the network alone */
#ifdef PSX_WIFI
            if (!linkMode) wifi_from_console(buf, n);
#endif
            traffic = true;
        }
        /* PC -> console */
        if (cfgMode) {
#ifdef PSX_WIFI
            while (tud_cdc_available()) { uint8_t c; if (tud_cdc_read(&c, 1) != 1) break; wifi_cfg_byte(c); }
#endif
        } else if (!linkMode) {
            rateApply();
            /* into the transmit ring (uarttx.h), whose interrupt keeps the UART fed; nothing while a rate change waits */
            while (!ratePending && tud_cdc_available()) {
                uint8_t chunk[256]; uint32_t want = uarttx_room(&tx0); if (want > sizeof chunk) want = sizeof chunk;
                if (!want) break;
                const uint32_t got = tud_cdc_read(chunk, want);
                if (!got) break;
                uarttx_put(&tx0, chunk, got); traffic = true;
            }
        }
#ifdef PSX_WIFI
        /* the network -> console, whatever the USB side is doing (the settings tool's port left open stalled it: 2026-11-02) */
        if (!linkMode) {
            if (wifi_client()) { driveLine(PIN_RTS_OUT, true); driveLine(PIN_DTR_OUT, true); }   /* as a host that asserts both */
            int c;
            while (!ratePending && uarttx_room(&tx0) && (c = wifi_to_console()) >= 0) { const uint8_t b = (uint8_t)c; uarttx_put(&tx0, &b, 1); traffic = true; }
        }
#endif
        if (linkMode) {
            if (pendKind != LINK_NONE && linkReady()) linkDo();
            while (pendKind == LINK_NONE && tud_cdc_available()) {   /* nothing more is read while an event waits */
                uint8_t c; if (tud_cdc_read(&c, 1) != 1) break;
                traffic = true;
                uint32_t v; const int k = link_feed(&lp, c, &v);
                if (k == LINK_NONE) continue;
                if (k == LINK_GAP) { gapNext = true; gapUs = v; continue; }
                if (k == LINK_PING) { uint8_t b[3]; tud_cdc_write(b, link_pong((uint8_t)v, b)); tud_cdc_write_flush(); continue; }   /* at once: the page times USB */
                pendKind = k; pendVal = v;
                pendTimed = gapNext && gapUs < LINK_GAP_MAX; pendDue = lastInUs + gapUs; gapNext = false;
                if (k == LINK_DATA) pendDue -= frameUs;     /* a byte's moment is its stop bit's end: it starts a frame before */
                if (linkReady()) linkDo();
            }
        }
        if (!cfgMode) pollLines();
        if (port2_task()) traffic = true;   /* the second console (port2.c) */
        if (port3_task()) traffic = true;   /* the PSone (port3.c) */
        if (port4_task()) traffic = true;   /* the fourth console (port4.c) */
        servo_task();
#ifdef PSX_WIFI
        /* Not in link mode (2026-11-09): the radio's poll (cyw43_arch_poll, lwIP) runs in this one loop and stalls it for
         * hundreds of microseconds - the page's USB round trip read 1.3 ms with a best of 0.4, and Duke Nukem's handshake on
         * the second 5501 failed with our acknowledgement ~0.8 ms late. A link is a cable: the network waits until it ends. */
        if (!linkMode) wifi_task(traffic);        /* the network, and the radio chip's LED */
#endif
        if (bootselAt && (int32_t)(to_ms_since_boot(get_absolute_time()) - bootselAt) >= 0) reset_usb_boot(0, 0);
#ifdef PIN_LED
        const uint32_t now = to_ms_since_boot(get_absolute_time());
        if (traffic) ledUntil = now + 30;
        gpio_put(PIN_LED, now < ledUntil);
#endif
    }
}
