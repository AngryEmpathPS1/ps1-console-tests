/*
 * pico-serial's RELAY MODE (2026-11-07): the two consoles on the bridge's two ports (main.c's, pins 1-7; port2.c's, 11-17)
 * joined as a link cable joins them, and everything that crosses timestamped to the host - the base of a link sniffer, of
 * each console's crystal measured against the other's, and of a three-way hub.
 *
 * A WIRE, NOT A BYTE COPIER: PIO state machines copy each console's TXD onto the other's RXD every PIO cycle (relay.pio
 * mirror - tens of ns, any baud, any format), and each console's RTS / DTR onto the other's CTS / DSR as the cable's
 * transistors do (mirror_od: driven low or released, never driven high - the far end's own 1K pull-up raises it):
 *   A TXD GP1 -> GP0 is A's RXD, so:  A TXD (GP1) -> B RXD (GP8)     B TXD (GP9) -> A RXD (GP0)
 *   A RTS (GP3) -> B CTS (GP10)       A DTR (GP5) -> B DSR (GP12)    B RTS (GP11) -> A CTS (GP2)    B DTR (GP13) -> A DSR (GP4)
 * AS WIRED (MEASURED 2026-11-07, sio1-transfer both ways, our logs): the SCPH-7501's RTS
 * on port 2 toggles GP13, not GP11 - port 2's two inputs are each other's - and the 5501 still stopped on it, so port 1's GP2 / GP4
 * are each other's too (GP4 is its console's CTS). The two swaps cancel: RTS reaches the far CTS, DTR the far DSR, both ways. Only
 * the names are off: a type-3 record's RTS is bit 1, and port 2 reports its console's RTS as DSR (bridge mode asserts both: no harm).
 * LINE EDGES BY INTERRUPT (2026-11-08): until then the line records were stamped in relay_task's loop, 30-100 us late (the byte a
 * CTS released was stamped before the change that released it in 7 of 8 restarts, our logs: now
 * each of the four inputs interrupts on both edges and is stamped as it arrives, the two UARTs' interrupts and it raised above
 * USB's and the radio's while the relay runs (none preempts another: one ring). An edge both ways inside one interrupt (a pulse
 * shorter than its latency) is two records with one stamp. The loop still compares the levels as a backstop: a change it finds
 * that no edge reported goes with error bit 8 ("seen by the loop": stamped late, as before).
 * The two UARTs only LISTEN (their RX pins stay theirs; their TX pins are the mirrors'), FIFOs off so each byte interrupts
 * as it arrives and is stamped then (time_us_32): at the listening rate the host sets ("B<rate>\n", 115,200 at the start).
 *
 * TO THE HOST (the relay's own USB port, CDC interface 2 "PSX relay": its host opening it starts the relay, closing it stops it;
 * the two bridges' ports and whatever sessions hold them stay open, their traffic paused while it runs): 8-byte records, A5h, type, the microsecond stamp (4 bytes, little
 * endian), a byte, its error bits (1 framing, 2 parity, 4 overrun; on a line record 8: seen by the loop, not its edge) - type 0
 * a byte A sent (A -> B), 1 a byte B sent, 2 A's lines changed (bit 0 RTS, bit 1 DTR, as they reached B; also one of each at
 * the start, the lines as they stand), 3 B's, 4 the relay started (the byte: 1), 5 a record lost (the
 * ring was full; the byte: how many, up to 255 a record - more records for more), 6 the relay refused to start (a port of the pair is not armed; after a J command its byte is the pair asked and its error byte 1 not armed, 2 a bad command), 7 the pair a J command chose (ANY TWO PORTS below). The port closing ends
 * it and gives every pin back to its bridge.
 */
/*
 * ANY TWO PORTS (v7.02, 2026-11-15): the relay joins any two of the board's
 * ports 1-4, chosen by the host's "J" command - J<a><b><ta><tb>[<wa><wb>]\n: a and b the ports (1-4, different), ta / tb each
 * side's kind, S a socketed console or P a PSone's solder pads (the host says it: the port's own armed mode is not trusted -
 * board B's SCPH-1001 arms PADS by its idle levels though it has a socket), wa / wb optional wiring swaps, 0 none, I its two
 * line inputs swapped, O its two line outputs swapped, B both (MEASURED for board A's ports 1 and 2 on 2026-11-07: port 1 O,
 * port 2 I - the two cancel, so ports 1 + 2 copy the same pins either way). The relay restarts on that pair; records go on
 * as before, side 0 the first port named and side 1 the second, after a type 7 record (the byte: a << 4 | b; its error byte:
 * bit 0 side 0 pads, bit 1 side 1 pads, bits 2-3 side 0's swaps, bits 4-5 side 1's). Opening the relay's port starts ports 1
 * + 2, sockets, no swaps - exactly the relay before v7.02. A port not in the pair keeps its bridge running.
 * THE TWO KINDS: every port releases an output to assert it (a socket's 1K pull-up raises it; a PSone's 1K pull-down holds it
 * low - both "ready"), and drives it otherwise - low at a socket, HIGH on pads. A socket's RTS / DTR read high asserted, a
 * pad's low. So a line goes over as: socket -> socket mirror_od (dir = !in, value 0), socket -> pads mirror_od with value 1,
 * pads -> socket mirror_odn (dir = in, value 0), pads -> pads mirror_odn with value 1. Data: TXD onto a socket's RXD push-pull
 * (mirror), onto a PSone's RXD pad (its 1K pull-up) open drain (mirror_od, value 0). KNOWN-OPEN: the PSone's handshake
 * polarity is the circuit's reading (port3.c), not yet a measurement; a relay with it is the measurement.
 */
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "tusb.h"
#include "relay.h"
#include "relay.pio.h"
#include "port2.h"
#include "pioport.h"

/* a port's six pins: TX (-> the console's RXD), RX (<- its TXD), RTS out (-> its CTS), RTS in (<- its RTS), DTR out (-> DSR), DTR in (<- DTR) */
typedef struct { uint8_t tx, rx, rtsOut, rtsIn, dtrOut, dtrIn; } relpins;
static const relpins PINS1 = { 0, 1, 2, 3, 4, 5 }, PINS2 = { 8, 9, 10, 11, 12, 13 };   /* main.c's, port2.c's */

struct mirror { PIO pio; uint sm, off; const pio_program_t *prog; bool used; };
static struct mirror m[6];
static volatile bool active = false;
static uint32_t listenBaud = 115200;
/* the pair: side 0 and side 1 (ports 1-4), each side's kind and wiring swaps, its pins as the swaps leave them */
static uint8_t port[2] = { 1, 2 }; static bool pads[2] = { false, false }; static uint8_t swaps[2] = { 0, 0 };
static relpins pin[2];
static bool announce = false;                       /* a J-chosen pair: its type 7 record at the start */

#define RING 2048                                   /* records */
static volatile uint8_t ring[RING][8];
static volatile uint32_t head = 0, tail = 0, lost = 0;
static volatile uint8_t lines[2] = { 0xFF, 0xFF };
#define EDGES (GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL)
#define RELAY_IRQ_PRIORITY 0x40                     /* above the SDK default (0x80) USB and the radio run at */
static uint32_t edgeMask = 0;                       /* the four line inputs the handler is hooked on (0: none) */
static char cmd[16]; static int cmdN = 0;

static void put(uint8_t type, uint32_t ts, uint8_t b, uint8_t err) {
    if (head - tail >= RING) { lost++; return; }
    volatile uint8_t *r = ring[head % RING];
    r[0] = 0xA5; r[1] = type; r[2] = ts; r[3] = ts >> 8; r[4] = ts >> 16; r[5] = ts >> 24; r[6] = b; r[7] = err;
    head++;
}

bool relay_on(void) { return active; }
bool relay_has(int p) { return active && (p == port[0] || p == port[1]); }
static int sideOf(int p) { return p == port[0] ? 0 : 1; }

/* From the UARTs' interrupts (main.c onUartRx: port 1; port2.c onRx: port 2) while the relay has that port. */
void relay_rx(int p, uint16_t dr) {
    const uint32_t ts = time_us_32();
    if (dr & UART_UARTDR_BE_BITS) return;
    const uint8_t err = ((dr & UART_UARTDR_FE_BITS) ? 1 : 0) | ((dr & UART_UARTDR_PE_BITS) ? 2 : 0) | ((dr & UART_UARTDR_OE_BITS) ? 4 : 0);
    put((uint8_t)sideOf(p), ts, (uint8_t)dr, err);
}
/* From the PIO ports' interrupt (pioport.c onPio) while the relay has the port: its PIO receiver has no error bits. */
void relay_rx_byte(int p, uint8_t b) { put((uint8_t)sideOf(p), time_us_32(), b, 0); }

static uint8_t levelsOf(int s) { return (gpio_get(pin[s].rtsIn) ? 1 : 0) | (gpio_get(pin[s].dtrIn) ? 2 : 0); }

/* A line input moved (IO_IRQ_BANK0, a raw handler shared with the radio's): the new levels, stamped now. */
static void onEdge(void) {
    const uint32_t ts = time_us_32();
    const uint ins[4] = { pin[0].rtsIn, pin[0].dtrIn, pin[1].rtsIn, pin[1].dtrIn };
    uint8_t both[2] = { 0, 0 }; bool any = false;
    for (int i = 0; i < 4; i++) {
        const uint32_t ev = gpio_get_irq_event_mask(ins[i]) & EDGES;
        if (!ev) continue;
        gpio_acknowledge_irq(ins[i], ev);
        any = true;
        if (ev == EDGES) both[i >> 1] |= (uint8_t)(1u << (i & 1));
    }
    if (!any || !active) return;
    for (int s = 0; s < 2; s++) {
        const uint8_t l = levelsOf(s);
        /* a pulse inside the latency: the line went and came back - its flip first, then where it is now */
        if (both[s] && l == lines[s]) put((uint8_t)(2 + s), ts, l ^ both[s], 0);
        if (l != lines[s] || both[s]) { lines[s] = l; put((uint8_t)(2 + s), ts, l, 0); }
    }
}

static void edgesOn(bool on) {
    const uint ins[4] = { pin[0].rtsIn, pin[0].dtrIn, pin[1].rtsIn, pin[1].dtrIn };
    if (on) {
        uint32_t mask = 0; for (int i = 0; i < 4; i++) mask |= 1u << ins[i];
        if (edgeMask && edgeMask != mask) { gpio_remove_raw_irq_handler_masked(edgeMask, onEdge); edgeMask = 0; }
        if (!edgeMask) { gpio_add_raw_irq_handler_masked(mask, onEdge); edgeMask = mask; }
    }
    for (int i = 0; i < 4; i++) { gpio_acknowledge_irq(ins[i], EDGES); gpio_set_irq_enabled(ins[i], EDGES, on); }
    const uint pr = on ? RELAY_IRQ_PRIORITY : PICO_DEFAULT_IRQ_PRIORITY;
    for (int s = 0; s < 2; s++) {
        if (port[s] == 1) irq_set_priority(UART0_IRQ, pr);
        else if (port[s] == 2) irq_set_priority(UART1_IRQ, pr);
    }
    irq_set_priority(IO_IRQ_BANK0, pr);
    if (on) irq_set_enabled(IO_IRQ_BANK0, true);
}

/* hi: an open-drain mirror's driven level (1 for a PSone's pads: driven high is "not asserted" there) */
static bool startMirror(int i, const pio_program_t *prog, bool od, bool hi, uint in, uint out) {
    struct mirror *x = &m[i];
    if (!pio_claim_free_sm_and_add_program(prog, &x->pio, &x->sm, &x->off)) return false;
    x->prog = prog; x->used = true;
    pio_sm_config c = prog == &mirror_od_program ? mirror_od_program_get_default_config(x->off)
                    : prog == &mirror_odn_program ? mirror_odn_program_get_default_config(x->off)
                    : mirror_program_get_default_config(x->off);
    sm_config_set_in_pins(&c, in);
    sm_config_set_out_pins(&c, out, 1);
    pio_sm_set_pins_with_mask(x->pio, x->sm, od ? (hi ? 1u << out : 0) : (gpio_get(in) ? 1u << out : 0), 1u << out);
    pio_sm_set_consecutive_pindirs(x->pio, x->sm, out, 1, !od);
    pio_gpio_init(x->pio, out);
    pio_sm_init(x->pio, x->sm, x->off, &c);
    pio_sm_set_enabled(x->pio, x->sm, true);
    return true;
}

static void stopMirrors(void) {
    for (int i = 0; i < 6; i++) {
        struct mirror *x = &m[i];
        if (!x->used) continue;
        pio_sm_set_enabled(x->pio, x->sm, false);
        pio_remove_program_and_unclaim_sm(x->prog, x->pio, x->sm, x->off);
        x->used = false;
    }
}

static bool portArmed(int p) {
    if (p == 1) return true;                                  /* main.c's port: no listening check */
    if (p == 2) return port2_armed();
    pioport *pp = pioport_get(p);
    return pp && pioport_armed(pp);
}
static relpins pinsOf(int p, uint8_t sw) {
    relpins r = PINS1;
    if (p == 2) r = PINS2;
    else if (p >= 3) { pioport *pp = pioport_get(p); r = (relpins){ pp->pin[0], pp->pin[1], pp->pin[2], pp->pin[3], pp->pin[4], pp->pin[5] }; }
    if (sw & 1) { const uint8_t t = r.rtsIn; r.rtsIn = r.dtrIn; r.dtrIn = t; }       /* I: its two inputs swapped as wired */
    if (sw & 2) { const uint8_t t = r.rtsOut; r.rtsOut = r.dtrOut; r.dtrOut = t; }   /* O: its two outputs */
    return r;
}

static void listenAt(uint32_t baud) {
    listenBaud = baud ? baud : 115200;
    for (int s = 0; s < 2; s++) {
        if (port[s] <= 2) {
            uart_inst_t *u = port[s] == 1 ? uart0 : uart1;
            uart_set_baudrate(u, listenBaud); uart_set_format(u, 8, 1, UART_PARITY_NONE);
        } else pioport_relay_rate(pioport_get(port[s]), listenBaud);
    }
}

/* take or give back a port's pins: the UARTs listen with FIFOs off (each byte interrupts as it lands); a PIO port's
 * transmitter stops and its receiver's bytes come here (pioport.c) */
static void takePort(int s, bool take) {
    if (port[s] <= 2) {
        uart_inst_t *u = port[s] == 1 ? uart0 : uart1;
        uart_set_fifo_enabled(u, !take);
        if (!take) uart_set_baudrate(u, 115200);
    } else if (take) pioport_relay_take(pioport_get(port[s]), RELAY_IRQ_PRIORITY);
}

static bool startPair(void) {
    for (int s = 0; s < 2; s++) { pin[s] = pinsOf(port[s], swaps[s]); takePort(s, true); }
    listenAt(115200);
    bool ok = true;
    for (int s = 0; s < 2 && ok; s++) {
        const int t = 1 - s;   /* side s's lines onto side t */
        ok = startMirror(s, pads[t] ? &mirror_od_program : &mirror_program, pads[t], false, pin[s].rx, pin[t].tx)   /* TXD -> the far RXD */
          && startMirror(2 + 2 * s, pads[s] ? &mirror_odn_program : &mirror_od_program, true, pads[t], pin[s].rtsIn, pin[t].rtsOut)   /* RTS -> far CTS */
          && startMirror(3 + 2 * s, pads[s] ? &mirror_odn_program : &mirror_od_program, true, pads[t], pin[s].dtrIn, pin[t].dtrOut);  /* DTR -> far DSR */
    }
    return ok;
}

static void givePins(void) {
    /* every pin back to its bridge: the TX pins to the UARTs, the UART ports' line outputs released (the bridges set them again
     * when a host opens their ports; port2.c's lines from what its host last asked); a PIO port puts back its own */
    for (int s = 0; s < 2; s++) {
        if (port[s] <= 2) {
            gpio_set_function(pin[s].tx, GPIO_FUNC_UART);
            const uint outs[2] = { pin[s].rtsOut, pin[s].dtrOut };
            for (int i = 0; i < 2; i++) { gpio_set_function(outs[i], GPIO_FUNC_SIO); gpio_put(outs[i], 0); gpio_set_dir(outs[i], GPIO_IN); }
            if (port[s] == 2) port2_lines_again();
        } else pioport_relay_give(pioport_get(port[s]));
        takePort(s, false);
    }
}

bool relay_start(void) {
    if (active) return true;
    if (!portArmed(port[0]) || !portArmed(port[1])) return false;
    head = tail = lost = 0; lines[0] = lines[1] = 0xFF; cmdN = 0;
    if (!startPair()) { stopMirrors(); givePins(); return false; }
    lines[0] = levelsOf(0); lines[1] = levelsOf(1);
    active = true;
    put(4, time_us_32(), 1, 0);
    if (announce) put(7, time_us_32(), (uint8_t)(port[0] << 4 | port[1]), (uint8_t)((pads[0] ? 1 : 0) | (pads[1] ? 2 : 0) | (swaps[0] << 2) | (swaps[1] << 4)));
    put(2, time_us_32(), lines[0], 0); put(3, time_us_32(), lines[1], 0);   /* where the lines start */
    edgesOn(true);
    return true;
}

void relay_stop(void) {
    if (!active) return;
    edgesOn(false);
    stopMirrors();
    givePins();
    active = false;
}

/* the relay's port closed: the next opening starts ports 1 + 2 again, as before v7.02 */
void relay_reset_pair(void) { port[0] = 1; port[1] = 2; pads[0] = pads[1] = false; swaps[0] = swaps[1] = 0; announce = false; }

static uint8_t swapOf(char c) { return c == 'I' ? 1 : c == 'O' ? 2 : c == 'B' ? 3 : 0; }

/* "J<a><b><ta><tb>[<wa><wb>]": the pair (the header). Refused (a type 6 record, the relay stopped): a bad command, or a port
 * not armed - then the host closes and reopens the port or sends another J. */
static void joinCommand(void) {
    if (cmdN < 5) return;
    const int a = cmd[1] - '0', b = cmd[2] - '0';
    const char ta = cmd[3], tb = cmd[4];
    const bool ok = a >= 1 && a <= 4 && b >= 1 && b <= 4 && a != b && (ta == 'S' || ta == 'P') && (tb == 'S' || tb == 'P');
    relay_stop();
    if (ok) {
        port[0] = (uint8_t)a; port[1] = (uint8_t)b; pads[0] = ta == 'P'; pads[1] = tb == 'P';
        swaps[0] = cmdN >= 7 ? swapOf(cmd[5]) : 0; swaps[1] = cmdN >= 7 ? swapOf(cmd[6]) : 0;
        announce = true;
    }
    if (!ok || !relay_start()) {
        uint8_t r[8] = { 0xA5, 6, 0, 0, 0, 0, (uint8_t)(a << 4 | b), ok ? 1 : 2 };   /* the byte: the pair asked; 1 not armed, 2 a bad command */
        tud_cdc_n_write(RELAY_ITF, r, 8); tud_cdc_n_write_flush(RELAY_ITF);
    }
}

void relay_command(uint8_t c) {
    if (c == '\n' || c == '\r') {
        cmd[cmdN] = 0;
        if (cmdN > 1 && cmd[0] == 'B') { uint32_t v = 0; for (int i = 1; i < cmdN; i++) if (cmd[i] >= '0' && cmd[i] <= '9') v = v * 10 + (uint32_t)(cmd[i] - '0'); listenAt(v); }
        else if (cmd[0] == 'J') joinCommand();
        cmdN = 0; return;
    }
    if (cmdN < (int)sizeof cmd - 1) cmd[cmdN++] = (char)c;
}

bool relay_task(void) {
    if (!active) return false;
    bool moved = false;
    /* the backstop: a line change no edge reported (error bit 8: stamped by the loop, late); and the records lost. The
     * interrupts that also put() are held off meanwhile: one ring, one writer at a time. */
    {
        const uint32_t save = save_and_disable_interrupts();
        bool pending = false;                       /* an edge waiting for its interrupt is the interrupt's to stamp */
        const uint ins[4] = { pin[0].rtsIn, pin[0].dtrIn, pin[1].rtsIn, pin[1].dtrIn };
        for (int i = 0; i < 4; i++) if (gpio_get_irq_event_mask(ins[i]) & EDGES) pending = true;
        const uint32_t ts = time_us_32();
        for (int s = 0; s < 2; s++) { const uint8_t l = levelsOf(s); if (!pending && l != lines[s]) { lines[s] = l; put((uint8_t)(2 + s), ts, l, 8); } }
        /* the records lost, as many type-5 records as the count needs (255 each) - and only once there is room for one: until
         * 2026-11-08 the count was zeroed before a put that the full ring then refused, so it restarted at 1 and every loss
         * report said 1 (the 2026-11-07 captures: 12-26 reports of 1, ~2,700 bytes missing) */
        while (lost && head - tail < RING) { const uint32_t n = lost > 255 ? 255 : lost; lost -= n; put(5, ts, (uint8_t)n, 0); }
        restore_interrupts(save);
    }
    if (!tud_mounted() || !tud_cdc_n_connected(RELAY_ITF)) return false;
    /* THE DRAIN (2026-11-08): one 64-byte packet goes out per completed transfer, and a completion is handled in tud_task - so
     * with one tud_task a main-loop pass, the relay sent ~64 bytes a pass, below a back-to-back transfer's 94 KB/s (a record
     * every 85 us): the ring filled and ~19% of the bytes were lost in holes of 6-7 (MEASURED: our logs
     * -2026-11-08-link-transfer2-edge*, gaps of 7-8 byte times about every 3.5 ms). Now the drain turns tud_task itself while
     * records wait, up to 1 ms a call: a packet's round trip is tens of microseconds. */
    const uint32_t t0 = time_us_32();
    for (;;) {
        bool wrote = false;
        while (tail != head && tud_cdc_n_write_available(RELAY_ITF) >= 8) {
            uint8_t r[8]; volatile uint8_t *s = ring[tail % RING];
            for (int i = 0; i < 8; i++) r[i] = s[i];
            tail++;
            tud_cdc_n_write(RELAY_ITF, r, 8); wrote = true;
        }
        if (wrote) { tud_cdc_n_write_flush(RELAY_ITF); moved = true; }
        if (tail == head || time_us_32() - t0 >= 1000) break;
        tud_task();                                 /* the packet's completion starts the next one */
        if (!active || !tud_mounted() || !tud_cdc_n_connected(RELAY_ITF)) break;   /* the host closed the port meanwhile */
    }
    return moved;
}
