#pragma once
#include <stdint.h>
#include <stdbool.h>
#define TOUCH_KEYS 8
#define TOUCH_LEFT 0x1f             // the keys on each edge, with USB at the top
#define TOUCH_RIGHT 0xe0
void touch_init(void);
void touch_tick(void);              // about every millisecond; collects and starts readings
bool touch_update(void);            // after touch_tick; true once per full scan (about 7 ms)
extern uint8_t touch_held;                     // one bit per key
extern int16_t touch_level[TOUCH_KEYS];        // in 1/32 counts
