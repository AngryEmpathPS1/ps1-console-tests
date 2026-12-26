/* pico-audio's USB identity: one CDC-ACM serial port (TinyUSB). "PSX audio capture" is what tools/audiobridge.ps1 looks for:
 * Windows reports a port's interface string (the serial bridge's two read "PSX SIO1" and "PSX IR"), so it can find this
 * Pico by name and can never open the console's bridge by mistake. */
#include <string.h>
#include "tusb.h"
#include "pico/unique_id.h"

#define USB_VID 0x2E8A   /* Raspberry Pi */
#define USB_PID 0x000A   /* the Pico SDK's own CDC serial port, as pico-serial */

tusb_desc_device_t const desc_device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE, .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE, .idVendor = USB_VID, .idProduct = USB_PID, .bcdDevice = 0x0300,   /* 3.00: not pico-serial's 2.00, whose descriptors Windows has cached */
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3, .bNumConfigurations = 1,
};
uint8_t const *tud_descriptor_device_cb(void) { return (uint8_t const *)&desc_device; }

enum { ITF_NUM_CDC = 0, ITF_NUM_CDC_DATA, ITF_NUM_TOTAL };
#define EPNUM_CDC_NOTIF 0x81
#define EPNUM_CDC_OUT   0x02
#define EPNUM_CDC_IN    0x82
#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN)

uint8_t const desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 100),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, 4, EPNUM_CDC_NOTIF, 16, EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),
};
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) { (void)index; return desc_configuration; }

static char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
static char const *strings[] = { (const char[]){ 0x09, 0x04 }, "Raspberry Pi", "PSX audio capture", serial, "PSX audio capture" };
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
