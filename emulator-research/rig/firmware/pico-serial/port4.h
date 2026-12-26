/* pico-serial's fourth port (port4.c): a fourth console on GP6/7 + GP14/15 + GP26/27, a UART in PIO (pioport.c), CDC interface 4. */
#ifndef PICO_SERIAL_PORT4_H
#define PICO_SERIAL_PORT4_H
#include <stdbool.h>
#include "tusb.h"
#define P4_ITF 4                        /* the CDC interface index (TinyUSB), "PSX SIO1 D" */
void port4_init(void);
bool port4_task(void);
void port4_line_state(bool dtr, bool rts);
void port4_line_coding(cdc_line_coding_t const *lc);
#endif
