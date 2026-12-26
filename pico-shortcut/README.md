# Pico shortcut key

The Pico acts as a small keyboard. Clicking the white BOOTSEL button types Cmd+; which starts and stops dictation in Deepgram Saga.

- Put it on the Pico: `./flash.sh` (builds it too; uses the tools in `../pico-doom/tools`)
- Use another shortcut: change `MODIFIER` and `KEY` at the top of `main.c`, then run `./flash.sh`
- Don't hold the button while plugging the Pico in: that starts flashing mode instead
