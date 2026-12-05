#!/usr/bin/env bash
# Capture a NEO65 USB <-> BT1 soak run (bt_soak keymap) into one
# timestamped log: firmware SOAK and TRACE lines over raw HID (neo65-ctl.py), USB HID
# presence from ioreg, and bluetoothd LE connection events.
#
# Usage: scripts/neo65-bt-soak.sh [logfile]
# Summarize: scripts/neo65-bt-soak.sh --summary <logfile>
set -uo pipefail

if [ "${1:-}" = "--progress" ]; then
  tail -n +1 -F "$2" | grep --line-buffered 'SOAK' |
    sed -u -E 's/ fw [0-9A-F:]+: / /; s/ ver=[0-9]+//; s/ ev=.*//'
  exit 0
fi

if [ "${1:-}" = "--summary" ]; then
  log="$2"
  echo "firmware: $(grep -c 'SOAK cycle=' "$log") cycles, $(grep 'SOAK cycle=' "$log" | grep -c 'ok=0') failed"
  grep 'SOAK cycle=' "$log" | sed -E 's/.*cycle=([0-9]+) ok=([01]) conn_ms=([0-9]+) retried=([01]).*/\1 \2 \3 \4/' |
    awk '{n++; s+=$3; if ($3>m) m=$3} END {if (n) printf "conn_ms: avg=%d max=%d\n", s/n, m}'
  echo "LE HID connections by address:"
  grep 'LE HID connection complete' "$log" | grep -oE '[0-9A-F]{2}(:[0-9A-F]{2}){5}' | sort | uniq -c
  echo "encryption failures (634): $(grep -c 'status=634' "$log")"
  echo "macOS dropped auto-reconnect (Cancelling Unused): $(grep -c 'Cancelling Unused' "$log")"
  echo "macOS gave up (Will not retry): $(grep -c 'Will not retry' "$log")"
  echo "USB attach events: $(grep -c 'usb=present' "$log")"
  exit 0
fi

log="${1:-/tmp/neo65-soak-$(date +%Y%m%d-%H%M%S).log}"
echo "logging to $log"
: >"$log"

stamp() { while IFS= read -r line; do printf '%s %s %s\n' "$(date +%H:%M:%S.%3N 2>/dev/null || date +%H:%M:%S)" "$1" "$line"; done >>"$log"; }

log stream --style compact --predicate 'process == "bluetoothd"' 2>/dev/null |
  grep --line-buffered -v isLowLatencyBLEHID | grep --line-buffered -E 'DC:56:|NEO65|LE HID connection complete|LE Link disconnected|Outgoing LE Connection|encryption timeout|status=634|Will not retry|Pending connection|PeerIsNotUsingBuiltinService|Cancelling Unused' |
  stamp bt &

python3 "$(dirname "$0")/neo65-ctl.py" daemon "$log" &

(
  prev=""
  while true; do
    if ioreg -p IOUSB -w 0 -l | grep -q '"USB Product Name" = "NEO65'; then cur=present; else cur=absent; fi
    [ "$cur" != "$prev" ] && echo "usb=$cur"
    prev=$cur
    sleep 1
  done
) | stamp usb &

trap 'kill $(jobs -p) 2>/dev/null' EXIT INT TERM
wait
