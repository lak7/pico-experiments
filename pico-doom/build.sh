#!/bin/sh
# Builds DOOM for the Pico: build/doom/src/doom_tiny_stream.uf2 (put it on the Pico with flash-doom.sh)
cd "$(dirname "$0")" || exit 1
T=$PWD/tools; export PATH=$T/venv/bin:$T/arm-gcc/bin:$PATH
[ -f build/doom/build.ninja ] || cmake -S doom -B build/doom -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DPICO_BOARD=pico \
  -DPICO_SDK_PATH=$T/pico-sdk -DPICO_EXTRAS_PATH=$T/pico-extras -DPICO_TOOLCHAIN_PATH=$T/arm-gcc \
  -Dpicotool_DIR=$T/picotool/picotool > build/doom-cfg.log 2>&1 || { tail -20 build/doom-cfg.log; exit 1; }
ninja -C build/doom doom_tiny_stream > build/doom.log 2>&1; r=$?
grep -E 'error|undefined|overflow|region' build/doom.log | cut -c1-260 | head -${1:-30}
[ $r = 0 ] && arm-none-eabi-size -A build/doom/src/doom_tiny_stream.elf | awk '$3>=268435456 && $2>0 {print $1, $2, sprintf("0x%x",$3)}'
exit $r
