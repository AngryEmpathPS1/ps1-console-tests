/*
 * pico-serial's SECOND PORT (2026-11-07): a second console's serial port on the same Pico - UART1, its own USB serial port (CDC
 * interface 1), the plain bridge only (no link mode, no network: those stay the first port's).
 * Two consoles running tests at once.
 *
 * WIRING (pins 11-17, the first port's layout ten pins down; a link cable crosses every pair, so this half's colours are the
 * first half's swapped - black / orange, brown / green, red / yellow - the rig's pages):
 *   pin 11 GP8   TX   -> console RXD           pin 12 GP9   RX   <- console TXD
 *   pin 13 GND        -- console GND           pin 14 GP10  RTS  -> console CTS
 *   pin 15 GP11  (in) <- console RTS (DCD)     pin 16 GP12  DTR  -> console DSR
 *   pin 17 GP13  (in) <- console DTR (DSR)
 *
 * IT LISTENS FIRST. The one wiring mistake that can hurt is the Pico's TX on the console's TXD - two push-pull outputs against
 * each other. So at power-on every one of the six pins is an input with a weak pull-down, and the port is ARMED (UART and line
 * drivers on) only when they read what a console on this wiring gives: its CTS and DSR inputs high through their own 1K
 * pull-ups (GP10, GP12), its open-collector RTS and DTR low against our pull-downs (GP11, GP13), and its TXD idling high
 * (GP9) - steady for 200 ms. (THIS DOES NOT CATCH TX AND RX SWAPPED: the console's RXD has a 1K pull-up, psx-spx "PSX Serial Port Connection", so GP9 reads 1 there too,
 * GP8 is not looked at, and the port arms against the console's TXD. Check those two wires with a meter.) A console that is off reads all low and the port waits; the uncrossed pattern (GP10/12 low,
 * GP11/13 high) means the pairs are swapped and it never arms. Once armed it stays armed until power-off.
 * STATUS: the port opened at 1,202 baud gets a line every half second - "P2 LISTENING/ARMED GP8..13=b b b b b b" - and
 * nothing else; at any other rate it is the bridge (while listening, the host's bytes are dropped).
 * ARMED ON THE PC'S WORD (2026-11-14, v7.01): the SCPH-7501 leaves its CTS / DSR inputs LOW at rest (read on ports 2-4 with
 * Unirom up; the 5501, 7502 and 1001 read them high), so the check above never armed for it. (A 9001 was the next to try: none
 * of its lines reached the Pico yet - not a reading.)
 * Opening the port at 1,212 baud (the status rate + 10) arms it now, if the pins read what a socket on the right cable end
 * gives without those two: TX 0 (a console's TxD idling high is NOT on our TX), RX 1 (it is on our RX), RTS-in and DTR-in 0.
 * Anything else - the console's TxD on our TX above all - is refused and the port keeps listening. tools/pstatus.js --arm sends
 * it, after reading the same levels for its whole window with the console at Unirom.
 */
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "tusb.h"
#include "device/usbd_pvt.h"
#include "port2.h"
#include "relay.h"
#include "uarttx.h"

#define P2_UART     uart1
#define P2_TX       8
#define P2_RX       9
#define P2_RTS_OUT  10   /* -> console CTS */
#define P2_RTS_IN   11   /* <- console RTS, reported as DCD */
#define P2_DTR_OUT  12   /* -> console DSR */
#define P2_DTR_IN   13   /* <- console DTR, reported as DSR */
#define P2_ITF      1    /* the CDC interface index (TinyUSB) */
#define P2_EP_NOTIF 0x83 /* usb_descriptors.c */
#define P2_COMM_ITF 2    /* its communication interface's number, for SERIAL_STATE's wIndex */
#define P2_STATUS_BAUD 1202
#define P2_ARM_BAUD    1212   /* the PC's word: arm now if the pins allow it (above) */

static bool armed = false, statusMode = false;
static uint32_t okSince = 0, lastStatus = 0;
static uint8_t lastState = 0xFF;
static bool hostDtr = true, hostRts = true;          /* the line state the host last asked for, applied once armed */

#define P2_RING 8192   /* 8 KB, as main.c's (2026-11-13) */
static volatile uint16_t ring[P2_RING];
static volatile uint32_t head = 0, tail = 0;
static uarttx tx1;     /* the PC's bytes for the console (uarttx.h) */
static void onRx(void) {
    if (relay_has(2)) uarttx_drop(&tx1); else uarttx_irq(&tx1);   /* the relay has the pins (relay.c) */
    while (uart_is_readable(P2_UART)) {
        const uint16_t dr = (uint16_t)uart_get_hw(P2_UART)->dr;
        if (relay_has(2)) { relay_rx(2, dr); continue; }   /* relay.c listens */
        if (head - tail < P2_RING) { ring[head % P2_RING] = dr; head++; }
    }
}

static void driveLine(uint pin, bool on) { gpio_set_dir(pin, on ? GPIO_IN : GPIO_OUT); }   /* asserted = released, as the first port */

static uint8_t levels(void) {
    uint8_t b = 0;
    for (int i = 0; i < 6; i++) if (gpio_get(P2_TX + i)) b |= 1u << i;
    return b;   /* bit 0 GP8 .. bit 5 GP13 */
}
/* What a powered console on this wiring reads with every pin pulled down: GP9 1 (TXD idle), GP10 1, GP11 0, GP12 1, GP13 0.
 * GP8 (the console's RXD) is left out: it may float. */
static bool looksRight(uint8_t b) { return (b & 0x3E) == 0x16; }   /* GP9 bit1, GP10 bit2, GP12 bit4 set; GP11 bit3, GP13 bit5 clear */
/* The PC's word (P2_ARM_BAUD): GP8 clear, GP9 set, GP11 and GP13 clear; the CTS / DSR pull-ups (GP10, GP12) left out. */
static bool safeToForce(uint8_t b) { return (b & 0x2B) == 0x02; }

void port2_init(void) {
    for (uint p = P2_TX; p <= P2_DTR_IN; p++) { gpio_init(p); gpio_set_dir(p, GPIO_IN); gpio_pull_down(p); }
}

static void arm(void) {
    uart_init(P2_UART, 115200);
    gpio_set_function(P2_TX, GPIO_FUNC_UART);
    gpio_set_function(P2_RX, GPIO_FUNC_UART);
    gpio_pull_up(P2_RX);
    uart_set_hw_flow(P2_UART, false, false);
    uart_set_fifo_enabled(P2_UART, true);
    irq_set_exclusive_handler(UART1_IRQ, onRx);
    irq_set_enabled(UART1_IRQ, true);
    uart_set_irq_enables(P2_UART, true, false);
    uarttx_init(&tx1, P2_UART);
    const uint outs[2] = { P2_RTS_OUT, P2_DTR_OUT }, ins[2] = { P2_RTS_IN, P2_DTR_IN };
    for (int i = 0; i < 2; i++) { gpio_disable_pulls(outs[i]); gpio_put(outs[i], 0); }
    for (int i = 0; i < 2; i++) gpio_pull_up(ins[i]);
    driveLine(P2_RTS_OUT, hostRts); driveLine(P2_DTR_OUT, hostDtr);
    armed = true; lastState = 0xFF;
}

static void sendState(uint8_t st) {
    if (!tud_mounted() || usbd_edpt_busy(0, P2_EP_NOTIF)) return;
    static uint8_t pkt[10];
    pkt[0] = 0xA1; pkt[1] = 0x20; pkt[2] = 0; pkt[3] = 0;
    pkt[4] = P2_COMM_ITF; pkt[5] = 0; pkt[6] = 2; pkt[7] = 0;
    pkt[8] = st; pkt[9] = 0;
    if (usbd_edpt_xfer(0, P2_EP_NOTIF, pkt, sizeof pkt)) lastState = st;
}

void port2_line_state(bool dtr, bool rts) {
    hostDtr = dtr; hostRts = rts;
    if (!armed || relay_has(2)) return;   /* the relay has the pins: port2_lines_again() applies these after it */
    driveLine(P2_DTR_OUT, dtr); driveLine(P2_RTS_OUT, rts);
    lastState = 0xFF;
}

/* A rate or format waits until the UART has sent what the PC sent before asking (uarttx.h, main.c the same). */
static bool ratePending = false;
static uint32_t pendRate; static uint pendData = 8, pendStop = 1; static uart_parity_t pendPar = UART_PARITY_NONE;
static void rateApply(void) {
    if (!ratePending || !armed || !uarttx_idle(&tx1)) return;
    uart_set_baudrate(P2_UART, pendRate);
    uart_set_format(P2_UART, pendData, pendStop, pendPar);
    ratePending = false;
}
void port2_line_coding(cdc_line_coding_t const *lc) {
    if (lc->bit_rate == P2_ARM_BAUD) {   /* not a rate: the PC's word to arm (the header); the UART stays where it was */
        statusMode = false;
        if (!armed && !relay_has(2) && safeToForce(levels())) arm();
        return;
    }
    statusMode = lc->bit_rate == P2_STATUS_BAUD;
    if (statusMode || !armed) return;
    pendRate = lc->bit_rate;
    pendData = lc->data_bits >= 5 && lc->data_bits <= 8 ? lc->data_bits : 8;
    pendStop = lc->stop_bits == 2 ? 2 : 1;
    pendPar = lc->parity == 1 ? UART_PARITY_ODD : lc->parity == 2 ? UART_PARITY_EVEN : UART_PARITY_NONE;
    ratePending = true;
    rateApply();
}

bool port2_armed(void) { return armed; }
void port2_lines_again(void) { if (armed) { driveLine(P2_RTS_OUT, hostRts); driveLine(P2_DTR_OUT, hostDtr); lastState = 0xFF; } }

/* Returns true when bytes moved (the LED). */
bool port2_task(void) {
    if (relay_has(2)) return false;   /* the relay has the pins (relay.c) */
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (!armed) {
        const uint8_t b = levels();
        if (!looksRight(b)) okSince = 0;
        else if (!okSince) okSince = now ? now : 1;
        else if (now - okSince >= 200) arm();
    }
    const bool open = tud_mounted() && tud_cdc_n_connected(P2_ITF);
    if (statusMode) {
        if (open && now - lastStatus >= 500 && tud_cdc_n_write_available(P2_ITF) >= 48) {
            lastStatus = now;
            const uint8_t b = armed ? 0xFF : levels();
            char line[48]; int n = 0;
            const char *s = armed ? "P2 ARMED" : "P2 LISTENING GP8..13=";
            while (*s) line[n++] = *s++;
            if (!armed) for (int i = 0; i < 6; i++) { line[n++] = (b >> i) & 1 ? '1' : '0'; line[n++] = i < 5 ? ' ' : '\r'; }
            else line[n++] = '\r';
            line[n++] = '\n';
            tud_cdc_n_write(P2_ITF, line, n); tud_cdc_n_write_flush(P2_ITF);
        }
        while (tud_cdc_n_available(P2_ITF)) { uint8_t c; if (tud_cdc_n_read(P2_ITF, &c, 1) != 1) break; }
        return false;
    }
    if (!armed) {   /* listening: nothing reaches the pins */
        while (tud_cdc_n_available(P2_ITF)) { uint8_t c; if (tud_cdc_n_read(P2_ITF, &c, 1) != 1) break; }
        return false;
    }
    bool traffic = false;
    /* console -> PC (to a host that has the port open; otherwise the ring keeps up to 4 KB, then the newest go) */
    if (open) {
        uint8_t buf[512]; uint32_t n = 0;   /* 512 a pass, as main.c's (2026-11-13) */
        uint32_t room = tud_cdc_n_write_available(P2_ITF); if (room > sizeof buf) room = sizeof buf;
        while (n < room && tail != head) {
            const uint16_t dr = ring[tail % P2_RING]; tail++;
            if (dr & UART_UARTDR_BE_BITS) continue;
            buf[n++] = (uint8_t)dr;
        }
        if (n) { tud_cdc_n_write(P2_ITF, buf, n); tud_cdc_n_write_flush(P2_ITF); traffic = true; }
    }
    /* PC -> console, into the transmit ring (uarttx.h); nothing while a rate change waits */
    rateApply();
    while (!ratePending && tud_cdc_n_available(P2_ITF)) {
        uint8_t chunk[256]; uint32_t want = uarttx_room(&tx1); if (want > sizeof chunk) want = sizeof chunk;
        if (!want) break;
        const uint32_t got = tud_cdc_n_read(P2_ITF, chunk, want);
        if (!got) break;
        uarttx_put(&tx1, chunk, got); traffic = true;
    }
    /* the console's RTS and DTR -> DCD and DSR */
    const uint8_t st = (gpio_get(P2_RTS_IN) ? 0x01 : 0) | (gpio_get(P2_DTR_IN) ? 0x02 : 0);
    if (st != lastState) sendState(st);
    return traffic;
}
