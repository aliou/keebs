# aliou/keebs

QMK keyboards built against a local, pinned `qmk_firmware` checkout in
`.qmk/` (gitignored). `bin/keebs` owns that checkout and every build and
flash; `keebs.json` lists the QMK rev, the boards, and the repo folders
linked into the checkout. Nix only provides the toolchain. Keyboards and
DFU entry steps are in `README.md`; dated investigations are indexed in
`docs/README.md`.

## Firmware source

- Never fork `qmk_firmware`, add it as a submodule, or edit files inside
  `.qmk/`; `just setup` resets it to the pinned rev.
- The NEO65 and its wireless driver are our own code:
  `keyboards/neo/neo65_trimode/` is the board (linked into `.qmk/`),
  `drivers/wireless/` is the WB32 <-> CH582F driver it includes. A new
  non-upstream keyboard folder needs an entry in `keebs.json` `links`.
- Never write to `~/.config/qmk` or `~/Library/Application Support/qmk`.

## Build and flash

Use `just build [board] [keymap]` and `just flash <board> [keymap]`;
boards are the keys of `keebs.json`. Flash rebuilds first, waits for the
bootloader, and flashes. DFU entry is a physical action; give the user
the `dfu` text from `keebs.json`. `just clean` removes intermediates and
images.

## NEO65 flashing

`wb32-dfu-updater_cli` needs `-t` (toolbox mode). Without it, flash read
protection silently blocks the write while the tool still prints
`Reset device completed!`. A real flash prints `Writing ... OK` and
`Download completed!`. Never add `-w` alongside `-t`; it can reset before
writing. After flashing, confirm with `wb32-dfu-updater_cli -l` that the
board re-enumerated as `NEO65`. BT pairings live in the CH582F radio, so a
WB32 reflash keeps them.

## Keymap changes

- `CTL_DBL_FN` (Ctrl on hold, macOS Globe on clean double-tap) must keep
  identical timing and behavior across every active keymap.
- Active keymaps use eager per-row debounce (`sym_eager_pr`) to fix
  mod-tap latency; read
  `docs/2026-06-19-keyboard-latency-investigation/README.md` before changing
  debounce or tapping settings.
- Update `tools/keyboard-tester/src/keyboards.ts` whenever a keymap layout
  changes. The tester has its own `tools/keyboard-tester/AGENTS.md`.
