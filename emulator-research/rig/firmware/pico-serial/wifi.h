/* pico-serial's WiFi side (wifi.c): the Pico 2 W only (PSX_WIFI). */
#ifndef PICO_SERIAL_WIFI_H
#define PICO_SERIAL_WIFI_H
#include <stdbool.h>
#include <stdint.h>

#define WIFI_CFG_BAUD 1234321u   /* the USB port opened at this rate is the network's settings (tools/picowifi.ps1), not the console */

void wifi_init(void);                                /* at power-on: joins the kept network, if there is one */
void wifi_task(bool traffic);                        /* every turn of the main loop */
bool wifi_client(void);                              /* a TCP client is on 3335 */
uint32_t wifi_room(void);                            /* console bytes the network side can take now */
void wifi_from_console(const uint8_t *b, uint32_t n);
int wifi_to_console(void);                           /* the network's next byte for the console, -1 if none */
void wifi_cfg_byte(uint8_t c);                       /* settings mode: a byte from the USB host */

#endif
