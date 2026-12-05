# drivers/wireless

WB32 <-> CH582F UART wireless driver (USB, BT1-3, 2.4G) used by the NEO65.
A keyboard enables it with
`include $(QMK_USERSPACE)/drivers/wireless/wireless.mk` in its `rules.mk`.

Origin: edthu/qmk_firmware `wireless` branch at `52aae31` (2025-11-06),
itself based on Su's (@isuua) Westberry wireless code. This copy is
maintained here and has diverged:

- GPIO calls use the post-2024 QMK names.
- `set_transport()` disables the old transport before enabling the new one.
- Reports sent while disconnected re-select the device at most every
  `WLS_RESELECT_INTERVAL` (`wireless_reselect()`).
- The UART retry counter caps at `MD_SEND_PKT_RETRY`.

See `docs/2026-12-05-neo65-bt-reconnect/README.md` for the reconnect
investigation behind the last three.
