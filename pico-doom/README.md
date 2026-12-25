# DOOM on a Raspberry Pi Pico

DOOM runs on the Pico. The picture and sound go over USB to a page on the Mac; the bare edge pins are the controls.

- Play: `uv run play.py` (opens http://localhost:8766, Ctrl+C stops it)
- Put DOOM on the Pico: `./flash-doom.sh --with-data` (wipes saved games; leave out `--with-data` to update only the program)
- Change the code in `doom/`, then `./run.sh` builds and loads it
- Go back to MicroPython and the piano: `./flash.sh backup/micropython-piano-flash.uf2`

Touch pins, USB at the top. Left edge, going down: Forward, Left, Right, Back, Menu. Right edge, going up: Use (hold it to change weapon), Fire.
Leave the top right alone: the Pico's reset pin is there, and a finger on it restarts the game.
Keyboard: arrows, X or Ctrl to fire, Space to open, Enter and Esc for menus.

Notes
- 240 MHz, not the usual 270: this board's flash chip misreads above 125 MHz, and it runs at half the CPU clock.
- If the Pico stops answering: unplug it, hold BOOTSEL while plugging it in, then flash again.
- Based on https://github.com/kilograham/rp2040-doom (branch rp2), without multiplayer or the self-playing demos.
- `doom/` is that repository at commit 29a453c plus `doom-changes.patch`; the patch is what is saved in git here. To set it up again:
  `git clone -b rp2 https://github.com/kilograham/rp2040-doom doom && cd doom && git checkout 29a453c && git apply ../doom-changes.patch`
- `tools/` (compiler, Pico SDK 2.3.1, pico-extras, picotool) and `build/` are not saved in git.
