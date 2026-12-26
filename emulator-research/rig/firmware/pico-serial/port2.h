/* pico-serial's second port (port2.c): a second console on UART1, CDC interface 1, armed only once its wiring reads right. */
#ifndef PICO_SERIAL_PORT2_H
#define PICO_SERIAL_PORT2_H
#include <stdbool.h>
#include "tusb.h"
void port2_init(void);
bool port2_task(void);
void port2_line_state(bool dtr, bool rts);
void port2_line_coding(cdc_line_coding_t const *lc);
bool port2_armed(void);
void port2_lines_again(void);           /* after the relay: the lines as the host last asked */
#endif
