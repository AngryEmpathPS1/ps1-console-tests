/* pico-sync's TinyUSB configuration: a full-speed device with one CDC interface. See main.c. */
#ifndef PICO_SYNC_TUSB_CONFIG_H
#define PICO_SYNC_TUSB_CONFIG_H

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

/* Records are 8 bytes (record.h). As pico-audio: EP_BUFSIZE 1024 lets one USB transfer take many records from the FIFO, and
 * RX stays LARGER than EP_BUFSIZE - the OUT endpoint is armed only while that much of the RX FIFO is free (_prep_out_transaction,
 * cdc_device.c, TinyUSB 0.18), so a smaller one would never hear a command. */
#define CFG_TUD_CDC_RX_BUFSIZE  2048
#define CFG_TUD_CDC_TX_BUFSIZE  8192
#define CFG_TUD_CDC_EP_BUFSIZE  1024

#endif
