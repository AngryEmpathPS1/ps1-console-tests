/* pico-dbcap/tusb_config.h - TinyUSB for main2.c: a composite USB device with TWO CDC serial ports (one per DB-25), no stdio_usb. */
#ifndef _TUSB_CONFIG_H_
#define _TUSB_CONFIG_H_
#define CFG_TUSB_RHPORT0_MODE   (OPT_MODE_DEVICE)
#define CFG_TUD_ENDPOINT0_SIZE  64
#define CFG_TUD_CDC             2
#define CFG_TUD_MSC             0
#define CFG_TUD_HID             0
#define CFG_TUD_MIDI            0
#define CFG_TUD_VENDOR          0
#define CFG_TUD_CDC_RX_BUFSIZE  2048          /* the host's 'Q' uploads stream through this; main2.c pumps it into the 64 KB queue */
#define CFG_TUD_CDC_TX_BUFSIZE  4096          /* the capture stream out; main2.c writes no more than fits, the core's own ring holds the rest */
#define CFG_TUD_CDC_EP_BUFSIZE  64
#endif
