// A keyboard, plus a serial port for loading new versions without the button.
#include <string.h>
#include "tusb.h"
static tusb_desc_device_t const dev = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE, .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = 64, .idVendor = 0x2E8A, .idProduct = 0x000A, .bcdDevice = 0x0200,
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 0, .bNumConfigurations = 1};
uint8_t const *tud_descriptor_device_cb(void) { return (uint8_t const *) &dev; }

static uint8_t const keyboard[] = {TUD_HID_REPORT_DESC_KEYBOARD()};
uint8_t const *tud_hid_descriptor_report_cb(uint8_t itf) { return keyboard; }

static uint8_t const cfg[] = {
    TUD_CONFIG_DESCRIPTOR(1, 3, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_HID_DESC_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 0x02, 0x82, 64),
    // TUD_HID_DESCRIPTOR, but with a country code, so macOS has no need to ask what layout this keyboard is
    9, TUSB_DESC_INTERFACE, 2, 0, 1, TUSB_CLASS_HID, HID_SUBCLASS_BOOT, HID_ITF_PROTOCOL_KEYBOARD, 0,
    9, HID_DESC_TYPE_HID, U16_TO_U8S_LE(0x0111), HID_LOCAL_US, 1, HID_DESC_TYPE_REPORT, U16_TO_U8S_LE(sizeof keyboard),
    7, TUSB_DESC_ENDPOINT, 0x83, TUSB_XFER_INTERRUPT, U16_TO_U8S_LE(8), 5};
uint8_t const *tud_descriptor_configuration_cb(uint8_t i) { return cfg; }

static const char *const strs[] = {"", "Pico", "Pico Shortcut"};
uint16_t const *tud_descriptor_string_cb(uint8_t i, uint16_t lang) {
    static uint16_t buf[32];
    size_t n = 1;
    if (i == 0) buf[1] = 0x0409;
    else {
        if (i >= TU_ARRAY_SIZE(strs)) return NULL;
        n = strlen(strs[i]);
        for (size_t k = 0; k < n; k++) buf[1 + k] = strs[i][k];
    }
    buf[0] = (TUSB_DESC_STRING << 8) | (2 * n + 2);
    return buf;
}
uint16_t tud_hid_get_report_cb(uint8_t itf, uint8_t id, hid_report_type_t type, uint8_t *b, uint16_t n) { return 0; }
void tud_hid_set_report_cb(uint8_t itf, uint8_t id, hid_report_type_t type, uint8_t const *b, uint16_t n) {}
