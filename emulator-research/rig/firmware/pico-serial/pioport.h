/* pico-serial's PIO SERIAL PORTS (pioport.c, 2026-11-13): a console's serial port as a UART in PIO, on any six pins - ports 3 and 4
 * (port3.c, port4.c). Each one listens first and arms in the mode its pins read: a PSone's solder pads or a socketed console. */
#ifndef PICO_SERIAL_PIOPORT_H
#define PICO_SERIAL_PIOPORT_H
#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "tusb.h"

enum { PIOPORT_LISTENING = 0, PIOPORT_PADS = 1, PIOPORT_SOCKET = 2 };
#define PIOPORT_RING 8192

typedef struct {
    /* the port's wiring and USB identity, fixed (port3.c, port4.c) */
    const char *name;                     /* "P3", "P4": the status line's first word */
    uint8_t num;                          /* 3 or 4: the port's number to the relay (relay.c, ANY TWO PORTS) */
    uint8_t pin[6];                       /* TX, RX, RTS out (-> console CTS), RTS in (<- console RTS), DTR out (-> DSR), DTR in (<- DTR) */
    uint8_t itf, epNotif, commItf;        /* the CDC interface index, its notification endpoint, its communication interface number */
    uint32_t statusBaud;                  /* the host opening the port at this rate gets the status line */
    /* its state */
    uint8_t mode; bool statusMode, armFailed, pioOk;
    uint32_t okSince, lastStatus, baud;
    uint8_t lastState, lastLevels /* the pattern last seen while listening */; bool hostDtr, hostRts;
    PIO pioTx, pioRx; uint smTx, smRx, offTx, offRx; const pio_program_t *txProg;
    volatile uint8_t ring[PIOPORT_RING]; volatile uint32_t head, tail;
    volatile bool relayed; uint32_t relayBaud;   /* the relay has the port (v7.02): its receiver's bytes go there; the bridge's rate to restore */
    /* the wire finder's probe mode (v7.04, pioport.c): the PC's commands, the pins' edges since the last WATCH */
    bool probing, probeArmed; uint8_t probeLast; uint32_t edges[6]; char cmd[32]; int cmdLen;
    uint32_t listenAt;   /* the E9 fix (v7.04): the last discharged pattern read while listening */
    /* the SIO1 stimulus (v7.05, pioport.c STIM MODE): in the mode, the binary bytes of a W still owed, a run's state */
    bool stim; uint32_t stimOwed, stimPart, stimPartN; uint8_t stimRun; uint32_t stimTailUs, stimEndAt;
} pioport;

void pioport_init(pioport *p);
bool pioport_task(pioport *p);           /* true when bytes moved (the LED) */
void pioport_line_state(pioport *p, bool dtr, bool rts);
void pioport_line_coding(pioport *p, cdc_line_coding_t const *lc);
/* the relay (relay.c, v7.02): port 3 or 4 by number; armed; its transmitter stopped and its receiver's bytes to the relay at the
 * relay's rate (take, rate) - and everything back as the bridge had it (give) */
pioport *pioport_get(int num);
bool pioport_armed(pioport *p);
void pioport_relay_take(pioport *p, uint priority);
void pioport_relay_rate(pioport *p, uint32_t baud);
void pioport_relay_give(pioport *p);
#endif
