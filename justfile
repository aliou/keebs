# aliou/keebs -- boards are listed in keebs.json. Run inside the devShell.

_default:
    @just --list

# Clone or update .qmk at the pinned QMK rev and link our keyboards into it.
setup:
    bin/keebs setup

# Build one board (optionally a non-default keymap), or every board.
build board="" keymap="":
    bin/keebs build {{board}} {{keymap}}

# Build if stale, print DFU steps, wait for the bootloader, and flash.
flash board keymap="":
    bin/keebs flash {{board}} {{keymap}}

# Remove build intermediates and firmware images.
clean:
    bin/keebs clean
