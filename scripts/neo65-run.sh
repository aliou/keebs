#!/usr/bin/env bash
# One hands-free NEO65 reconnect experiment: flash an image, make sure macOS
# is auto-reconnecting, run CYCLES USB <-> BT1 cycles, and summarize.
# Needs scripts/neo65-bt-soak.sh capturing to LOG and the board on USB.
# Usage: scripts/neo65-run.sh LOG IMAGE CYCLES HOLD_MS TYPE_MS
set -euo pipefail
log=$1 img=$2 cycles=$3 hold=$4 type=$5
dir=$(dirname "$0")
"$dir/neo65-remote-flash.sh" "$img"
sleep 4
start=$(($(wc -l <"$log") + 1))
python3 "$dir/neo65-ctl.py" bt-for 15000
sleep 2
timeout 12 nix-shell -p python311Packages.pyobjc-core python311Packages.pyobjc-framework-CoreBluetooth \
  --run "python3 $dir/ble-connect.py" || true
until tail -n +"$start" "$log" | grep -q "SOAK done"; do sleep 1; done
start=$(($(wc -l <"$log") + 1))
python3 "$dir/neo65-ctl.py" soak "$cycles" "$hold" 300 "$type"
until tail -n +"$start" "$log" | grep -q "SOAK done"; do sleep 2; done
tail -n +"$start" "$log" >"$log.run"
"$dir/neo65-bt-soak.sh" --summary "$log.run"
