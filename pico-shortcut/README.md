# Pico shortcut key

The Pico acts as a small keyboard.

- White BOOTSEL button: types Cmd+; which starts and stops dictation in Deepgram Saga
- Short tap anywhere on the left edge (USB at the top): presses Enter, and the green light blinks. Brushing it, holding the board, or touching both edges does nothing.


- Put it on the Pico: `./flash.sh` (builds it too; uses the tools in `../pico-doom/tools`)
- Use another shortcut: change `BUTTON` or `SEND` at the top of `main.c`, then run `./flash.sh`
- Don't hold the button while plugging the Pico in: that starts flashing mode instead
