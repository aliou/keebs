# aliou/keebs

QMK external userspace: `keyboards/` overlays a pinned, read-only copy of
upstream `qmk_firmware` fetched by `flake.nix`. Read this before touching
build, flash, or patch logic. Keyboards, DFU entry steps, and the firmware
update procedure are in `README.md`; dated investigations are indexed in
`docs/README.md`.

## Firmware and patches

- Never fork `qmk_firmware` or add it as a submodule. Firmware changes go
  through `patches/`.
- Custom (non-upstream) keyboards such as the NEO65 ship through
  `patches/0002`, not the `keyboards/` overlay. Patch 0002 must stay purely
  additive (new files only, no edits to `quantum/` or `tmk_core/`) so it
  cannot bitrot. Regenerate it with `scripts/regen-wireless-patch.sh` from
  `vendor/edthu-wireless/`; do not hand-edit it.
- `patches/0001` uses make's `-` prefix only on the firmware-root copy steps
  that fail against the read-only store. Do not widen it: every other build
  error must stay visible.

## Environment

All QMK state is pinned to `$PWD` by the flake devShell (via direnv or
`nix develop`). Never write to `~/.config/qmk` or
`~/Library/Application Support/qmk`. `bin/qmk` injects `BUILD_DIR` and
`SKIP_GIT=1`, so any warning during a build is real.

Build and flash through `just` (`just --list`). Prefer the `*-flash-auto`
recipes: they compile, wait for DFU, and flash in one step. DFU entry is a
physical action; give the user the steps from `README.md`.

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
