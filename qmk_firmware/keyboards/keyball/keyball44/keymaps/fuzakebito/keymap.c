/*
Copyright 2022 @Yowkees
Copyright 2022 MURAOKA Taro (aka KoRoN, @kaoriya)

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include QMK_KEYBOARD_H

enum layers { BASE, MOUSE, SYMBOLS, NAV };
enum custom_keycodes { RAPID_CLICK = SAFE_RANGE };

#define ESC_NAV LT(NAV, KC_ESC)
#define ENT_SYM LT(SYMBOLS, KC_ENT)
#define GUI_SCL LGUI_T(KC_SCLN)
#define CTL_MUH LCTL_T(KC_INT5)
#define SFT_HEN RSFT_T(KC_INT4)

// clang-format off
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [BASE] = LAYOUT_right_ball(
        KC_TAB,  KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,        KC_Y,        KC_U,    KC_I,    KC_O,    KC_P,    KC_MINS,
        ESC_NAV, KC_A,    KC_S,    KC_D,    KC_F,    KC_G,        KC_H,        KC_J,    KC_K,    KC_L,    GUI_SCL, KC_QUOT,
        KC_LSFT, KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,        KC_N,        KC_M,    KC_COMM, KC_DOT,  KC_SLSH, KC_INT1,
                 KC_LGUI, KC_LALT, CTL_MUH, KC_SPC,  ENT_SYM,     ENT_SYM,     SFT_HEN,                   MO(MOUSE)
    ),

    [MOUSE] = LAYOUT_right_ball(
        XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,     XXXXXXX,     XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,
        XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,     RAPID_CLICK, KC_BTN1, KC_BTN2, KC_BTN3, MO(NAV), XXXXXXX,
        XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,     XXXXXXX,     KC_BTN4, KC_BTN5, XXXXXXX, XXXXXXX, XXXXXXX,
                 _______, _______, _______, _______, _______,     _______,     _______,                   _______
    ),

    [SYMBOLS] = LAYOUT_right_ball(
        KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,        KC_6,        KC_7,    KC_8,    KC_9,    KC_0,    KC_RBRC,
        KC_ESC,  KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,       KC_F11,      KC_MINS, KC_EQL,  KC_INT3, KC_LBRC, KC_BSLS,
        XXXXXXX, KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,      KC_F12,      XXXXXXX, KC_COMM, KC_DOT,  KC_SLSH, KC_INT1,
                 _______, _______, _______, _______, _______,     _______,     _______,                   _______
    ),

    [NAV] = LAYOUT_right_ball(
        XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,     XXXXXXX,     XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,
        XXXXXXX, KC_HOME, KC_END,  KC_BSPC, KC_DEL,  XXXXXXX,     KC_LEFT,     KC_DOWN, KC_UP,   KC_RGHT, XXXXXXX, XXXXXXX,
        XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,     XXXXXXX,     XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,
                 _______, _______, _______, _______, _______,     _______,     _______,                   _______
    ),
};
// clang-format on

static struct {
    bool active, down;
    uint8_t rate;
    uint16_t last, phase;
} rapid = {.rate = 30};

static void set_rapid(bool active, layer_state_t state) {
    if (active != rapid.active) {
        rapid.active = rapid.down = active;
        rapid.last = timer_read();
        rapid.phase = 0;
        pointing_device_keycode_handler(KC_BTN1, active);
    }
    keyball_set_scroll_mode(active || get_highest_layer(state) == NAV);
}

layer_state_t layer_state_set_user(layer_state_t state) {
    set_rapid(rapid.active && layer_state_cmp(state, MOUSE), state);
    return state;
}

bool is_mouse_record_user(uint16_t keycode, keyrecord_t *record) {
    return keycode == RAPID_CLICK;
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (keycode != RAPID_CLICK) return true;
    set_rapid(record->event.pressed, layer_state);
    return false;
}

void matrix_scan_user(void) {
    if (!rapid.active) return;

    uint16_t now = timer_read();
    uint16_t elapsed = now - rapid.last;
    if (!elapsed) return;
    rapid.last = now;

    // Two edges per click. Retain fractional timing but skip missed edges after a stall.
    rapid.phase += MIN(elapsed, 500u) * rapid.rate;
    if (rapid.phase < 500) return;
    rapid.phase = rapid.phase < 1000 ? rapid.phase - 500 : 0;
    rapid.down = !rapid.down;
    pointing_device_keycode_handler(KC_BTN1, rapid.down);
}

static uint16_t magnitude16(int16_t value) {
    return value < 0 ? 0u - (uint16_t)value : (uint16_t)value;
}

// Keep sub-tick motion until we can judge direction. Drop off-axis drift
// before division so it cannot accumulate into an unwanted wheel tick.
void keyball_on_apply_motion_to_mouse_scroll(keyball_motion_t *m, report_mouse_t *r, bool is_left) {
    int16_t div = 1 << (keyball_get_scroll_div() - 1);
    uint16_t x = magnitude16(m->x);
    uint16_t y = magnitude16(m->y);
    if (x < (uint16_t)div && y < (uint16_t)div) return;

    if (!rapid.active) {
        if (y <= x / 2) m->y = 0;
        else if (x <= y / 2) m->x = 0;
    }

    // Keyball44 maps sensor Y to horizontal and inverted X to vertical.
    int16_t h = m->y / div;
    int16_t v = m->x / div;
    m->y %= div;
    m->x %= div;
    h = MIN(MAX(h, -127), 127);
    v = MIN(MAX(v, -127), 127);
    r->h = is_left ? -h : h;
    r->v = is_left ? v : -v;
}

report_mouse_t pointing_device_task_user(report_mouse_t report) {
    if (rapid.active) {
        int16_t rate = rapid.rate + report.v;
        rapid.rate = MIN(MAX(rate, 1), 120);
        report.h = report.v = 0;
    }
    return report;
}

#ifdef OLED_ENABLE
#    include "lib/oledkit/oledkit.h"

void oledkit_render_info_user(void) {
    if (rapid.active) {
        oled_write_P(PSTR("Rapid: "), false);
        oled_write(get_u8_str(rapid.rate, '0'), false);
        oled_write_P(PSTR(" clicks/s  "), false);
    } else {
        keyball_oled_render_keyinfo();
    }
    keyball_oled_render_ballinfo();
    keyball_oled_render_layerinfo();
}
#endif
