// NEO65 Bluetooth diagnostic keymap: automated USB <-> BT1 cycles with a
// UART wire trace of every WB32 <-> CH582F frame, controlled over raw HID
// by scripts/neo65-ctl.py. Not for daily use.

#include QMK_KEYBOARD_H
#include "wireless.h"
#include "module.h"
#include <stdio.h>
#include <stdarg.h>
#include "usb_main.h"
#include "raw_hid.h"

void md_send_devinfo(const char *name);
void replaced_hid_send(uint8_t *data, uint8_t length);

enum { USB_BT1_TOG = SAFE_RANGE };

static void lprintf(const char *fmt, ...) {
    char    line[200];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0 || get_transport() != TRANSPORT_USB) return;
    if (n >= (int)sizeof(line)) n = sizeof(line) - 1;
    for (int off = 0; off < n || off == 0; off += 31) {
        uint8_t rep[32] = {0xFE};
        int     c       = n - off > 31 ? 31 : n - off;
        memcpy(&rep[1], &line[off], c);
        replaced_hid_send(rep, 32);
        if (n == 0) break;
    }
}

#define TR_MAX 400

typedef struct {
    uint16_t t;
    uint8_t  dir;
    uint8_t  n;
    uint8_t  b[4];
} tr_ev_t;

static tr_ev_t  tr[TR_MAX];
static uint16_t tr_n;
static uint16_t tr_drop;
static uint32_t tr_t0;

static void tr_add(uint8_t dir, const uint8_t *b, uint8_t n) {
    uint16_t t = (uint16_t)timer_elapsed32(tr_t0);
    if (dir == 'R' && tr_n && tr[tr_n - 1].dir == 'R' && tr[tr_n - 1].t == t && tr[tr_n - 1].n < 4) {
        tr[tr_n - 1].b[tr[tr_n - 1].n++] = b[0];
        return;
    }
    if (tr_n >= TR_MAX) {
        tr_drop++;
        return;
    }
    tr_ev_t *e = &tr[tr_n++];
    e->t       = t;
    e->dir     = dir;
    e->n       = n > 4 ? 4 : n;
    for (uint8_t i = 0; i < e->n; i++) e->b[i] = b[i];
}

static void tr_reset(void) {
    tr_n    = 0;
    tr_drop = 0;
    tr_t0   = timer_read32();
}

void    __real_uart_transmit(const uint8_t *data, uint16_t length);
uint8_t __real_uart_read(void);

void __wrap_uart_transmit(const uint8_t *data, uint16_t length) {
    uint8_t h[4] = {data[0], length > 1 ? data[1] : 0, length > 2 ? data[2] : 0, (uint8_t)length};
    tr_add('T', h, 4);
    __real_uart_transmit(data, length);
}

uint8_t __wrap_uart_read(void) {
    uint8_t b = __real_uart_read();
    tr_add('R', &b, 1);
    return b;
}

void __real_md_devs_change(uint8_t devs, bool reset);
void __wrap_md_devs_change(uint8_t devs, bool reset) {
    extern host_driver_t wireless_driver;
    uint8_t h[4] = {devs, reset, get_transport(), host_get_driver() == &wireless_driver};
    tr_add('D', h, 4);
    __real_md_devs_change(devs, reset);
}

void __real_suspend_wakeup_init(void);
void __wrap_suspend_wakeup_init(void) {
    uint8_t h[1] = {0};
    tr_add('S', h, 1);
    __real_suspend_wakeup_init();
}

void __real_host_keyboard_send(report_keyboard_t *r);
void __wrap_host_keyboard_send(report_keyboard_t *r) {
    uint8_t h[1] = {wireless_get_current_devs()};
    tr_add('K', h, 1);
    __real_host_keyboard_send(r);
}

enum { SK_IDLE, SK_USB, SK_BT, SK_BT_UP, SK_BT_FOR };

static struct {
    uint8_t  phase;
    uint16_t cycle;
    uint16_t cycles;
    uint16_t hold_ms;
    uint16_t usb_ms;
    uint16_t early_ms;
    uint16_t bt_for_ms;
    uint32_t t;
    uint32_t conn_ms;
    uint32_t tap_t;
    bool     dumped;
    bool     tapped;
    bool     early_done;
    bool     have_trace;
    bool     last_ok;
    uint16_t pass;
    uint16_t fail;
} sk = {.cycles = 20, .hold_ms = 1500, .usb_ms = 300};

#define SK_BT_TIMEOUT_MS 25000

static void sk_to(uint8_t phase) {
    sk.phase = phase;
    sk.t     = timer_read32();
}

static void go_usb(void) {
    wireless_devs_change(wireless_get_current_devs(), DEVS_USB, false);
}

static void go_bt1(void) {
    tr_reset();
    sk.have_trace = true;
    wireless_devs_change(wireless_get_current_devs(), DEVS_BT1, false);
}

static void dump_trace(void) {
    lprintf("TRACE begin cycle=%u ok=%u conn_ms=%lu n=%u drop=%u\n", sk.cycle, sk.last_ok, sk.conn_ms, tr_n, tr_drop);
    for (uint16_t i = 0; i < tr_n; i += 6) {
        char buf[180];
        int  o = snprintf(buf, sizeof(buf), "TRACE");
        for (uint16_t j = i; j < i + 6 && j < tr_n; j++) {
            o += snprintf(buf + o, sizeof(buf) - o, " %u%c", tr[j].t, tr[j].dir);
            for (uint8_t k = 0; k < tr[j].n; k++) o += snprintf(buf + o, sizeof(buf) - o, "%02X", tr[j].b[k]);
        }
        lprintf("%s\n", buf);
    }
    lprintf("TRACE end\n");
    sk.have_trace = false;
}

static void sk_end_bt(bool ok) {
    sk.last_ok = ok;
    if (ok) sk.pass++; else sk.fail++;
    sk_to(SK_USB);
    sk.dumped = false;
    sk.tapped = false;
    go_usb();
}

void matrix_scan_user(void) {
    static bool booted;
    if (!booted && timer_read32() > 1500) {
        booted = true;
        if (wireless_get_current_devs() != DEVS_USB) go_usb();
    }
    uint32_t el = timer_elapsed32(sk.t);
    switch (sk.phase) {
        case SK_USB:
            if (!sk.dumped && USB_DRIVER.state == USB_ACTIVE && el >= 1000) {
                sk.dumped = true;
                if (sk.have_trace) {
                    lprintf("SOAK cycle=%u ok=%u conn_ms=%lu pass=%u fail=%u\n", sk.cycle, sk.last_ok, sk.conn_ms, sk.pass, sk.fail);
                    dump_trace();
                    sk.cycle++;
                }
                if (sk.cycle >= sk.cycles) {
                    lprintf("SOAK done pass=%u fail=%u\n", sk.pass, sk.fail);
                    sk.phase = SK_IDLE;
                    break;
                }
                sk.t = timer_read32();
            }
            if (sk.dumped && timer_elapsed32(sk.t) >= sk.usb_ms) {
                sk.conn_ms    = 0;
                sk.early_done = false;
                sk_to(SK_BT);
                go_bt1();
            }
            break;
        case SK_BT:
            if (*md_getp_state() == MD_STATE_CONNECTED) {
                sk.conn_ms = el;
                tap_code(KC_F24);
                sk_to(SK_BT_UP);
                break;
            }
            if (sk.early_ms && el >= sk.early_ms && timer_elapsed32(sk.tap_t) >= sk.early_ms) {
                sk.tap_t = timer_read32();
                tap_code(KC_F24);
            }
            if (el >= SK_BT_TIMEOUT_MS) sk_end_bt(false);
            break;
        case SK_BT_UP:
            if (el >= sk.hold_ms) sk_end_bt(true);
            break;
        case SK_BT_FOR:
            if (el >= sk.bt_for_ms) {
                sk_to(SK_USB);
                sk.dumped = false;
                sk.cycles = sk.cycle + 1;
                sk.last_ok = *md_getp_state() == MD_STATE_CONNECTED;
                go_usb();
            }
            break;
    }
}

static uint16_t rd16(uint8_t *d) {
    return d[0] | (d[1] << 8);
}

void raw_hid_receive(uint8_t *data, uint8_t length) {
    uint8_t cmd = data[0];
    switch (cmd) {
        case 0x01:
            sk.cycles   = rd16(&data[1]);
            sk.hold_ms  = rd16(&data[3]);
            sk.usb_ms   = rd16(&data[5]);
            sk.early_ms = rd16(&data[7]);
            sk.cycle = sk.pass = sk.fail = 0;
            sk.have_trace = false;
            sk.dumped     = true;
            sk_to(SK_USB);
            sk.t -= sk.usb_ms;
            break;
        case 0x02:
            sk.phase = SK_IDLE;
            break;
        case 0x03:
            reset_keyboard();
            break;
        case 0x04:
            wireless_devs_change(wireless_get_current_devs(), DEVS_BT1, false);
            md_send_devctrl(MD_SND_CMD_DEVCTRL_PAIR);
            break;
        case 0x05:
            wireless_devs_change(wireless_get_current_devs(), DEVS_BT1, false);
            md_send_devctrl(MD_SND_CMD_DEVCTRL_CLEAN);
            md_send_devinfo(MD_BT_NAME);
            md_send_devctrl(MD_SND_CMD_DEVCTRL_PAIR);
            break;
        case 0x06:
            sk.bt_for_ms = rd16(&data[1]);
            sk.cycle = sk.pass = sk.fail = 0;
            sk_to(SK_BT_FOR);
            go_bt1();
            break;
    }
    if (get_transport() != TRANSPORT_USB) return;
    data[1] = sk.phase;
    data[2] = wireless_get_current_devs();
    data[3] = *md_getp_state();
    data[4] = md_get_version();
    data[5] = sk.cycle & 0xFF;
    data[6] = sk.pass & 0xFF;
    data[7] = sk.fail & 0xFF;
    replaced_hid_send(data, length);
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (keycode == USB_BT1_TOG && record->event.pressed) {
        uint8_t cur = wireless_get_current_devs();
        wireless_devs_change(cur, cur == DEVS_USB ? DEVS_BT1 : DEVS_USB, false);
        return false;
    }
    return true;
}

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
  // ── base ──────────────────────────────────────────────────────────────
  // ANSI 65% layout -- same physical key arrangement as the Mode Mirage.
  // Extra matrix positions (split backspace, ISO NUHS/NUBS) are KC_NO.
  // KC_NO is QMK's no-op (0x00): the key does nothing. It is used for
  // matrix positions that have no physical switch on this board variant.
  // KC_TRNS would fall through to the layer below; KC_NO is an active
  // "do nothing" binding.
  [0] = LAYOUT(
      KC_GRAVE, KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_MINS, KC_EQL,  KC_NO,   KC_BSPC, KC_DEL,
      KC_TAB,   KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_LBRC, KC_RBRC, KC_BSLS,          KC_PGUP,
      LCTL_T(KC_ESC),  KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT, KC_NO,   KC_ENT,           KC_PGDN,
      KC_LSFT,  KC_NO,   KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH,          KC_RSFT, KC_UP,   KC_END,
      KC_LCTL, KC_LALT, KC_LGUI,                          KC_SPC,                             MO(1)  , KC_RGUI,          KC_LEFT, KC_DOWN, KC_RGHT
  ),

  // ── FN ────────────────────────────────────────────────────────────────
  // Fn+Tab = toggle USB <-> BT1 (skips BT2/BT3/2.4G).
  // Fn+B   = QK_BOOT (enter WB32 DFU).
  // Fn+R hold = reset BT1 pairing.
  [1] = LAYOUT(
      QK_BOOT,     KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  KC_F11,  KC_F12,  KC_NO,   KC_DEL,  KC_MUTE,
      USB_BT1_TOG, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,          KC_VOLU,
      KC_TRNS,     KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_NO,   KC_TRNS,          KC_VOLD,
      KC_TRNS,     KC_NO,   KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, QK_BOOT, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,          KC_TRNS, KC_TRNS, KC_MPLY,
      KC_TRNS,     KC_TRNS, KC_TRNS,                            KC_TRNS,                            KC_TRNS, KC_TRNS,          KC_TRNS, KC_TRNS, KC_TRNS
  )
};

// vim:foldmethod=syntax tw=0 shiftwidth=2
