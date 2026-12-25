// Runs from RAM. Checks which speeds this board's flash and CPU can manage, and prints the results.
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/clocks.h"
#include "hardware/flash.h"
#include "hardware/structs/ssi.h"
#include "hardware/structs/xip_ctrl.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"
#include "hardware/sync.h"

static uint32_t boot2[64];
#define FROM 0x8000u
#define LEN (240u * 1024)

static uint32_t sum(void) {
    const uint32_t *p = (const uint32_t *) (XIP_NOCACHE_NOALLOC_BASE + FROM);
    uint32_t a = 1, b = 0;
    for (uint i = 0; i < LEN / 4; i++) { a += p[i]; b += a ^ (a >> 7); }
    return b ^ a;
}
static void xip(uint div) {
    uint32_t s = save_and_disable_interrupts();
    ((rom_connect_internal_flash_fn) rom_func_lookup(ROM_FUNC_CONNECT_INTERNAL_FLASH))();
    ((rom_flash_exit_xip_fn) rom_func_lookup(ROM_FUNC_FLASH_EXIT_XIP))();
    ((rom_flash_flush_cache_fn) rom_func_lookup(ROM_FUNC_FLASH_FLUSH_CACHE))();
    if (!div) ((void (*)(void)) rom_func_lookup(rom_table_code('C', 'X')))();     // slow, plain reads
    else {
        ((void (*)(void)) ((uintptr_t) boot2 + 1))();
        ssi_hw->ssienr = 0;
        ssi_hw->baudr = div;
        ssi_hw->ssienr = 1;
    }
    restore_interrupts(s);
}
static uint32_t compute(void) {
    uint32_t x = 12345, y = 0;
    for (int i = 0; i < 400000; i++) { x = x * 1664525 + 1013904223; y ^= x / 7 + (x << (x >> 28)); }
    return y;
}
int main(void) {
    watchdog_enable(8000, true);
    stdio_init_all();
    while (!stdio_usb_connected()) { sleep_ms(10); if (time_us_64() < 60000000) watchdog_update(); }
    sleep_ms(300);
    uint8_t tx[4] = {0x9f}, rx[4];
    flash_do_cmd(tx, rx, 4);
    printf("flash id %02x %02x %02x, chip version %d\n", rx[1], rx[2], rx[3], rp2040_chip_version());
    xip(0);
    memcpy(boot2, (const void *) XIP_NOCACHE_NOALLOC_BASE, 252);
    uint32_t good = sum(), cgood = compute();
    printf("reference %08lx\n", good);
    static const uint16_t mhz[] = {125, 200, 240, 250, 260, 266, 270, 280, 300};
    vreg_set_voltage(VREG_VOLTAGE_1_30);
    sleep_ms(5);
    for (int i = 0; i < count_of(mhz); i++) {
        watchdog_update();
        if (!set_sys_clock_khz(mhz[i] * 1000, false)) { printf("%d MHz: not available\n", mhz[i]); continue; }
        printf("%d MHz: cpu %s", mhz[i], compute() == cgood ? "ok" : "BAD");
        for (int div = 2; div <= 4; div += 2) {
            xip(div);
            int bad = 0;
            uint32_t t = time_us_32();
            for (int k = 0; k < 10; k++) bad += sum() != good;
            t = time_us_32() - t;
            watchdog_update();
            printf("   flash /%d %s %lu kB/s", div, bad ? "BAD" : "ok", LEN * 10ull * 1000 / t);
        }
        printf("\n");
    }
    printf("done\n");
    while (1) { watchdog_update(); sleep_ms(10); if (time_us_64() > 120000000) reset_usb_boot(0, 0); }
}
