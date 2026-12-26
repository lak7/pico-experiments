// The Pico as a tiny keyboard: the white BOOTSEL button starts dictation, a tap on the right edge presses Enter.
// Its light shows what Claude Code is doing; light.py on the Mac tells it.
// Ways back to flashing mode without unplugging: 'R' or 1200 baud on the serial port, or two crashes in a row.
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/gpio.h"
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/sio.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "tusb.h"
#include "touch.h"
#include <stdio.h>

// Cmd+; starts and stops dictation in Deepgram Saga (its default shortcut).
#define BUTTON KEYBOARD_MODIFIER_LEFTGUI, HID_KEY_SEMICOLON
// Send: Enter also accepts Claude's permission prompts, so only a clean, short tap counts.
#define SEND 0, HID_KEY_ENTER
#define TAP_MIN_MS 60               // shorter is a brush
#define TAP_MAX_MS 700              // longer is holding the board
#define CLEAR_MS 200                // the edge has to have been free this long
#define AFTER_BUTTON_MS 400         // fingers steady the board around a click

#define LED 25
#define BLINK_MS 50                 // each half of a blink while Claude needs an answer
#define NEWS_MS 10000               // light off if light.py has gone quiet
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
static struct { uint8_t modifier, key; } steps[4];
static uint step = count_of(steps);

static void type(uint8_t modifier, uint8_t key) {
    if (step < count_of(steps) || !tud_mounted()) return;
    for (uint i = 0; i < count_of(steps); i++) {
        steps[i].modifier = i < 3 ? modifier : 0;
        steps[i].key = i == 1 ? key : 0;
    }
    step = 0;
}

static void say(const char *s) {
    if (tud_cdc_connected()) { tud_cdc_write_str(s); tud_cdc_write_flush(); }
}

void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *c) {
    if (c->bit_rate == 1200) reset_usb_boot(0, 0);
}

// True when the right edge has just been tapped: touched and let go, with nothing else happening meanwhile.
// The left edge may be held, to hold the board, but not let go of or grabbed around the tap.
static bool tapped(bool button) {
    static uint32_t began, ended, button_at, left_at;
    static bool touching, clean, left;
    uint32_t now = to_ms_since_boot(get_absolute_time());
    bool right = touch_held & TOUCH_RIGHT, result = false;
    if (button) button_at = now;
    if (left != !!(touch_held & TOUCH_LEFT)) {
        left = !left;
        left_at = now;
    }
    if (right && !touching) {
        began = now;
        clean = now - ended >= CLEAR_MS && now - button_at >= AFTER_BUTTON_MS && now - left_at >= CLEAR_MS;
    }
    if (button || left_at == now) clean = false;
    if (!right && touching) {
        ended = now;
        uint32_t held = now - began;
        result = clean && held >= TAP_MIN_MS && held <= TAP_MAX_MS;
        char s[40];
        snprintf(s, sizeof s, "right %u ms %s\r\n", (uint) held, result ? "tap" : clean ? "ignored" : "not clean");
        say(s);
    }
    touching = right;
    return result;
}

// 'W': Claude is working, steady. 'N': Claude needs an answer, fast blinking. 'O': off.
static char claude = 'O';
static uint32_t claude_at;

static bool claude_light(void) {
    uint32_t now = to_ms_since_boot(get_absolute_time());
    if (now - claude_at > NEWS_MS) claude = 'O';
    return claude == 'W' || (claude == 'N' && now / BLINK_MS % 2);
}

static void say_levels(void) {
    char s[64];
    int n = 0;
    for (uint k = 0; k < TOUCH_KEYS; k++) n += snprintf(s + n, sizeof s - n, "%d ", touch_level[k]);
    snprintf(s + n, sizeof s - n, "\r\n");
    say(s);
}

int main(void) {
    bool crashed = watchdog_enable_caused_reboot();
    uint crashes = crashed ? watchdog_hw->scratch[0] + 1 : 0;
    watchdog_hw->scratch[0] = crashes;
    if (crashes >= 2) reset_usb_boot(0, 0);
    watchdog_enable(4000, true);
    gpio_init(LED);
    gpio_set_dir(LED, GPIO_OUT);
    touch_init();
    tusb_init();

    absolute_time_t next_poll = get_absolute_time(), next_step = next_poll, next_touch = next_poll, light_off = next_poll;
    bool down = false;
    uint steady = 0;
    while (true) {
        watchdog_update();
        if (time_us_64() > 30000000) watchdog_hw->scratch[0] = 0;       // running fine
        tud_task();
        if (tud_cdc_available()) {
            int c = tud_cdc_read_char();
            if (c == 'R') reset_usb_boot(0, 0);
            if (c == 'T') say_levels();
            if (c == 'W' || c == 'N' || c == 'O') {
                claude = c;
                claude_at = to_ms_since_boot(get_absolute_time());
            }
        }
        if (time_reached(next_touch)) {
            next_touch = make_timeout_time_ms(1);
            touch_tick();
            if (touch_update() && tapped(down)) {
                type(SEND);
                light_off = make_timeout_time_ms(150);
            }
        }
        gpio_put(LED, claude_light() ^ (down || !time_reached(light_off)));      // a press flips it for a moment

        if (time_reached(next_poll)) {
            next_poll = make_timeout_time_ms(POLL_MS);
            steady = button_down() != down ? steady + 1 : 0;
            if (steady == STEADY) {
                steady = 0;
                down = !down;
                say(down ? "down\r\n" : "up\r\n");
                if (down) type(BUTTON);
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
