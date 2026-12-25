# Touch piano for a bare Raspberry Pi Pico: the metal pins on the edges are the keys.
#
# A PIO state machine charges each pin, lets go, and times how long the chip's
# internal pull-down takes to drain it. A finger adds capacitance, so it takes longer.
import time
import rp2
import machine
from machine import Pin, mem32

# Pins that make up each key. With USB at the top: 0-4 go down the left edge,
# 5-7 go up the right edge.
KEYS = (
    (0, 1), (2, 3, 4, 5), (6, 7, 8, 9), (10, 11, 12, 13), (14, 15),
    (16, 17), (18, 19, 20, 21), (26, 27, 28),
)
PINS = tuple(p for key in KEYS for p in key)
EDGE_STARTS = (0, 5)
EDGE_ENDS = (4, 7)

REPS = 32          # drains per reading
BUDGET = 8000      # most counts one reading may use, which also acts as a timeout
PRESS = 4.0        # extra counts, summed over a key's pins, that mean "touched"
RELEASE = 2.0
STUCK_MS = 15000   # recalibrate a key that has been held this long

_EXECCTRL, _PINCTRL = 0x502000CC, 0x502000DC


@rp2.asm_pio(set_init=rp2.PIO.IN_LOW)
def _drain():
    pull(block)
    mov(y, osr)               # repetitions - 1
    pull(block)
    mov(x, osr)               # count budget
    label("rep")
    set(pins, 1)
    set(pindirs, 1) [31]      # charge
    nop() [31]
    set(pindirs, 0)           # let go
    label("loop")
    jmp(pin, "high")
    jmp(y_dec, "rep")         # drained: next repetition
    jmp("out")
    label("high")
    jmp(x_dec, "loop")        # falls through, wrapping x, when the budget runs out
    label("out")
    mov(isr, x)
    push(block)


def setup():
    global _sm
    _sm = rp2.StateMachine(0, _drain, freq=machine.freq(), set_base=Pin(0), jmp_pin=Pin(0))
    for p in PINS:
        Pin(p, Pin.IN, Pin.PULL_DOWN)
        mem32[0x40014004 + 8 * p] = 6      # hand the pin to PIO0
    _sm.active(1)


def read(p):
    mem32[_EXECCTRL] = (mem32[_EXECCTRL] & ~(31 << 24)) | (p << 24)
    mem32[_PINCTRL] = (mem32[_PINCTRL] & ~(31 << 5)) | (p << 5)
    _sm.put(REPS - 1)
    _sm.put(BUDGET)
    left = _sm.get() & 0xFFFFFFFF
    return (BUDGET - left if left <= BUDGET else BUDGET) / REPS


def run():
    led = Pin("LED", Pin.OUT, value=0)
    setup()
    base = {p: sum(read(p) for _ in range(20)) / 20 for p in PINS}
    n = len(KEYS)
    level = [0.0] * n
    held = [False] * n
    since = [0] * n
    button = False
    last_report = last_button = time.ticks_ms()
    print("READY")

    while True:
        now = time.ticks_ms()
        for k in range(n):
            total = 0
            for p in KEYS[k]:
                raw = read(p)
                d = raw - base[p]
                if d > 0:
                    total += d
                if not held[k]:            # follow slow drift, and drops quickly
                    base[p] += d * (0.002 if d > 0 else 0.1)
            level[k] += (total - level[k]) * 0.5

        for k in range(n):
            near = max(0 if k in EDGE_STARTS else level[k - 1],
                       0 if k in EDGE_ENDS else level[k + 1])
            if held[k]:
                stuck = time.ticks_diff(now, since[k]) > STUCK_MS
                if stuck:
                    for p in KEYS[k]:
                        base[p] = read(p)
                    level[k] = 0
                if stuck or level[k] < RELEASE or level[k] < near * 0.35:
                    held[k] = False
                    print("U%d" % k)
            elif level[k] >= PRESS and level[k] >= near * 0.6:
                held[k] = True
                since[k] = now
                print("D%d" % k)
        led.value(any(held))

        if time.ticks_diff(now, last_button) > 40:
            last_button = now
            b = bool(rp2.bootsel_button())
            if b and not button:
                print("B")
            button = b

        if time.ticks_diff(now, last_report) > 40:
            last_report = now
            print("L" + ",".join("%.1f" % v for v in level))
