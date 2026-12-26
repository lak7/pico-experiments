// The bare pins along the board's edges as touch keys. From pico-doom, but driven from the main loop.
#include "pico.h"
#include "hardware/pio.h"
#include "hardware/gpio.h"
#include "hardware/clocks.h"
#include "touch.h"
#include "touch.pio.h"

#define REPS 32
#define BUDGET 8000
#define PRESS (4 * REPS)            // extra counts, added up over a key's pins, that mean "touched"
#define RELEASE (2 * REPS)
#define STUCK_SCANS 2500            // recalibrate a key held for this many scans (about 17 s)
#define SETTLE_SCANS 24

// With USB at the top: keys 0-4 go down the left edge, 5-7 go up the right edge.
// Key 7 (GP22, GP26-28) sits around RUN and 3V3_EN: a finger that also touches those can restart the Pico.
static const uint8_t pins[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 26, 27, 28};
static const uint8_t key_of[] = {0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 5, 5, 6, 6, 6, 6, 7, 7, 7, 7};
#define NPINS count_of(pins)
#define LANES 4                     // readings at once, always on pins far apart
#define PER_LANE 7

static uint16_t raw[NPINS];
static int32_t base[NPINS];         // resting value, 1/256ths
static uint8_t step;
static bool scanned;
static uint16_t scans, since[TOUCH_KEYS];
uint8_t touch_held;
int16_t touch_level[TOUCH_KEYS];

static void start(void) {
    for (uint sm = 0; sm < LANES; sm++) {
        uint i = sm * PER_LANE + step;
        if (i >= NPINS) continue;
        uint p = pins[i];
        pio0->sm[sm].execctrl = (pio0->sm[sm].execctrl & ~PIO_SM0_EXECCTRL_JMP_PIN_BITS) | p << PIO_SM0_EXECCTRL_JMP_PIN_LSB;
        pio0->sm[sm].pinctrl = (pio0->sm[sm].pinctrl & ~PIO_SM0_PINCTRL_SET_BASE_BITS) | p << PIO_SM0_PINCTRL_SET_BASE_LSB;
        pio0->txf[sm] = REPS - 1;
        pio0->txf[sm] = BUDGET;
    }
}

void touch_tick(void) {
    for (uint sm = 0; sm < LANES; sm++) {
        uint i = sm * PER_LANE + step;
        if (i >= NPINS) continue;
        if (pio0->fstat & (1u << (PIO_FSTAT_RXEMPTY_LSB + sm))) return;     // not ready yet
    }
    for (uint sm = 0; sm < LANES; sm++) {
        uint i = sm * PER_LANE + step;
        if (i >= NPINS) continue;
        uint32_t left = pio0->rxf[sm];
        raw[i] = left <= BUDGET ? BUDGET - left : BUDGET;
    }
    if (++step == PER_LANE) { step = 0; scanned = true; }
    start();
}

bool touch_update(void) {
    if (!scanned) return false;
    scanned = false;
    if (scans < SETTLE_SCANS) {     // first find out what untouched looks like
        scans++;
        for (uint i = 0; i < NPINS; i++) base[i] = scans == 1 ? raw[i] << 8 : base[i] + ((raw[i] << 8) - base[i]) / 4;
        return true;
    }
    int total[TOUCH_KEYS] = {0};
    for (uint i = 0; i < NPINS; i++) {
        int32_t d = (raw[i] << 8) - base[i];
        uint k = key_of[i];
        if (d > 0) total[k] += d >> 8;
        if (!(touch_held & (1u << k))) base[i] += d > 0 ? d >> 8 : d / 10;   // slow drift up, quick drop
    }
    for (uint k = 0; k < TOUCH_KEYS; k++) touch_level[k] += (total[k] - touch_level[k]) / 2;
    for (uint k = 0; k < TOUCH_KEYS; k++) {
        int l = touch_level[k], near = 0;
        if (k != 0 && k != 5) near = touch_level[k - 1];
        if (k != 4 && k != 7 && touch_level[k + 1] > near) near = touch_level[k + 1];
        if (touch_held & (1u << k)) {
            bool stuck = ++since[k] > STUCK_SCANS;
            if (stuck) {
                for (uint i = 0; i < NPINS; i++) if (key_of[i] == k) base[i] = raw[i] << 8;
                touch_level[k] = 0;
            }
            if (stuck || l < RELEASE || l * 20 < near * 7) touch_held &= ~(1u << k);
        } else if (l >= PRESS && l * 5 >= near * 3) {
            touch_held |= 1u << k;
            since[k] = 0;
        }
    }
    return true;
}

void touch_init(void) {
    uint offset = pio_add_program(pio0, &touch_program);
    for (uint i = 0; i < NPINS; i++) {
        gpio_pull_down(pins[i]);
        gpio_set_input_enabled(pins[i], true);
        gpio_set_function(pins[i], GPIO_FUNC_PIO0);
    }
    for (uint sm = 0; sm < LANES; sm++) {
        pio_sm_config c = touch_program_get_default_config(offset);
        sm_config_set_set_pins(&c, pins[sm * PER_LANE], 1);
        sm_config_set_jmp_pin(&c, pins[sm * PER_LANE]);
        sm_config_set_clkdiv_int_frac(&c, 1, 0);
        pio_sm_init(pio0, sm, offset, &c);
        pio_sm_set_enabled(pio0, sm, true);
    }
    start();
}
