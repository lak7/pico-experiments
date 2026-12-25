#!/bin/sh
# Puts DOOM on the Pico. The game data only needs loading once: ./flash-doom.sh --with-data
cd "$(dirname "$0")" || exit 1
if [ "$1" = --with-data ]; then
  # the game data, filled up to the end of the flash so that old saved games go too
  python3 -c "d = open('doom/doom1.whx', 'rb').read(); open('build/doom1-padded.bin', 'wb').write(d.ljust(0x1c0000, b'\\xff'))" || exit 1
  ./flash.sh build/doom1-padded.bin -t bin -o 0x10040000 >/dev/null
  tools/picotool/picotool/picotool reboot -u -f >/dev/null 2>&1; sleep 2
fi
./flash.sh build/doom/src/doom_tiny_stream.uf2
