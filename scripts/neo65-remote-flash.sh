#!/usr/bin/env bash
# Flash a NEO65 image without touching the keyboard: asks the bt_soak
# firmware to enter DFU over raw HID (needs neo65-ctl.py daemon running and
# the board on USB), then flashes with toolbox mode.
# Usage: scripts/neo65-remote-flash.sh <image.bin>
set -euo pipefail
img="$1"
python3 "$(dirname "$0")/neo65-ctl.py" stop
python3 "$(dirname "$0")/neo65-ctl.py" boot
until wb32-dfu-updater_cli -l 2>&1 | grep -q "Found DFU"; do sleep 1; done
out=$(wb32-dfu-updater_cli -t -s 0x08000000 -D "$img")
echo "$out" | grep -q "Download completed" || { echo "$out"; echo "flash failed" >&2; exit 1; }
wb32-dfu-updater_cli -R >/dev/null
echo "flashed $img"
