/* pico-audio's TinyUSB configuration: a full-speed device with one CDC interface. See main.c. */
#ifndef PICO_AUDIO_TUSB_CONFIG_H
#define PICO_AUDIO_TUSB_CONFIG_H

#ifndef CFG_TUSB_MCU
#error CFG_TUSB_MCU must be defined (the Pico SDK sets it)
#endif
#define CFG_TUSB_RHPORT0_MODE   OPT_MODE_DEVICE
#define CFG_TUSB_OS             OPT_OS_PICO
#define CFG_TUD_ENDPOINT0_SIZE  64

#define CFG_TUD_CDC             1
#define CFG_TUD_MSC             0
#define CFG_TUD_HID             0
#define CFG_TUD_MIDI            0
#define CFG_TUD_VENDOR          0

/* A block is 1,552 bytes. EP_BUFSIZE is what one USB transfer takes from the FIFO: at 1024 the driver's interrupt sends the
 * packets back to back, where 64 would need a pass of the main loop for each. RX must stay LARGER than EP_BUFSIZE: the OUT
 * endpoint is armed only while that much of the RX FIFO is free (_prep_out_transaction, cdc_device.c, TinyUSB 0.18), so a
 * smaller one would never hear a command. */
#define CFG_TUD_CDC_RX_BUFSIZE  2048
#define CFG_TUD_CDC_TX_BUFSIZE  8192
#define CFG_TUD_CDC_EP_BUFSIZE  1024

#endif
