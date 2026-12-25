#include "tusb.h"
static tusb_desc_device_t const dev = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE, .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = 64, .idVendor = 0x2E8A, .idProduct = 0x000A, .bcdDevice = 0x0100,
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 0, .bNumConfigurations = 1};
uint8_t const *tud_descriptor_device_cb(void) { return (uint8_t const *) &dev; }
static uint8_t const cfg[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 250),
    TUD_CDC_DESCRIPTOR(0, 2, 0x81, 8, 0x02, 0x82, 64)};
uint8_t const *tud_descriptor_configuration_cb(uint8_t i) { return cfg; }
static const char *const strs[] = {"", "pico-doom", "Pico USB test"};
static uint16_t buf[32];
uint16_t const *tud_descriptor_string_cb(uint8_t i, uint16_t lang) {
    size_t n;
    if (i == 0) { buf[1] = 0x0409; n = 1; }
    else { if (i > 2) return NULL; n = strlen(strs[i]); for (size_t k = 0; k < n; k++) buf[1 + k] = strs[i][k]; }
    buf[0] = (TUSB_DESC_STRING << 8) | (2 * n + 2);
    return buf;
}
