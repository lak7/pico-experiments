#!/bin/sh
# build, flash, wait for the port
cd "$(dirname "$0")" || exit 1
./build.sh | grep -E 'error|undefined|overflow'; [ "$(tail -c 200 build/doom.log | grep -c 'stopped')" = 0 ] || exit 1
./flash-doom.sh; for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do ls /dev | grep -q cu.usbmodem && break; sleep 0.5; done; sleep 0.3
