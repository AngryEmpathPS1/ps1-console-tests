/* pico-serial's third port (port3.c): the PSone's SIO pads on pins 21-27, a UART in PIO, CDC interface 3, armed only once its wiring reads right. */
#ifndef PICO_SERIAL_PORT3_H
#define PICO_SERIAL_PORT3_H
#include <stdbool.h>
#include "tusb.h"
#define P3_ITF 3                        /* the CDC interface index (TinyUSB), "PSX SIO1 C" */
void port3_init(void);
bool port3_task(void);
void port3_line_state(bool dtr, bool rts);
void port3_line_coding(cdc_line_coding_t const *lc);
#endif
