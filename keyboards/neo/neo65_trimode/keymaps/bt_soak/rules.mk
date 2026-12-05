VIA_ENABLE = no
LTO_ENABLE = no
CONSOLE_ENABLE = no
RAW_ENABLE = yes
EXTRALDFLAGS += -Wl,--wrap=uart_transmit -Wl,--wrap=uart_read -Wl,--wrap=md_devs_change -Wl,--wrap=suspend_wakeup_init -Wl,--wrap=host_keyboard_send
