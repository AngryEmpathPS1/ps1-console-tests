/*
 * pico-serial's PIO SERIAL PORTS (2026-11-13): a console's serial port as a UART in PIO (pioport.pio) on any six pins, its own
 * USB serial port - the plain bridge only. Port 3 (port3.c, pins 21-27, the PSone since 2026-11-07) and port 4 (port4.c, the
 * fourth console, 2026-11-13: up to seven consoles on two bridge Picos) are each one of these. This is port3.c's
 * code (2026-11-07) made per-port, with a second mode for a socketed console.
 *
 * IT LISTENS FIRST, and the pins say which kind of console is on them. At power-on every pin is an input with a weak pull-down;
 * the port ARMS when, steady for 200 ms, they read one of two patterns:
 *
 *   PADS (a PSone's solder pads, port3.c's only mode before 2026-11-13): TX pin high (the RxD pad's 1K pull-up to 3.5 V), RX
 *     high (TxD idling once Unirom has its SIO up), RTS-out and DTR-out low (the CTS / DSR pads' 1K pull-downs); the two inputs
 *     either level. Then: TX OPEN DRAIN (pio_od_tx), and the handshake ACTIVE LOW - an output asserted = released (the pad's
 *     pull-down), not asserted = driven HIGH; an input read low = asserted. psx-spx "PSone Serial Port"; port3.c has the
 *     KNOWN-OPEN on that polarity (the circuit's reading, not yet a PSone measurement).
 *
 *   SOCKET (a console's serial socket through a cut link cable - port2.c's wiring check, the same levels): RX high (TXD idle),
 *     RTS-out and DTR-out HIGH (the socket's CTS / DSR 1K pull-ups through its inverting transistors), RTS-in and DTR-in low
 *     (the console's open-collector RTS / DTR against our pull-downs); the TX pin left out (the socket's RXD may float). Then:
 *     TX PUSH-PULL (pio_pp_tx), and the handshake as ports 1 and 2 drive it - asserted = released, not asserted = driven LOW;
 *     an input read high = asserted (port2.c reports them so).
 *
 * The two patterns differ in the RTS-out / DTR-out levels (low on pads, high at a socket), so one firmware serves a PSone or a
 * socketed console on either PIO port, on either bridge Pico - no per-board pin map. A wrong guess cannot hurt either console:
 * pads read as a socket would drive 3.3 V onto a pad pulled to 3.5 V and low into a 1K pull-down; a socket read as pads would
 * only release its RXD. Anything else (off: all low; a link cable half's pairs swapped: the RTS / DTR levels the wrong way
 * round) never arms. Once armed, a port stays armed in its mode until power-off.
 *
 * 8N1 at the host's rate (any; parity and other formats are not in the PIO programs - Unirom, the runner and the link games use
 * 8N1). STATUS: the port opened at its status rate (port 3: 1,203 baud, port 4: 1,204) gets "P3 LISTENING GP16..21=b b b b b b"
 * (or "ARMED PADS" / "ARMED SOCKET") every half second - tools/pstatus.js reads it.
 * ARMED ON THE PC'S WORD (2026-11-14, v7.01; port2.c has the why: the 7501 leaves CTS / DSR low): the port opened at its
 * status rate + 10 (port 3: 1,213, port 4: 1,214) arms SOCKET now if TX reads 0, RX 1, RTS-in and DTR-in 0 - else it is refused
 * and the port keeps listening. A PSone's pads read TX 1 (the RxD pad's pull-up), so they are refused too. tools/pstatus.js --arm.
 * THE WIRE FINDER'S PROBE MODE (v7.04, 2026-11-16, for tools/wiremap.js: maps an unknown cable half with no console
 * program but Unirom). Only on the PC's words, so nothing above changes: status rate + 30 drops the port to PROBE (disarmed, every
 * pin an input with a pull-down) and the port's data channel takes one-line commands -
 *   R            every pin read under the Pico's pull-up and pull-down: "R U=bbbbbb D=bbbbbb" (pin order TX RX RTS-out RTS-in
 *                DTR-out DTR-in, the port's wiring - which wire is really on each is what the PC is finding out)
 *   Y            each pin that reads high under the pull-down, pulled LOW for 5 us at 2 mA open-drain and read: "Y H=bbbbbb F=bbbbbb"
 *                (H held high; F still high while pulled low = fights: a push-pull output - the console's TXD; a 1K pull yields)
 *   A t r hhhhhh llllll   bridge on it: pin t the TX (push-pull, 2 mA, idle high), pin r the RX (pull-up), the pins marked in
 *                h driven high and in l driven low (2 mA), the rest inputs with pull-ups, watched: "OK" then the bytes both ways
 *                as an armed port's (the PC sends Unirom's hello and listens)
 * status rate + 40 writes "WATCH e0 e1 e2 e3 e4 e5 L=bbbbbb" into the data channel - each pin's edges since the last WATCH, sampled
 * every pass of the loop - so the PC sees which wire a console routine toggles; + 30 again re-enters PROBE (disarming an A); + 50
 * leaves it, back to LISTENING as at power-on (it arms itself as before). 2 mA and microseconds: an unknown wire may be the
 * console's push-pull TXD, so nothing drives a pin the Y pass found fighting (the PC keeps them out of h, l and t).
 * THE SIO1 STIMULUS, STIM MODE (v7.05, 2026-11-24: the console's results come back over the DB-25, so its SIO1 can be the thing under test). Only on a
 * port whose six pins are consecutive (port 3: GP16-21), only on the PC's words: status rate + 60 (port 3: 1,263) disarms the port
 * and enters it, + 70 leaves it (back to LISTENING, which re-arms itself). TX, RTS-out (the console's CTS) and DTR-out (its DSR)
 * are then pushed-pull by the stim_out PIO program (pioport.pio), idle HIGH (at a socket: TX idle, CTS and DSR asserted - as the
 * bridge drives them); RX, RTS-in and DTR-in are inputs with pull-ups. The data channel takes one-line commands:
 *   C            clear the waveform -> "OK 0"
 *   W n          then 4n bytes: n segments (little-endian words, pioport.pio stim_out's format) appended -> "OK <segments>"
 *   G t          send the waveform, every pin sampled (stim_cap, 53.3 ns) from just before it until t us after it -> "GO <segments>",
 *                then "DONE edges=<n> samples=<n> ovr=<0|1> full=<0|1>" (ovr: the sampler stalled - core 1 fell behind, the
 *                times after it are wrong; full: more edges than the buffer)
 *   E            the edges -> "EDGES <n>" then 4n bytes: each word (delta << 6) | levels, delta the samples since the edge
 *                before (the first: since sampling began), levels bit 0 TX .. bit 5 DTR-in as the pins read; a delta of
 *                3FFFFFFh is a long gap's filler (levels unchanged)
 *   L            the pins now -> "L=bbbbbb"     ?  -> "STIM P3 v7.05 segs=<n> max=16384 edges=32768 sample=8"     X  abort a run
 * Core 1 (idle before this) turns the samples into edges. The six pins include our own outputs, so a run times its own waveform
 * against the console's answer on one clock. Which handshake wires reach the console is the console's to say (board B's RTS input
 * reads low as wired - its pull-ups owed): the fuzzer's program reads SIO_STAT's CTS / DSR bits.
 * PIO BUDGET (RP2350: 3 PIOs x 4 state machines, 32 instructions each): a port takes 2 machines and 13 instructions; the relay
 * 6 machines and 9 (relay.c); the radio on a Pico 2 W 1 (cyw43's SPI). All of it at once: 11 of 12. On an RP2040 (2 x 4) the
 * relay does not start while both PIO ports are armed (relay_start fails and says so); the bridges are Pico 2 Ws.
 */
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "tusb.h"
#include "device/usbd_pvt.h"
#include "pico/multicore.h"
#include "hardware/dma.h"
#include "pioport.h"
#include "pioport.pio.h"
#include "relay.h"

enum { TX = 0, RX, RTS_OUT, RTS_IN, DTR_OUT, DTR_IN };

/* every armed port, for the shared PIO interrupt handler */
static pioport *ports[4]; static int nPorts = 0; static uint32_t irqsHooked = 0;
static pioport *byNum[5];   /* every port by its number, armed or not (the relay asks: relay.c) */
static void onPio(void) {
    for (int i = 0; i < nPorts; i++) {
        pioport *p = ports[i];
        if (!p->pioOk) continue;
        while (!pio_sm_is_rx_fifo_empty(p->pioRx, p->smRx)) {
            const uint8_t b = (uint8_t)(pio_sm_get(p->pioRx, p->smRx) >> 24);
            if (p->relayed) { relay_rx_byte(p->num, b); continue; }   /* the relay has the port: its bytes go there, stamped (relay.c) */
            if (p->head - p->tail < PIOPORT_RING) { p->ring[p->head % PIOPORT_RING] = b; p->head++; }
        }
    }
}

static void driveLine(pioport *p, uint pin, bool on) {
    /* asserted: released on pads; at a socket DRIVEN HIGH (v7.03) - the SCPH-1000 and 7501 have no pull-up on their CTS / DSR
     * inputs, so a released line rests low and SIO1 never sends (it sends only when CTS is on; main.c's note). 3.3 V into a
     * socket that does have its 1K pull-up to 3.5 V is harmless. */
    if (on) { if (p->mode == PIOPORT_SOCKET) { gpio_put(pin, 1); gpio_set_dir(pin, GPIO_OUT); } else gpio_set_dir(pin, GPIO_IN); return; }
    gpio_put(pin, p->mode == PIOPORT_PADS ? 1 : 0);   /* not asserted: driven high on pads (active low), low at a socket */
    gpio_set_dir(pin, GPIO_OUT);
}

static uint8_t levels(pioport *p) {
    uint8_t b = 0;
    for (int i = 0; i < 6; i++) if (gpio_get(p->pin[i])) b |= 1u << i;
    return b;   /* bit 0 TX .. bit 5 DTR in */
}
/* PADS: TX 1, RX 1, RTS-out 0, DTR-out 0 (inputs either). SOCKET: RX 1, RTS-out 1, RTS-in 0, DTR-out 1, DTR-in 0 (TX either). */
static uint8_t pattern(uint8_t b) {
    if ((b & 0x17) == 0x03) return PIOPORT_PADS;
    if ((b & 0x3E) == 0x16) return PIOPORT_SOCKET;
    return PIOPORT_LISTENING;
}

static void setRate(pioport *p, uint32_t r) {
    p->baud = r ? r : 115200;
    if (!p->pioOk) return;
    const float div = (float)clock_get_hz(clk_sys) / (8.0f * (float)p->baud);
    pio_sm_set_clkdiv(p->pioTx, p->smTx, div); pio_sm_set_clkdiv(p->pioRx, p->smRx, div);
}

void pioport_init(pioport *p) {
    p->mode = PIOPORT_LISTENING; p->statusMode = p->armFailed = p->pioOk = false;
    p->okSince = p->lastStatus = 0; p->baud = 115200; p->lastState = 0xFF; p->lastLevels = 0xFF;
    p->hostDtr = p->hostRts = true; p->head = p->tail = 0; p->relayed = false; p->relayBaud = 115200;
    p->probing = p->probeArmed = false; p->cmdLen = 0; p->probeLast = 0; p->listenAt = 0; for (int i = 0; i < 6; i++) p->edges[i] = 0;
    p->stim = false; p->stimOwed = p->stimPart = p->stimPartN = 0; p->stimRun = 0; p->stimTailUs = p->stimEndAt = 0;
    if (p->num < 5) byNum[p->num] = p;
    for (int i = 0; i < 6; i++) { const uint g = p->pin[i]; gpio_init(g); gpio_set_dir(g, GPIO_IN); gpio_pull_down(g); }
}

static void arm(pioport *p, uint8_t mode) {
    const uint tx = p->pin[TX], rx = p->pin[RX];
    p->txProg = mode == PIOPORT_PADS ? &pio_od_tx_program : &pio_pp_tx_program;
    if (!pio_claim_free_sm_and_add_program(p->txProg, &p->pioTx, &p->smTx, &p->offTx)) { p->armFailed = true; return; }
    if (!pio_claim_free_sm_and_add_program(&pio_rx_program, &p->pioRx, &p->smRx, &p->offRx)) {
        pio_remove_program_and_unclaim_sm(p->txProg, p->pioTx, p->smTx, p->offTx);
        p->armFailed = true; return;
    }
    p->mode = mode;
    gpio_disable_pulls(tx);
    pio_sm_config ct;
    if (mode == PIOPORT_PADS) {
        /* open drain: the pin's value 0, its direction the data (released at the start) */
        pio_sm_set_pins_with_mask(p->pioTx, p->smTx, 0, 1u << tx);
        pio_sm_set_pindirs_with_mask(p->pioTx, p->smTx, 0, 1u << tx);
        ct = pio_od_tx_program_get_default_config(p->offTx);
    } else {
        /* push-pull: idle high, driven */
        pio_sm_set_pins_with_mask(p->pioTx, p->smTx, 1u << tx, 1u << tx);
        pio_sm_set_pindirs_with_mask(p->pioTx, p->smTx, 1u << tx, 1u << tx);
        ct = pio_pp_tx_program_get_default_config(p->offTx);
    }
    pio_gpio_init(p->pioTx, tx);
    sm_config_set_out_shift(&ct, true, false, 32);
    sm_config_set_out_pins(&ct, tx, 1);
    sm_config_set_sideset_pins(&ct, tx);
    sm_config_set_fifo_join(&ct, PIO_FIFO_JOIN_TX);
    pio_sm_init(p->pioTx, p->smTx, p->offTx, &ct);
    /* RX: the console's push-pull TxD; a pull-up so an unpowered line reads idle */
    gpio_disable_pulls(rx); gpio_pull_up(rx);
    pio_sm_set_consecutive_pindirs(p->pioRx, p->smRx, rx, 1, false);
    pio_gpio_init(p->pioRx, rx);
    pio_sm_config cr = pio_rx_program_get_default_config(p->offRx);
    sm_config_set_in_pins(&cr, rx);
    sm_config_set_jmp_pin(&cr, rx);
    sm_config_set_in_shift(&cr, true, false, 32);
    sm_config_set_fifo_join(&cr, PIO_FIFO_JOIN_RX);
    pio_sm_init(p->pioRx, p->smRx, p->offRx, &cr);
    p->pioOk = true;
    setRate(p, p->baud);
    /* the console's bytes by interrupt (the main loop can be away for milliseconds talking to the radio chip) - the PIO's second
     * interrupt line, one shared handler for every port, hooked once per PIO */
    { bool listed = false; for (int i = 0; i < nPorts; i++) if (ports[i] == p) listed = true;
      if (!listed && nPorts < 4) ports[nPorts++] = p; }   /* v7.03: a forced re-arm (disarm, then arm) lists it once */
    const uint irq = pio_get_irq_num(p->pioRx, 1);
    pio_set_irqn_source_enabled(p->pioRx, 1, pio_get_rx_fifo_not_empty_interrupt_source(p->smRx), true);
    if (!(irqsHooked & (1u << (irq & 31)))) {
        irq_add_shared_handler(irq, onPio, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
        irqsHooked |= 1u << (irq & 31);
    }
    irq_set_enabled(irq, true);
    pio_sm_set_enabled(p->pioTx, p->smTx, true);
    pio_sm_set_enabled(p->pioRx, p->smRx, true);
    /* the handshake: outputs released (asserted) or driven (driveLine); inputs pulled up (an undriven line reads high) */
    const uint outs[2] = { p->pin[RTS_OUT], p->pin[DTR_OUT] }, ins[2] = { p->pin[RTS_IN], p->pin[DTR_IN] };
    for (int i = 0; i < 2; i++) { gpio_disable_pulls(outs[i]); gpio_set_drive_strength(outs[i], GPIO_DRIVE_STRENGTH_8MA); }
    for (int i = 0; i < 2; i++) { gpio_disable_pulls(ins[i]); gpio_pull_up(ins[i]); }
    driveLine(p, p->pin[RTS_OUT], p->hostRts); driveLine(p, p->pin[DTR_OUT], p->hostDtr);
    p->lastState = 0xFF;
}

/* v7.03 (2026-11-16): the SCPH-1000 on board B port 4 rests with its RXD and DTR high, so its socket read as a PSone's pads and
 * auto-armed PADS (open-drain, inverted TX; handshake outputs active low) - Unirom never answered. disarm() undoes an arm so the
 * PC's force word (status rate + 20) can arm SOCKET whatever the lines read. */
static void disarm(pioport *p) {
    if (!p->pioOk) { p->mode = PIOPORT_LISTENING; return; }
    pio_set_irqn_source_enabled(p->pioRx, 1, pio_get_rx_fifo_not_empty_interrupt_source(p->smRx), false);
    pio_sm_set_enabled(p->pioTx, p->smTx, false);
    pio_sm_set_enabled(p->pioRx, p->smRx, false);
    pio_remove_program_and_unclaim_sm(p->txProg, p->pioTx, p->smTx, p->offTx);
    pio_remove_program_and_unclaim_sm(&pio_rx_program, p->pioRx, p->smRx, p->offRx);
    p->pioOk = false; p->mode = PIOPORT_LISTENING; p->armFailed = false;
    for (int i = 0; i < 6; i++) { const uint g = p->pin[i]; gpio_init(g); gpio_set_dir(g, GPIO_IN); gpio_pull_down(g); }
}

/* ---- THE WIRE FINDER'S PROBE MODE (header) ---- */
static void probeReply(pioport *p, const char *s) {
    if (!tud_mounted() || !tud_cdc_n_connected(p->itf)) return;
    uint32_t n = 0; while (s[n]) n++;
    tud_cdc_n_write(p->itf, s, n); tud_cdc_n_write(p->itf, "\r\n", 2); tud_cdc_n_write_flush(p->itf);
}
static void bits6(char *o, uint8_t b) { for (int i = 0; i < 6; i++) o[i] = (b >> i) & 1 ? '1' : '0'; o[6] = 0; }
static void probeEnter(pioport *p) {
    disarm(p);   /* every pin an input with a pull-down; PIO machines given back */
    p->probing = true; p->probeArmed = false; p->statusMode = false; p->cmdLen = 0;
    for (int i = 0; i < 6; i++) p->edges[i] = 0;
    p->probeLast = levels(p);
    probeReply(p, p->num == 3 ? "PROBE P3 v7.05" : "PROBE P4 v7.05");
}
static void probeLeave(pioport *p) {
    disarm(p);
    p->probing = p->probeArmed = false; p->lastLevels = 0xFF; p->okSince = 0;   /* listening again, as at power-on */
}
/* A PIN READ UNDER THE PULL-DOWN STARTS DISCHARGED (RP2350 erratum E9: a pad with its input enabled leaks enough to hold a pin
 * that was high at ~2 V, which the weak pull-down cannot bring down - the bench Pico 3, nothing connected, read every pin 1 under
 * the pull-down after the pull-up, 2026-11-16). So each pin is pulled low for 2 us at 2 mA first - the same weak, short drive the
 * Y pass uses on a console's TXD - then let go onto its pull-down and read. */
static bool readDown(uint g) {
    gpio_disable_pulls(g); gpio_set_drive_strength(g, GPIO_DRIVE_STRENGTH_2MA); gpio_put(g, 0);
    const uint32_t s = save_and_disable_interrupts();
    gpio_set_dir(g, GPIO_OUT); busy_wait_us(2); gpio_set_dir(g, GPIO_IN);
    restore_interrupts(s);
    gpio_pull_down(g); busy_wait_us(300);
    return gpio_get(g);
}
static void probeRead(pioport *p) {
    uint8_t up = 0, down = 0;
    for (int i = 0; i < 6; i++) if (readDown(p->pin[i])) down |= 1u << i;
    for (int i = 0; i < 6; i++) { gpio_set_dir(p->pin[i], GPIO_IN); gpio_disable_pulls(p->pin[i]); gpio_pull_up(p->pin[i]); }
    busy_wait_us(500);
    for (int i = 0; i < 6; i++) if (gpio_get(p->pin[i])) up |= 1u << i;
    for (int i = 0; i < 6; i++) readDown(p->pin[i]);   /* left on the pull-down, discharged, as PROBE starts */
    char o[32] = "R U=", a[7], b[7]; bits6(a, up); bits6(b, down);
    int n = 4; for (int i = 0; i < 6; i++) o[n++] = a[i]; o[n++] = ' '; o[n++] = 'D'; o[n++] = '='; for (int i = 0; i < 6; i++) o[n++] = b[i]; o[n] = 0;
    probeReply(p, o);
}
static void probeYield(pioport *p) {
    uint8_t held = 0, fights = 0;
    for (int i = 0; i < 6; i++) {
        const uint g = p->pin[i];
        if (!readDown(g)) continue;   /* discharged first (E9, readDown) */
        held |= 1u << i;
        gpio_set_drive_strength(g, GPIO_DRIVE_STRENGTH_2MA); gpio_put(g, 0);
        const uint32_t s = save_and_disable_interrupts();
        gpio_set_dir(g, GPIO_OUT); busy_wait_us(5);
        const bool v = gpio_get(g);
        gpio_set_dir(g, GPIO_IN);
        restore_interrupts(s);
        if (v) fights |= 1u << i;
    }
    char o[32] = "Y H=", a[7], b[7]; bits6(a, held); bits6(b, fights);
    int n = 4; for (int i = 0; i < 6; i++) o[n++] = a[i]; o[n++] = ' '; o[n++] = 'F'; o[n++] = '='; for (int i = 0; i < 6; i++) o[n++] = b[i]; o[n] = 0;
    probeReply(p, o);
}
/* A t r h l: a bridge on the PC's choice of TX / RX pins, the other pins driven or watched (header) */
static bool probeArm(pioport *p, int t, int r, uint8_t hi, uint8_t lo) {
    if (t < 0 || t > 5 || r < 0 || r > 5 || t == r || ((hi | lo) & ((1u << t) | (1u << r))) || (hi & lo)) return false;
    const uint tx = p->pin[t], rx = p->pin[r];
    p->txProg = &pio_pp_tx_program;
    if (!pio_claim_free_sm_and_add_program(p->txProg, &p->pioTx, &p->smTx, &p->offTx)) return false;
    if (!pio_claim_free_sm_and_add_program(&pio_rx_program, &p->pioRx, &p->smRx, &p->offRx)) { pio_remove_program_and_unclaim_sm(p->txProg, p->pioTx, p->smTx, p->offTx); return false; }
    gpio_disable_pulls(tx); gpio_set_drive_strength(tx, GPIO_DRIVE_STRENGTH_2MA);
    pio_sm_set_pins_with_mask(p->pioTx, p->smTx, 1u << tx, 1u << tx);
    pio_sm_set_pindirs_with_mask(p->pioTx, p->smTx, 1u << tx, 1u << tx);
    pio_sm_config ct = pio_pp_tx_program_get_default_config(p->offTx);
    pio_gpio_init(p->pioTx, tx);
    sm_config_set_out_shift(&ct, true, false, 32); sm_config_set_out_pins(&ct, tx, 1); sm_config_set_sideset_pins(&ct, tx);
    sm_config_set_fifo_join(&ct, PIO_FIFO_JOIN_TX);
    pio_sm_init(p->pioTx, p->smTx, p->offTx, &ct);
    gpio_disable_pulls(rx); gpio_pull_up(rx);
    pio_sm_set_consecutive_pindirs(p->pioRx, p->smRx, rx, 1, false);
    pio_gpio_init(p->pioRx, rx);
    pio_sm_config cr = pio_rx_program_get_default_config(p->offRx);
    sm_config_set_in_pins(&cr, rx); sm_config_set_jmp_pin(&cr, rx); sm_config_set_in_shift(&cr, true, false, 32);
    sm_config_set_fifo_join(&cr, PIO_FIFO_JOIN_RX);
    pio_sm_init(p->pioRx, p->smRx, p->offRx, &cr);
    p->pioOk = true; p->mode = PIOPORT_SOCKET;
    setRate(p, p->baud);
    { bool listed = false; for (int i = 0; i < nPorts; i++) if (ports[i] == p) listed = true; if (!listed && nPorts < 4) ports[nPorts++] = p; }
    const uint irq = pio_get_irq_num(p->pioRx, 1);
    pio_set_irqn_source_enabled(p->pioRx, 1, pio_get_rx_fifo_not_empty_interrupt_source(p->smRx), true);
    if (!(irqsHooked & (1u << (irq & 31)))) { irq_add_shared_handler(irq, onPio, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY); irqsHooked |= 1u << (irq & 31); }
    irq_set_enabled(irq, true);
    pio_sm_set_enabled(p->pioTx, p->smTx, true); pio_sm_set_enabled(p->pioRx, p->smRx, true);
    for (int i = 0; i < 6; i++) {
        if (i == t || i == r) continue;
        const uint g = p->pin[i];
        gpio_disable_pulls(g);
        if ((hi | lo) >> i & 1) { gpio_set_drive_strength(g, GPIO_DRIVE_STRENGTH_2MA); gpio_put(g, (hi >> i) & 1); gpio_set_dir(g, GPIO_OUT); }
        else { gpio_set_dir(g, GPIO_IN); gpio_pull_up(g); }
    }
    p->probeArmed = true;
    p->head = p->tail = 0;   /* nothing from before this bridge: an old byte must not read as the echo the PC is waiting for */
    for (int i = 0; i < 6; i++) p->edges[i] = 0;
    p->probeLast = levels(p);
    return true;
}
static uint8_t mask6(const char *s) { uint8_t m = 0; for (int i = 0; i < 6 && s[i]; i++) if (s[i] == '1') m |= 1u << i; return m; }
static void probeCommand(pioport *p, char *c) {
    if (c[0] == 'R' && !c[1]) { probeRead(p); return; }
    if (c[0] == 'Y' && !c[1]) { probeYield(p); return; }
    /* "A t r hhhhhh llllll" */
    if (c[0] == 'A' && c[1] == ' ' && c[3] == ' ' && c[5] == ' ' && c[12] == ' ' && c[19] == 0) {
        probeReply(p, probeArm(p, c[2] - '0', c[4] - '0', mask6(c + 6), mask6(c + 13)) ? "OK" : "ERR A");
        return;
    }
    probeReply(p, "ERR ?");
}
static void probeWatch(pioport *p) {
    const uint8_t b = levels(p), d = b ^ p->probeLast;
    if (d) { for (int i = 0; i < 6; i++) if ((d >> i) & 1) p->edges[i]++; p->probeLast = b; }
}
static void probeWatchReport(pioport *p) {
    char o[80]; int n = 0; const char *h = "WATCH"; while (*h) o[n++] = *h++;
    for (int i = 0; i < 6; i++) {
        o[n++] = ' '; uint32_t v = p->edges[i]; char d[10]; int k = 0;
        do { d[k++] = '0' + v % 10; v /= 10; } while (v && k < 9);
        while (k) o[n++] = d[--k];
        p->edges[i] = 0;
    }
    o[n++] = ' '; o[n++] = 'L'; o[n++] = '='; char a[7]; bits6(a, levels(p)); for (int i = 0; i < 6; i++) o[n++] = a[i]; o[n] = 0;
    probeReply(p, o);
}

/* ---- THE SIO1 STIMULUS, STIM MODE (header) ---- */
#if PICO_RP2350   /* the bridges are Pico 2 Ws (520 KB); the original Pico's 264 KB keeps a small STIM mode */
#define STIM_SEGS 16384
#define STIM_EDGES 32768
#else
#define STIM_SEGS 1024
#define STIM_EDGES 2048
#endif
static uint32_t stimSeg[STIM_SEGS]; static uint32_t stimNSeg = 0;
static uint32_t stimEdge[STIM_EDGES];
static volatile uint32_t stimNEdge = 0, capSamples = 0;
static volatile bool capRun = false, capBusy = false, capFull = false;
static PIO stimPioO, stimPioC; static uint stimSmO, stimSmC, stimOffO, stimOffC; static int stimDma = -1;
static bool core1Up = false;
static uint32_t dumpAt = 0, dumpN = 0; static bool dumping = false;

/* core 1: the sampler's words (5 samples of the six pins each) into edges, from RAM so a flash write on core 0 cannot stall it */
static void __not_in_flash_func(core1_main)(void) {
    for (;;) {
        while (!capRun) __wfe();
        capBusy = true;
        const uint32_t empty = 1u << (PIO_FSTAT_RXEMPTY_LSB + stimSmC);
        uint32_t idx = 0, lastAt = 0, n = 0, rep = 0; int last = -1;
        while (capRun) {
            if (stimPioC->fstat & empty) continue;
            const uint32_t w = stimPioC->rxf[stimSmC];
            if (last >= 0 && w == rep) { idx += 5; continue; }
            for (int k = 0; k < 5; k++) {
                const uint32_t s = (w >> (2 + 6 * k)) & 63u;
                if ((int)s == last) continue;
                uint32_t d = idx + (uint32_t)k - lastAt;
                while (d > 0x3FFFFFFu && n < STIM_EDGES) { stimEdge[n++] = (0x3FFFFFFu << 6) | (uint32_t)last; d -= 0x3FFFFFFu; }
                if (n < STIM_EDGES) stimEdge[n++] = (d << 6) | s; else capFull = true;
                lastAt = idx + (uint32_t)k; last = (int)s;
                rep = (s << 2) | (s << 8) | (s << 14) | (s << 20) | (s << 26);
            }
            idx += 5;
        }
        stimNEdge = n; capSamples = idx; __dmb();
        capBusy = false;
    }
}
static void stimReplyN(pioport *p, const char *a, uint32_t v) {
    char o[80]; int n = 0; while (*a && n < 64) o[n++] = *a++;
    char d[12]; int k = 0; do { d[k++] = '0' + v % 10; v /= 10; } while (v && k < 11); while (k) o[n++] = d[--k];
    o[n] = 0; probeReply(p, o);
}
static void stimStop(pioport *p) {   /* the sampler stopped and core 1 done (a run's end or an abort) */
    capRun = false;
    const uint32_t t0 = time_us_32(); while (capBusy && time_us_32() - t0 < 100000) tight_loop_contents();
    pio_sm_set_enabled(stimPioC, stimSmC, false);
    p->stimRun = 0;
}
static bool stimEnter(pioport *p) {
    for (int i = 1; i < 6; i++) if (p->pin[i] != p->pin[0] + i) { probeReply(p, "ERR STIM needs six consecutive pins (port 3)"); return false; }
    disarm(p);
    if (!pio_claim_free_sm_and_add_program(&stim_out_program, &stimPioO, &stimSmO, &stimOffO)) { probeReply(p, "ERR STIM no PIO"); return false; }
    if (!pio_claim_free_sm_and_add_program(&stim_cap_program, &stimPioC, &stimSmC, &stimOffC)) {
        pio_remove_program_and_unclaim_sm(&stim_out_program, stimPioO, stimSmO, stimOffO); probeReply(p, "ERR STIM no PIO"); return false;
    }
    if (stimDma < 0) stimDma = dma_claim_unused_channel(false);
    if (stimDma < 0) { pio_remove_program_and_unclaim_sm(&stim_out_program, stimPioO, stimSmO, stimOffO); pio_remove_program_and_unclaim_sm(&stim_cap_program, stimPioC, stimSmC, stimOffC); probeReply(p, "ERR STIM no DMA"); return false; }
    const uint base = p->pin[0], outs = (1u << (base + TX)) | (1u << (base + RTS_OUT)) | (1u << (base + DTR_OUT));
    for (int i = 0; i < 6; i++) {
        const uint g = p->pin[i];
        gpio_disable_pulls(g);
        if (i == TX || i == RTS_OUT || i == DTR_OUT) gpio_set_drive_strength(g, GPIO_DRIVE_STRENGTH_8MA);
        else { gpio_init(g); gpio_set_dir(g, GPIO_IN); gpio_pull_up(g); }
    }
    /* the PIO's idle levels BEFORE the pins are given to it (as arm() does): a pin handed over first would drive the PIO's
     * reset value, low - a false start bit on the console's RxD and CTS / DSR dropped for a moment */
    pio_sm_set_pins_with_mask(stimPioO, stimSmO, outs, outs);    /* idle: TX high, CTS and DSR asserted (high at a socket) */
    pio_sm_set_pindirs_with_mask(stimPioO, stimSmO, outs, outs);
    pio_gpio_init(stimPioO, p->pin[TX]); pio_gpio_init(stimPioO, p->pin[RTS_OUT]); pio_gpio_init(stimPioO, p->pin[DTR_OUT]);
    pio_sm_config co = stim_out_program_get_default_config(stimOffO);
    sm_config_set_out_pins(&co, base, 5); sm_config_set_out_shift(&co, true, false, 32);
    sm_config_set_fifo_join(&co, PIO_FIFO_JOIN_TX); sm_config_set_clkdiv(&co, 1.0f);
    pio_sm_init(stimPioO, stimSmO, stimOffO, &co);
    pio_sm_set_enabled(stimPioO, stimSmO, true);   /* stalled at its pull, holding the idle levels */
    pio_sm_config cc = stim_cap_program_get_default_config(stimOffC);
    sm_config_set_in_pins(&cc, base); sm_config_set_in_shift(&cc, true, true, 30);
    sm_config_set_fifo_join(&cc, PIO_FIFO_JOIN_RX); sm_config_set_clkdiv(&cc, 1.0f);
    pio_sm_init(stimPioC, stimSmC, stimOffC, &cc);
    if (!core1Up) { multicore_launch_core1(core1_main); core1Up = true; }
    p->stim = true; p->statusMode = false; p->stimOwed = p->stimPartN = 0; p->stimRun = 0; p->cmdLen = 0; dumping = false;
    stimReplyN(p, p->num == 3 ? "STIM P3 v7.05 segs=" : "STIM P4 v7.05 segs=", stimNSeg);
    return true;
}
static void stimLeave(pioport *p) {
    if (p->stimRun) { dma_channel_abort((uint)stimDma); stimStop(p); }
    pio_sm_set_enabled(stimPioO, stimSmO, false);
    pio_remove_program_and_unclaim_sm(&stim_out_program, stimPioO, stimSmO, stimOffO);
    pio_remove_program_and_unclaim_sm(&stim_cap_program, stimPioC, stimSmC, stimOffC);
    for (int i = 0; i < 6; i++) { const uint g = p->pin[i]; gpio_init(g); gpio_set_dir(g, GPIO_IN); gpio_pull_down(g); }
    p->stim = false; dumping = false; p->lastLevels = 0xFF; p->okSince = 0;   /* listening again, as at power-on */
}
static void stimGo(pioport *p, uint32_t tailUs) {
    if (p->stimRun) { probeReply(p, "ERR busy"); return; }
    if (!stimNSeg) { probeReply(p, "ERR no waveform (W first)"); return; }
    capFull = false; stimNEdge = 0;
    pio_sm_clear_fifos(stimPioC, stimSmC); pio_sm_restart(stimPioC, stimSmC);
    stimPioC->fdebug = 1u << (PIO_FDEBUG_RXSTALL_LSB + stimSmC);
    capRun = true; __sev();
    const uint32_t t0 = time_us_32(); while (!capBusy && time_us_32() - t0 < 10000) tight_loop_contents();
    pio_sm_exec(stimPioC, stimSmC, pio_encode_jmp(stimOffC));
    pio_sm_set_enabled(stimPioC, stimSmC, true);
    busy_wait_us(20);   /* the levels before the waveform */
    dma_channel_config dc = dma_channel_get_default_config((uint)stimDma);
    channel_config_set_transfer_data_size(&dc, DMA_SIZE_32); channel_config_set_read_increment(&dc, true);
    channel_config_set_write_increment(&dc, false); channel_config_set_dreq(&dc, pio_get_dreq(stimPioO, stimSmO, true));
    dma_channel_configure((uint)stimDma, &dc, &stimPioO->txf[stimSmO], stimSeg, stimNSeg, true);
    p->stimTailUs = tailUs; p->stimRun = 1;
    stimReplyN(p, "GO ", stimNSeg);
}
static void stimCommand(pioport *p, char *c) {
    if (c[0] == 'C' && !c[1]) { if (p->stimRun) { probeReply(p, "ERR busy"); return; } stimNSeg = 0; probeReply(p, "OK 0"); return; }
    if (c[0] == 'W' && c[1] == ' ') {
        uint32_t n = 0; for (const char *s = c + 2; *s >= '0' && *s <= '9'; s++) n = n * 10 + (uint32_t)(*s - '0');
        if (p->stimRun) { probeReply(p, "ERR busy"); return; }
        if (!n || stimNSeg + n > STIM_SEGS) { probeReply(p, STIM_SEGS == 16384 ? "ERR W: 1-16384 segments in all" : "ERR W: 1-1024 segments in all"); return; }
        p->stimOwed = n * 4; p->stimPartN = 0; return;
    }
    if (c[0] == 'G') {
        uint32_t t = 1000; if (c[1] == ' ') { t = 0; for (const char *s = c + 2; *s >= '0' && *s <= '9'; s++) t = t * 10 + (uint32_t)(*s - '0'); }
        if (t > 60000000u) t = 60000000u;
        stimGo(p, t); return;
    }
    if (c[0] == 'E' && !c[1]) { if (p->stimRun) { probeReply(p, "ERR busy"); return; } stimReplyN(p, "EDGES ", stimNEdge); dumpAt = 0; dumpN = stimNEdge; dumping = dumpN > 0; return; }
    if (c[0] == 'L' && !c[1]) { char o[12] = "L=", a[7]; bits6(a, levels(p)); for (int i = 0; i < 6; i++) o[2 + i] = a[i]; o[8] = 0; probeReply(p, o); return; }
    if (c[0] == 'X' && !c[1]) { if (p->stimRun) { dma_channel_abort((uint)stimDma); stimStop(p); } probeReply(p, "OK aborted"); return; }
    if (c[0] == '?' && !c[1]) { stimReplyN(p, p->num == 3 ? "STIM P3 v7.05 max=16384 edges=32768 sample=8 segs=" : "STIM P4 v7.05 max=16384 edges=32768 sample=8 segs=", stimNSeg); return; }
    probeReply(p, "ERR ?");
}
static void stimTask(pioport *p) {
    if (p->stimRun == 1 && !dma_channel_is_busy((uint)stimDma) && pio_sm_is_tx_fifo_empty(stimPioO, stimSmO) && pio_sm_get_pc(stimPioO, stimSmO) == stimOffO) {
        p->stimRun = 2; p->stimEndAt = time_us_32() + p->stimTailUs;   /* the waveform is out (stalled at its pull): the tail */
    }
    if (p->stimRun == 2 && (int32_t)(time_us_32() - p->stimEndAt) >= 0) {
        const bool ovr = (stimPioC->fdebug >> (PIO_FDEBUG_RXSTALL_LSB + stimSmC)) & 1u;
        stimStop(p);
        char o[80] = "DONE edges="; int n = 11;
        uint32_t vs[2] = { stimNEdge, capSamples }; const char *ks[2] = { "", " samples=" };
        for (int i = 0; i < 2; i++) { for (const char *s = ks[i]; *s; s++) o[n++] = *s; char d[12]; int k = 0; uint32_t v = vs[i]; do { d[k++] = '0' + v % 10; v /= 10; } while (v && k < 11); while (k) o[n++] = d[--k]; }
        for (const char *s = ovr ? " ovr=1" : " ovr=0"; *s; s++) o[n++] = *s;
        for (const char *s = capFull ? " full=1" : " full=0"; *s; s++) o[n++] = *s;
        o[n] = 0; probeReply(p, o);
    }
    if (dumping && tud_mounted() && tud_cdc_n_connected(p->itf)) {
        uint32_t room = tud_cdc_n_write_available(p->itf) / 4;
        if (room > dumpN - dumpAt) room = dumpN - dumpAt;
        if (room) { tud_cdc_n_write(p->itf, (const uint8_t *)&stimEdge[dumpAt], room * 4); tud_cdc_n_write_flush(p->itf); dumpAt += room; }
        if (dumpAt >= dumpN) dumping = false;
    }
    while (tud_cdc_n_available(p->itf)) {
        uint8_t c; if (tud_cdc_n_read(p->itf, &c, 1) != 1) break;
        if (p->stimOwed) {   /* W's binary words, little-endian */
            p->stimPart = (p->stimPart >> 8) | ((uint32_t)c << 24);
            if (++p->stimPartN == 4) { stimSeg[stimNSeg++] = p->stimPart; p->stimPartN = 0; }
            if (--p->stimOwed == 0) stimReplyN(p, "OK ", stimNSeg);
            continue;
        }
        if (c == '\r') continue;
        if (c == '\n') { p->cmd[p->cmdLen] = 0; if (p->cmdLen) stimCommand(p, p->cmd); p->cmdLen = 0; continue; }
        if (p->cmdLen < (int)sizeof p->cmd - 1) p->cmd[p->cmdLen++] = (char)c;
    }
}

static void sendState(pioport *p, uint8_t st) {
    if (!tud_mounted() || usbd_edpt_busy(0, p->epNotif)) return;
    static uint8_t pkt[4][10];   /* one per port: the transfer reads it after this returns */
    uint8_t *k = pkt[(p->itf) & 3];
    k[0] = 0xA1; k[1] = 0x20; k[2] = 0; k[3] = 0;
    k[4] = p->commItf; k[5] = 0; k[6] = 2; k[7] = 0;
    k[8] = st; k[9] = 0;
    if (usbd_edpt_xfer(0, p->epNotif, k, 10)) p->lastState = st;
}

void pioport_line_state(pioport *p, bool dtr, bool rts) {
    p->hostDtr = dtr; p->hostRts = rts;
    if (p->stim) return;   /* v7.05: in STIM mode the lines are the waveform's */
    if (p->mode == PIOPORT_LISTENING || p->relayed || p->probing) return;   /* probing: the A command set the lines */   /* relayed: the relay has the lines; given back as the host asked */
    driveLine(p, p->pin[DTR_OUT], dtr); driveLine(p, p->pin[RTS_OUT], rts);
    p->lastState = 0xFF;
}

void pioport_line_coding(pioport *p, cdc_line_coding_t const *lc) {
    if (p->relayed) {   /* the relay has the port: a rate for the bridge waits for it to end */
        if (lc->bit_rate != p->statusBaud && lc->bit_rate != p->statusBaud + 10 && lc->bit_rate != p->statusBaud + 20) p->relayBaud = lc->bit_rate;
        return;
    }
    if (lc->bit_rate == p->statusBaud + 60) { if (!p->stim) { if (p->probing) probeLeave(p); stimEnter(p); } return; }   /* v7.05: STIM MODE (header) */
    if (lc->bit_rate == p->statusBaud + 70) { if (p->stim) stimLeave(p); return; }
    if (p->stim) return;   /* in STIM mode no other word or rate reaches the port */
    if (lc->bit_rate == p->statusBaud + 30) { probeEnter(p); return; }   /* v7.04: THE WIRE FINDER'S PROBE MODE (header) */
    if (lc->bit_rate == p->statusBaud + 40) { if (p->probing) probeWatchReport(p); return; }
    if (lc->bit_rate == p->statusBaud + 50) { if (p->probing) probeLeave(p); return; }
    if (lc->bit_rate == p->statusBaud + 20) {   /* v7.03: the PC's word to FORCE SOCKET, from listening or from PADS */
        p->statusMode = false;
        if (p->mode != PIOPORT_SOCKET) { disarm(p); arm(p, PIOPORT_SOCKET); }
        return;
    }
    if (lc->bit_rate == p->statusBaud + 10) {   /* not a rate: the PC's word to arm SOCKET (the header); the rate stays */
        p->statusMode = false;
        if (p->mode == PIOPORT_LISTENING && !p->armFailed && (levels(p) & 0x2B) == 0x02) arm(p, PIOPORT_SOCKET);
        return;
    }
    p->statusMode = lc->bit_rate == p->statusBaud;
    if (p->statusMode) return;
    setRate(p, lc->bit_rate);
}

static void statusLine(pioport *p, uint32_t now) {
    if (now - p->lastStatus < 500 || tud_cdc_n_write_available(p->itf) < 72) return;
    p->lastStatus = now;
    const uint8_t b = levels(p);
    char line[72]; int n = 0;
    const char *parts[3] = { p->name,
        p->mode == PIOPORT_PADS ? " ARMED PADS GP" : p->mode == PIOPORT_SOCKET ? " ARMED SOCKET GP" : p->armFailed ? " NO-PIO GP" : " LISTENING GP", 0 };
    for (int k = 0; parts[k]; k++) for (const char *s = parts[k]; *s; s++) line[n++] = *s;
    bool run = true; for (int i = 1; i < 6; i++) if (p->pin[i] != p->pin[0] + i) run = false;
    if (run) {   /* "GP16..21", as port3.c printed it */
        if (p->pin[0] >= 10) line[n++] = '0' + p->pin[0] / 10;
        line[n++] = '0' + p->pin[0] % 10; line[n++] = '.'; line[n++] = '.';
        if (p->pin[5] >= 10) line[n++] = '0' + p->pin[5] / 10;
        line[n++] = '0' + p->pin[5] % 10;
    } else for (int i = 0; i < 6; i++) {   /* "GP6,7,14,15,26,27" */
        if (p->pin[i] >= 10) line[n++] = '0' + p->pin[i] / 10;
        line[n++] = '0' + p->pin[i] % 10; if (i < 5) line[n++] = ',';
    }
    line[n++] = '=';
    for (int i = 0; i < 6; i++) { line[n++] = (b >> i) & 1 ? '1' : '0'; line[n++] = i < 5 ? ' ' : '\r'; }
    line[n++] = '\n';
    tud_cdc_n_write(p->itf, line, n); tud_cdc_n_write_flush(p->itf);
}

bool pioport_task(pioport *p) {
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (p->stim) { stimTask(p); return false; }   /* v7.05: STIM MODE (header) */
    if (p->probing) {   /* v7.04: THE WIRE FINDER'S PROBE MODE (header) - the pins watched every pass */
        probeWatch(p);
        if (!p->probeArmed) {
            while (tud_cdc_n_available(p->itf)) {
                uint8_t c; if (tud_cdc_n_read(p->itf, &c, 1) != 1) break;
                if (c == '\r') continue;
                if (c == '\n') { p->cmd[p->cmdLen] = 0; if (p->cmdLen) probeCommand(p, p->cmd); p->cmdLen = 0; continue; }
                if (p->cmdLen < (int)sizeof p->cmd - 1) p->cmd[p->cmdLen++] = (char)c;
            }
            return false;
        }
    }
    if (p->mode == PIOPORT_LISTENING && !p->armFailed && !p->probing && now - p->listenAt >= 20) {
        /* E9 FIX (v7.04, 2026-11-16): the pattern from pins read DISCHARGED - RP2350 erratum E9 holds a pin that was high at ~2 V
         * against the weak pull-down (the bench Pico 3 read every floating pin 1 under it after a pull-up; board B port 4 armed PADS
         * on the SCPH-1000 the same night because its TX pin read 1). Every 20 ms each pin that reads high is pulled low 2 us at
         * 2 mA (readDown, the probe's) and read again; one really driven high (a console's TXD, a 1K pull-up) still reads 1. The
         * 200 ms steadiness rule below is unchanged. */
        p->listenAt = now;
        uint8_t b = levels(p);
        for (int i = 0; i < 6; i++) if (((b >> i) & 1) && !readDown(p->pin[i])) b &= (uint8_t)~(1u << i);
        const uint8_t m = pattern(b);
        /* the same pattern for 200 ms (lastLevels holds the pattern last seen); no free state machine: it stays listening, NO-PIO */
        if (m != p->lastLevels) { p->lastLevels = m; p->okSince = m ? (now ? now : 1) : 0; }
        else if (m && now - p->okSince >= 200) arm(p, m);
    }
    if (p->relayed) {   /* the relay has the port: what the host sends meanwhile is dropped, as at ports 1 and 2 */
        while (tud_cdc_n_available(p->itf)) { uint8_t c; if (tud_cdc_n_read(p->itf, &c, 1) != 1) break; }
        return false;
    }
    const bool open = tud_mounted() && tud_cdc_n_connected(p->itf);
    if (p->statusMode) {
        if (open) statusLine(p, now);
        while (tud_cdc_n_available(p->itf)) { uint8_t c; if (tud_cdc_n_read(p->itf, &c, 1) != 1) break; }
        return false;
    }
    if (p->mode == PIOPORT_LISTENING) {   /* listening: nothing reaches the pins */
        while (tud_cdc_n_available(p->itf)) { uint8_t c; if (tud_cdc_n_read(p->itf, &c, 1) != 1) break; }
        return false;
    }
    bool traffic = false;
    /* console -> PC (to a host that has the port open; otherwise the ring keeps up to 8 KB, then the newest go) */
    if (open) {
        uint8_t buf[512]; uint32_t n = 0;   /* 512 a pass, as main.c's and port2.c's (2026-11-13) */
        uint32_t room = tud_cdc_n_write_available(p->itf); if (room > sizeof buf) room = sizeof buf;
        while (n < room && p->tail != p->head) { buf[n++] = p->ring[p->tail % PIOPORT_RING]; p->tail++; }
        if (n) { tud_cdc_n_write(p->itf, buf, n); tud_cdc_n_write_flush(p->itf); traffic = true; }
    }
    /* PC -> console, as far as the joined TX FIFO (8 bytes) takes it this pass */
    const bool inv = p->mode == PIOPORT_PADS;
    while (tud_cdc_n_available(p->itf) && !pio_sm_is_tx_fifo_full(p->pioTx, p->smTx)) {
        uint8_t c; if (tud_cdc_n_read(p->itf, &c, 1) != 1) break;
        pio_sm_put(p->pioTx, p->smTx, inv ? (uint32_t)(uint8_t)~c : (uint32_t)c);   /* pads: inverted - a set bit drives the pin low */
        traffic = true;
    }
    if (p->probing) return traffic;   /* a probe bridge's pins are the PC's choice: no SERIAL_STATE from them */
    /* the console's RTS and DTR -> DCD and DSR: active low on pads, high at a socket (port2.c) */
    const bool rts = gpio_get(p->pin[RTS_IN]), dtr = gpio_get(p->pin[DTR_IN]);
    const uint8_t st = inv ? ((rts ? 0 : 0x01) | (dtr ? 0 : 0x02)) : ((rts ? 0x01 : 0) | (dtr ? 0x02 : 0));
    if (st != p->lastState) sendState(p, st);
    return traffic;
}

/* THE RELAY'S SIDE (relay.c, v7.02): the relay copies the port's pins in its own PIO machines while it runs; the port's
 * transmitter stops (its pin is the relay's mirror's), its receiver goes on and its bytes go to the relay, stamped. */
pioport *pioport_get(int num) { return num >= 0 && num < 5 ? byNum[num] : 0; }
bool pioport_armed(pioport *p) { return p && p->pioOk && p->mode != PIOPORT_LISTENING; }

void pioport_relay_take(pioport *p, uint priority) {
    if (!pioport_armed(p) || p->relayed) return;
    p->relayBaud = p->baud;
    pio_sm_set_enabled(p->pioTx, p->smTx, false);
    irq_set_priority(pio_get_irq_num(p->pioRx, 1), priority);
    p->relayed = true;
}

void pioport_relay_rate(pioport *p, uint32_t baud) { if (p && p->relayed) setRate(p, baud); }

void pioport_relay_give(pioport *p) {
    if (!p || !p->relayed) return;
    p->relayed = false;
    const uint tx = p->pin[TX];
    /* the transmitter's pin back, idle as arm() left it: open drain released on pads, driven high at a socket */
    pio_sm_clear_fifos(p->pioTx, p->smTx);
    pio_sm_restart(p->pioTx, p->smTx);
    if (p->mode == PIOPORT_PADS) { pio_sm_set_pins_with_mask(p->pioTx, p->smTx, 0, 1u << tx); pio_sm_set_pindirs_with_mask(p->pioTx, p->smTx, 0, 1u << tx); }
    else { pio_sm_set_pins_with_mask(p->pioTx, p->smTx, 1u << tx, 1u << tx); pio_sm_set_pindirs_with_mask(p->pioTx, p->smTx, 1u << tx, 1u << tx); }
    pio_gpio_init(p->pioTx, tx);
    pio_sm_exec(p->pioTx, p->smTx, pio_encode_jmp(p->offTx));
    pio_sm_set_enabled(p->pioTx, p->smTx, true);
    /* the line outputs back to the port (gpio, as arm() drives them), as its host last asked */
    gpio_set_function(p->pin[RTS_OUT], GPIO_FUNC_SIO); gpio_set_function(p->pin[DTR_OUT], GPIO_FUNC_SIO);
    driveLine(p, p->pin[RTS_OUT], p->hostRts); driveLine(p, p->pin[DTR_OUT], p->hostDtr);
    setRate(p, p->relayBaud);
    irq_set_priority(pio_get_irq_num(p->pioRx, 1), PICO_DEFAULT_IRQ_PRIORITY);
    p->lastState = 0xFF;
}
