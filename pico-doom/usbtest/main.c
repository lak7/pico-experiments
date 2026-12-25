// USB speed test, using the same record stream as DOOM will.
// Record: 0xD0, type, length (16-bit LE), payload.
// From the Mac: 'p' = play moving picture, 's' = stop, 'R' = go to BOOTSEL.
// Three ways back to BOOTSEL without the button: 'R', opening the port at 1200 baud,
// or nothing being received for 2 minutes after start-up.
#include <string.h>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/watchdog.h"
#include "tusb.h"
#define W 320
#define H 200
#define ROWS 8
static uint8_t fb[W * H];
static uint8_t rec[4 + 768];
static bool heard;

static void draw(uint32_t t) {
    uint8_t *p = fb;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) *p++ = (uint8_t) ((x + t * 3) ^ (y + t));
    int bx = t * 5 % (W - 40), by = t * 3 % (H - 40);
    for (int y = by; y < by + 40; y++) memset(fb + y * W + bx, 255, 40);
}
void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *c) {
    if (c->bit_rate == 1200) reset_usb_boot(0, 0);
}
static bool playing;
static void service(void) {
    watchdog_update();
    tud_task();
    if (tud_cdc_available()) {
        int c = tud_cdc_read_char();
        heard = true;
        if (c == 'R') reset_usb_boot(0, 0);
        if (c == 'p') playing = true;
        if (c == 's') playing = false;
    }
    if (!heard && time_us_64() > 120000000) reset_usb_boot(0, 0);
}
static void send(const uint8_t *p, uint32_t n) {
    while (n && tud_cdc_connected()) {
        uint32_t k = tud_cdc_write(p, n);
        p += k; n -= k;
        service();
    }
}
static void head(uint8_t type, uint16_t len) {
    uint8_t h[4] = {0xD0, type, len & 255, len >> 8};
    send(h, 4);
}
int main(void) {
    if (watchdog_enable_caused_reboot()) reset_usb_boot(0, 0);
    tusb_init();
    gpio_init(25); gpio_set_dir(25, GPIO_OUT);
    watchdog_enable(4000, true);
    for (uint32_t t = 0;;) {
        service();
        if (!playing || !tud_cdc_connected()) continue;
        draw(t);
        gpio_put(25, t & 8);
        uint8_t f[8] = {'D', 'O', 'O', 'M', t, t >> 8, t >> 16, t >> 24};
        head(1, 8); send(f, 8);
        if (t % 32 == 0) {
            head(2, 768);
            for (int i = 0; i < 256; i++) { rec[3 * i] = i; rec[3 * i + 1] = i * 5 / 8; rec[3 * i + 2] = 255 - i; }
            send(rec, 768);
        }
        for (int y = 0; y < H; y += ROWS) {
            uint8_t r[2] = {y, ROWS};
            head(3, 2 + ROWS * W); send(r, 2); send(fb + y * W, ROWS * W);
        }
        head(5, 0);
        t++;
    }
}
