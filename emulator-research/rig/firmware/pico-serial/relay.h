/* pico-serial's relay mode (relay.c): two consoles of the board joined as by a link cable, every byte and line change timestamped. */
#ifndef PICO_SERIAL_RELAY_H
#define PICO_SERIAL_RELAY_H
#include <stdbool.h>
#include <stdint.h>
#define RELAY_ITF 2                     /* the relay's own USB port (CDC interface 2, "PSX relay"): opened starts it, closed stops it */
bool relay_on(void);
bool relay_has(int port);               /* the relay runs and port (1-4) is one of its pair: that port's bridge waits */
bool relay_start(void);                 /* false: a port of the pair is not armed, nothing changed */
void relay_stop(void);
void relay_reset_pair(void);            /* the port closed: the next start is ports 1 + 2 again (relay.c, ANY TWO PORTS) */
void relay_command(uint8_t c);          /* the host's bytes in relay mode: "B<rate>\n" the listening rate, "J..." the pair */
bool relay_task(void);                  /* records to the host; true when something moved */
void relay_rx(int port, uint16_t dr);   /* from the UARTs' interrupts while the relay has the port: 1 main.c's, 2 port2.c's */
void relay_rx_byte(int port, uint8_t b);   /* from the PIO ports' interrupt (pioport.c) while the relay has port 3 or 4 */
#endif
