---
name: updating-firmware-source
description: Bump the pinned qmk_firmware rev in keebs.json and fix our NEO65 board and wireless driver against the new QMK. Use when updating QMK to a newer upstream commit or release.
---

# Updating the QMK rev

QMK is a local checkout in `.qmk/`, pinned by `qmk.rev` in `keebs.json`
and managed by `bin/keebs`. Our non-upstream code
(`keyboards/neo/neo65_trimode/`, `drivers/wireless/`) builds against it.

1. Pick the target. Prefer the latest release tag:
   `git ls-remote --tags https://github.com/qmk/qmk_firmware | grep -E 'refs/tags/[0-9]+\.[0-9]+\.[0-9]+$' | sort -t/ -k3 -V | tail -1`.
   Record the commit SHA it points to.
2. Baseline: `just clean && just build`, then copy the `*.bin` images to
   `/tmp/qmk-before/`.
3. Set `qmk.rev` in `keebs.json` to the new SHA. `just setup` fetches it.
4. `just clean && just build`. Fix compile errors in our code, not in
   `.qmk/`. QMK's breaking changes are listed in `.qmk/docs/ChangeLog/`.
5. Images will differ (new QMK code). Check behavior on hardware:
   - every board types and its layers work;
   - NEO65: `Fn+Tab` USB <-> BT1 reconnects; for wireless driver changes,
     run the `bt_soak` harness (`scripts/neo65-run.sh`, see
     `docs/2026-12-05-neo65-bt-reconnect/README.md`).
6. Commit `keebs.json` and any code fixes as `chore: bump qmk_firmware to <short sha>`.

Rollback: restore the old `qmk.rev` and run `just setup`.
