// The Pico as a one-key keyboard: clicking the white BOOTSEL button types a shortcut.
// Ways back to flashing mode without unplugging: 'R' or 1200 baud on the serial port, or two crashes in a row.
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/gpio.h"
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/sio.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "tusb.h"

// Cmd+; starts and stops dictation in Deepgram Saga (its default shortcut).
#define MODIFIER KEYBOARD_MODIFIER_LEFTGUI
#define KEY HID_KEY_SEMICOLON

#define LED 25
#define POLL_MS 5
#define STEADY 4                    // readings in a row before a change counts
#define STEP_MS 15

// The button hangs on the flash chip's select pin: let go of the pin for a moment and see if it's pulled low.
// Flash can't be read meanwhile, so this runs from RAM with interrupts off.
static bool __no_inline_not_in_flash_func(button_down)(void) {
    uint32_t irq = save_and_disable_interrupts();
    hw_write_masked(&ioqspi_hw->io[1].ctrl, GPIO_OVERRIDE_LOW << IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_BITS);
    for (volatile int i = 0; i < 1000; i++);
    bool down = !(sio_hw->gpio_hi_in & (1u << 1));
    hw_write_masked(&ioqspi_hw->io[1].ctrl, GPIO_OVERRIDE_NORMAL << IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_BITS);
    restore_interrupts(irq);
    return down;
}

// Modifier first, then the key, then let go in reverse, like a hand would.
static const struct { uint8_t modifier, key; } steps[] = {{MODIFIER, 0}, {MODIFIER, KEY}, {MODIFIER, 0}, {0, 0}};
static uint step = count_of(steps);

static void say(const char *s) {
    if (tud_cdc_connected()) { tud_cdc_write_str(s); tud_cdc_write_flush(); }
}

void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *c) {
    if (c->bit_rate == 1200) reset_usb_boot(0, 0);
}

int main(void) {
    bool crashed = watchdog_enable_caused_reboot();
    uint crashes = crashed ? watchdog_hw->scratch[0] + 1 : 0;
    watchdog_hw->scratch[0] = crashes;
    if (crashes >= 2) reset_usb_boot(0, 0);
    watchdog_enable(4000, true);
    gpio_init(LED);
    gpio_set_dir(LED, GPIO_OUT);
    tusb_init();

    absolute_time_t next_poll = get_absolute_time(), next_step = next_poll;
    bool down = false;
    uint steady = 0;
    while (true) {
        watchdog_update();
        if (time_us_64() > 30000000) watchdog_hw->scratch[0] = 0;       // running fine
        tud_task();
        if (tud_cdc_available() && tud_cdc_read_char() == 'R') reset_usb_boot(0, 0);

        if (time_reached(next_poll)) {
            next_poll = make_timeout_time_ms(POLL_MS);
            steady = button_down() != down ? steady + 1 : 0;
            if (steady == STEADY) {
                steady = 0;
                down = !down;
                gpio_put(LED, down);
                say(down ? "down\r\n" : "up\r\n");
                if (down && step == count_of(steps) && tud_mounted()) step = 0;
            }
        }
        if (step < count_of(steps) && time_reached(next_step) && tud_hid_ready()) {
            uint8_t keys[6] = {steps[step].key};
            if (tud_hid_keyboard_report(0, steps[step].modifier, keys)) {
                next_step = make_timeout_time_ms(STEP_MS);
                if (++step == count_of(steps)) say("sent\r\n");
            }
        }
    }
}
