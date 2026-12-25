#!/bin/sh
# Loads a .uf2/.elf/.bin onto the Pico, putting it into flashing mode first if it's running our firmware.
# Usage: ./flash.sh file.uf2 [more picotool load arguments]
cd "$(dirname "$0")" || exit 1
PT=tools/picotool/picotool/picotool
if ! $PT info >/dev/null 2>&1; then
  tools/venv/bin/python - <<'P'
import glob, serial, time
for p in glob.glob('/dev/cu.usbmodem*'):
    try:
        s = serial.Serial(p, 1200); time.sleep(0.3); s.close()
    except Exception: pass
P
  for i in 1 2 3 4 5 6 7 8 9 10; do sleep 0.5; $PT info >/dev/null 2>&1 && break; done
fi
$PT load -v -x "$@" 2>&1 | tail -1
