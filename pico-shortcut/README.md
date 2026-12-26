# Pico shortcut key

The Pico acts as a small keyboard.

- White BOOTSEL button: types Cmd+; which starts and stops dictation in Deepgram Saga
- Short tap on the right edge (USB at the top): presses Enter, and the green light blinks. Brushing it or holding the board does nothing.
- Left edge: free for now
- Green light: steady while any Claude Code session is working, blinking very fast while any needs an approval or an answer, off otherwise. Pressing something flips it for a moment.

The right edge also has the Pico's reset pin (11th from the USB end) and power switch pin (4th). A finger there can restart the Pico; tape over them prevents it. The other pins in the top 6 are power pins and can't feel touch.


- Put it on the Pico: `./flash.sh` (builds it too; uses the tools in `../pico-doom/tools`)
- Use another shortcut: change `BUTTON` or `SEND` at the top of `main.c`, then run `./flash.sh`
- Don't hold the button while plugging the Pico in: that starts flashing mode instead

The light needs a small helper on the Mac, which starts at login: `./light.sh install`, `./light.sh status`, `./light.sh remove`.
It reads the status that each Claude Code session keeps in `~/.claude/sessions`. Those files aren't an official interface, so an update could change them; `claude agents --json` is the official way to get the same status.
The helper runs `light.py` from this folder, so run `./light.sh install` again if the folder moves.
