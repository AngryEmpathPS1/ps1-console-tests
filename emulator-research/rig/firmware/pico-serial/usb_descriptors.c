/* pico-serial's USB identity: five CDC-ACM serial ports (TinyUSB) - the bridge (interface 0), a second console's (2, port2.c),
 * the relay's (4, relay.c) and the PSone's (6, port3.c), all 2026-11-07; a fourth console's (8, port4.c), 2026-11-13. The IR port that once was interface 2 (ir.c) was taken out on 2026-11-02. */
#include <string.h>
#include "tusb.h"
#include "pico/unique_id.h"

#define USB_VID 0x2E8A   /* Raspberry Pi */
#define USB_PID 0x000A   /* the Pico SDK's own CDC serial port (stdio_usb) */

tusb_desc_device_t const desc_device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE, .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE, .idVendor = USB_VID, .idProduct = USB_PID, .bcdDevice = 0x0700,   /* 7.00: the fourth console's port - Windows enumerates it afresh (6.00 was the PSone's) */
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3, .bNumConfigurations = 1,
};
uint8_t const *tud_descriptor_device_cb(void) { return (uint8_t const *)&desc_device; }

enum { ITF_NUM_CDC = 0, ITF_NUM_CDC_DATA, ITF_NUM_CDC1, ITF_NUM_CDC1_DATA, ITF_NUM_CDC2, ITF_NUM_CDC2_DATA, ITF_NUM_CDC3, ITF_NUM_CDC3_DATA, ITF_NUM_CDC4, ITF_NUM_CDC4_DATA, ITF_NUM_TOTAL };
#define EPNUM_CDC_NOTIF 0x81   /* main.c EP_NOTIF */
#define EPNUM_CDC_OUT   0x02
#define EPNUM_CDC_IN    0x82
#define EPNUM_CDC1_NOTIF 0x83   /* port2.c P2_EP_NOTIF */
#define EPNUM_CDC1_OUT   0x04
#define EPNUM_CDC1_IN    0x84
#define EPNUM_CDC2_NOTIF 0x85   /* the relay's (relay.c): no SERIAL_STATE sent */
#define EPNUM_CDC2_OUT   0x06
#define EPNUM_CDC2_IN    0x86
#define EPNUM_CDC3_NOTIF 0x87   /* port3.c P3_EP_NOTIF */
#define EPNUM_CDC3_OUT   0x08
#define EPNUM_CDC3_IN    0x88
#define EPNUM_CDC4_NOTIF 0x89   /* port4.c's pioport epNotif */
#define EPNUM_CDC4_OUT   0x0A
#define EPNUM_CDC4_IN    0x8A
#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + 5 * TUD_CDC_DESC_LEN)

uint8_t const desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 100),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, 4, EPNUM_CDC_NOTIF, 16, EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC1, 5, EPNUM_CDC1_NOTIF, 16, EPNUM_CDC1_OUT, EPNUM_CDC1_IN, 64),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC2, 6, EPNUM_CDC2_NOTIF, 16, EPNUM_CDC2_OUT, EPNUM_CDC2_IN, 64),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC3, 7, EPNUM_CDC3_NOTIF, 16, EPNUM_CDC3_OUT, EPNUM_CDC3_IN, 64),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC4, 8, EPNUM_CDC4_NOTIF, 16, EPNUM_CDC4_OUT, EPNUM_CDC4_IN, 64),
};
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) { (void)index; return desc_configuration; }

static char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
static char const *strings[] = { (const char[]){ 0x09, 0x04 }, "Raspberry Pi", "PSX serial bridge", serial, "PSX SIO1", "PSX SIO1 B", "PSX relay", "PSX SIO1 C", "PSX SIO1 D" };
static uint16_t desc_str[32];

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    uint8_t n;
    if (index == 0) { memcpy(&desc_str[1], strings[0], 2); n = 1; }
    else {
        if (index == 3 && !serial[0]) pico_get_unique_board_id_string(serial, sizeof serial);
        if (index >= sizeof strings / sizeof strings[0]) return NULL;
        const char *s = strings[index];
        n = (uint8_t)strlen(s); if (n > 31) n = 31;
        for (uint8_t i = 0; i < n; i++) desc_str[1 + i] = s[i];
    }
    desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * n + 2));
    return desc_str;
}
