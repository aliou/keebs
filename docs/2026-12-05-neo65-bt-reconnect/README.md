# NEO65 Bluetooth reconnect failures

After a USB -> BT1 switch, the NEO65 sometimes never reconnected to the
Mac: Q blinked slowly, the radio kept advertising, and only a re-pair
brought it back. The cause was in the edthu wireless code (now `drivers/wireless/`), not the
CH582F radio or macOS pairing data.

## Failure chain

```text
Fn+Tab (USB -> BT1)
  wireless_devs_change(USB, BT1)
    set_transport(WLS)
      wls_transport_enable(true)       wireless driver becomes the host driver
      usb_transport_enable(false)
        host_keyboard_send(empty)      routed to wireless_send_* while wls_devs == USB
          -> radio: select USB         (spurious, twice: keyboard + NKRO)
    md_devs_change(BT1)
      -> radio: select BT1             (sent twice when the 10 ms ACK timeout fires)
user types while the radio reconnects
  wireless_send_* / NEO65 wireless_send_nkro, state != CONNECTED
    -> radio: select BT1 on every report
       radio restarts its reconnect while macOS is mid encryption
macOS: "encryption timeout", "Will not retry"
  link dropped during HID setup -> "PeerIsNotUsingBuiltinService",
  "Cancelling Unused": macOS stops auto-reconnecting to the keyboard
```

The radio keeps advertising in that state, so it looks like a radio bug.
macOS reconnects only after something forces a connection, such as a re-pair.

## Fixes

| Bug | File | Fix |
|---|---|---|
| Wrong transport switch order | `wireless/transport.c` | Disable the old transport, then enable the new one |
| Device select re-sent on every report while disconnected | `wireless/wireless.c`, `neo65_trimode.c` | `wireless_reselect()`: at most every 5 s; NEO65 NKRO override uses it too |
| Unbounded UART retries | `wireless/module.c` | Retry counter only resets on ACK, so a frame is dropped after `MD_SEND_PKT_RETRY` |
| Re-pair kept the old bond | `neo65_trimode.c` | `CLEAN` and the device name before `PAIR` |

Upstream `edthu/qmk_firmware#wireless` and other forks of this stack
(Epomaker, linker, URX, emolitor) share these bugs. The Shortcut Bridge75
port in `emolitor/qmk_firmware#wireless-2.0` has the transport order fix.
`emolitor/WestberryTech-WB32` `docs/wireless/ch582f-protocol.md` documents
the UART protocol and the `CLEAN` before `PAIR` sequence.

## Results

Same bond, no re-pair. A cycle is USB -> BT1, hold 4 s connected, -> USB.
"Typing" taps a key every 150 ms while BT1 reconnects.

| Firmware | Cycles | Encryption failures | macOS "Will not retry" | Reconnect |
|---|---|---|---|---|
| Before fixes, typing | 20 | 31 | 18 | 0.9-1.2 s |
| After fixes, typing | 60 | 0 | 0 | 202-293 ms |
| After fixes, no typing | 30 | 2 (retried at once) | 0 | ~200 ms |

On the `aliou` keymap: Fn+Tab, radio cold boot, and the 2-minute WB32 sleep
followed by a keypress all reconnected to the bonded address.

A residual encryption failure about 0.3 s into some reconnects comes from
the radio; macOS retries it within 20 ms. The radio's own 30-minute sleep
was not tested.

## Possible reconnect failure after moving out of range

On Dec 12, 2026 at 22:51 local time, after repeated link drops, the Mac saw
the NEO65 at −88 dBm. `bluetoothd` logged `encryption timeout`, `Will not
retry`, removal of `HasBuiltinServices`, then `Cancelling Unused`. The Mac
slept overnight. On Dec 13 the keyboard was advertising; an explicit Mac
connection restored typing with the existing pairing. Weak signal is a
possible trigger. Neither sleep nor a recurrence of the USB-switch bug was
established.

**Next natural recurrence:** before plugging in USB, forcing a connection,
or resetting pairing, capture `bluetoothd` events for NEO65 BT1. Check
`pmset -g log` for sleep around the disconnect. To test range separately
from sleep, leave the keyboard at the desk and keep the Mac awake on a
trip out of range and back. On return, tap Shift once, wait five seconds,
and test typing. Record whether the Mac saw the keyboard, attempted a
reconnect, and accepted input without intervention. This test has not yet
been run.

## Test harness

The `bt_soak` keymap runs automated cycles, records every WB32 <-> CH582F
UART frame, and takes commands over raw HID, including DFU entry. With it,
only the USB cable and battery switch need a person.

```sh
just build neo bt_soak                                          # -> neo_neo65_trimode_bt_soak.bin
nix develop -c scripts/neo65-bt-soak.sh /tmp/neo65.log          # capture, keep running
scripts/neo65-run.sh /tmp/neo65.log IMAGE.bin 60 4000 150      # flash, run, summarize
scripts/neo65-trace-summary.py /tmp/neo65.log.run              # per-cycle detail
```

- `scripts/neo65-ctl.py`: raw HID daemon and commands (`soak`, `boot`,
  `bt-for`, `pair-old`, `pair-new`).
- `scripts/neo65-remote-flash.sh`: DFU over raw HID, then flash with `-t`.
- `scripts/ble-connect.py`: makes macOS connect once so each run starts from
  the same host state. Test setup only.
