#!/bin/sh
# Builds the shortcut key and puts it on the Pico. Uses the tools in ../pico-doom/tools.
cd "$(dirname "$0")" || exit 1
D=$(cd ../pico-doom && pwd); T=$D/tools
export PATH=$T/venv/bin:$T/arm-gcc/bin:$PATH PICO_SDK_PATH=$T/pico-sdk
{ [ -f build/build.ninja ] || cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DPICO_BOARD=pico \
    -DPICO_TOOLCHAIN_PATH=$T/arm-gcc -Dpicotool_DIR=$T/picotool/picotool; } > build.log 2>&1 && ninja -C build >> build.log 2>&1 \
  || { grep -E 'error|undefined' build.log | head; tail -5 build.log; exit 1; }
[ "$1" = --build-only ] || "$D/flash.sh" "$PWD/build/shortcut.uf2"
