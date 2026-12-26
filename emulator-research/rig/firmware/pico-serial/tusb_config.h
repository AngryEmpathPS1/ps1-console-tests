/* pico-serial's TinyUSB configuration: a full-speed device with one CDC interface. See main.c. */
#ifndef PICO_SERIAL_TUSB_CONFIG_H
#define PICO_SERIAL_TUSB_CONFIG_H

#ifndef CFG_TUSB_MCU
#error CFG_TUSB_MCU must be defined (the Pico SDK sets it)
#endif
#define CFG_TUSB_RHPORT0_MODE   OPT_MODE_DEVICE
#define CFG_TUSB_OS             OPT_OS_PICO
#define CFG_TUD_ENDPOINT0_SIZE  64

#define CFG_TUD_CDC             5   /* the bridge, a second console's (port2.c), the relay's (relay.c), the PSone's (port3.c) - 2026-11-07; a fourth console's (port4.c) - 2026-11-13 */
#define CFG_TUD_MSC             0
#define CFG_TUD_HID             0
#define CFG_TUD_MIDI            0
#define CFG_TUD_VENDOR          0

/* Buffers: a link game's packets are a few bytes; Unirom's uploads are bulk. 512 each way and 64-byte transfers held the
 * bridge to ~50 KB/s each way (hwtests/sio1-speed, 2026-11-13: one packet each way per pass of a main loop the radio's poll
 * makes most of a millisecond long). 4 KB each way, and transfers of up to 512 bytes - several full-speed packets, which the
 * RP2040 / RP2350 device driver sends back to back (TinyUSB: "more is faster") - so a pass moves 512. */
#define CFG_TUD_CDC_RX_BUFSIZE  4096
#define CFG_TUD_CDC_TX_BUFSIZE  4096
#define CFG_TUD_CDC_EP_BUFSIZE  512

#endif
