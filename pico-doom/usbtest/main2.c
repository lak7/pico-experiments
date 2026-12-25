// Speed test for the DOOM build's own USB driver. Same stream and commands as main.c.
#include <string.h>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include "hardware/irq.h"
#include "hardware/watchdog.h"
#include "usbcdc.h"
#define W 320
#define H 200
static uint8_t fb[W * H];
static volatile bool heard, playing, ready;
void usbcdc_rx(uint8_t c) {
    heard = true;
    if (c == 'R') reset_usb_boot(0, 0);
    if (c == 'p') playing = true;
    if (c == 's') playing = false;
}
static void put(const void *data, uint n) {
    const uint8_t *p = data;
    uint32_t at = usbcdc_head & (USBCDC_RING_SIZE - 1), first = MIN(n, USBCDC_RING_SIZE - at);
    memcpy(usbcdc_ring + at, p, first);
    memcpy(usbcdc_ring, p + first, n - first);
    usbcdc_head += n;
}
static void head(uint8_t type, uint16_t len) { uint8_t h[4] = {0xD0, type, len & 255, len >> 8}; put(h, 4); }
static uint32_t t;
static int y = -1;
static void __not_in_flash_func(refill)(void) {
    if (!playing || !usbcdc_open()) { y = -1; return; }
    uint32_t head_was = usbcdc_head;
    while (usbcdc_space() >= 800) {
        if (y < 0) {
            if (!ready) break;
            uint8_t f[8] = {'D', 'O', 'O', 'M', t, t >> 8, t >> 16, t >> 24};
            head(1, 8); put(f, 8);
            if (t % 16 == 0) { head(2, 768); for (int i = 0; i < 256; i++) { uint8_t c[3] = {i, i * 5 / 8, 255 - i}; put(c, 3); } }
            y = 0;
        } else if (y < H) {
            uint8_t r[2] = {y, 1};
            head(3, 2 + W); put(r, 2); put(fb + y * W, W); y++;
        } else { head(5, 0); y = -1; ready = false; }
    }
    if (usbcdc_head != head_was) usbcdc_kick();
}
int main(void) {
    if (watchdog_enable_caused_reboot()) reset_usb_boot(0, 0);
    watchdog_enable(4000, true);        // first of all, so that no crash can lock us out
    vreg_set_voltage(VREG_VOLTAGE_1_30);
    busy_wait_us(1000);
    set_sys_clock_khz(240000, true);
    gpio_init(25); gpio_set_dir(25, GPIO_OUT);
    irq_set_exclusive_handler(USBCDC_REFILL_IRQ, refill);
    irq_set_priority(USBCDC_REFILL_IRQ, 0xc0);
    irq_set_enabled(USBCDC_REFILL_IRQ, true);
    usbcdc_reset();
    usbcdc_init();
    while (1) {
        watchdog_update();
        if (!heard && time_us_64() > 120000000) reset_usb_boot(0, 0);
        if (ready) { if (!playing) ready = false; continue; }
        t++;
        uint8_t *p = fb;
        for (int yy = 0; yy < H; yy++) for (int x = 0; x < W; x++) *p++ = (uint8_t) ((x + t * 3) ^ (yy + t));
        int bx = t * 5 % (W - 40), by = t * 3 % (H - 40);
        for (int yy = by; yy < by + 40; yy++) memset(fb + yy * W + bx, 255, 40);
        gpio_put(25, t & 8);
        ready = true;
        irq_set_pending(USBCDC_REFILL_IRQ);
    }
}
