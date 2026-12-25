#!/bin/sh
# Once the Pico is in BOOTSEL mode: put the known-good test in flash, then run the risky tests from RAM.
cd "$(dirname "$0")/.." || exit 1
PT=tools/picotool/picotool/picotool; PY=tools/venv/bin/python; B=build/usbtest
wait_serial() { for i in $(seq 20); do ls /dev | grep -q cu.usbmodem && { sleep 1; return 0; }; sleep 0.5; done; echo "no serial port"; return 1; }
i=0; until $PT info >/dev/null 2>&1; do i=$((i+1)); [ $i -gt 1700 ] && { echo "gave up waiting"; exit 1; }; sleep 2; done
echo "BOOTSEL seen"; ./flash.sh $B/usbtest.uf2; wait_serial || exit 1
./flash.sh $B/hwtest.uf2; wait_serial && $PY - <<'P'
import glob, serial, time
s = serial.Serial(glob.glob('/dev/cu.usbmodem*')[0], 115200, timeout=1); t = time.time(); out = b''
while time.time() - t < 60 and b'done' not in out:
    try: out += s.read(200)
    except serial.SerialException as e: print('lost the board:', e); break
print(out.decode(errors='replace'))
P
sleep 3; ./flash.sh $B/usbtest2_ram.uf2; wait_serial && $PY usbtest/bench.py
