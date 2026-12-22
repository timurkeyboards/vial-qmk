#include QMK_KEYBOARD_H

// Stored by matrix row so the firmware defaults exactly match last.vil.
#define NO_ROW { KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO }
#define EMPTY_LAYER \
    { \
        NO_ROW, NO_ROW, NO_ROW, NO_ROW, NO_ROW, \
        NO_ROW, NO_ROW, NO_ROW, NO_ROW, \
        { KC_NO, MO(14), KC_NO, KC_NO, KC_NO, KC_NO }, \
    }

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [0] = {
        { KC_ESCAPE, KC_1,     KC_2,     KC_3,     KC_4,         KC_5 },
        { KC_TAB,    KC_Q,     KC_W,     KC_E,     KC_R,         KC_T },
        { TD(1),     KC_A,     KC_S,     KC_D,     LT(13, KC_F),  KC_G },
        { KC_LCTL,   KC_Z,     KC_X,     KC_C,     KC_V,         KC_B },
        { TD(1),     KC_SPACE, MO(12),   KC_DELETE, TD(2),        KC_NO },
        { KC_6,      KC_7,     KC_8,     KC_9,     KC_0,         KC_MINUS },
        { KC_Y,      KC_U,     KC_I,     KC_O,     KC_P,         KC_LBRC },
        { KC_H,      TD(3),    KC_K,     KC_L,     KC_SCLN,      KC_QUOTE },
        { KC_N,      KC_M,     KC_COMMA, KC_DOT,   KC_SLASH,     KC_RBRC },
        { KC_ENTER,  MO(14),   KC_BSPC,  KC_NO,    KC_NO,        KC_NO },
    },

    [1] = EMPTY_LAYER,

    [2] = {
        { KC_F1,   KC_ESCAPE, KC_1,    KC_2,    KC_3,    KC_4 },
        { KC_TAB,  KC_M,      KC_J,    KC_W,    KC_K,    KC_R },
        { KC_LALT, KC_LSFT,   KC_A,    KC_S,    KC_D,    KC_F },
        { KC_9,    KC_LCTL,   KC_PGDN, KC_PGUP, KC_C,    KC_B },
        { KC_C,    KC_SPACE,  KC_X,    KC_E,    KC_Q,    KC_NO },
        NO_ROW,
        { KC_H,    KC_NO,     KC_NO,   KC_NO,   KC_NO,   KC_NO },
        { KC_G,    KC_L,      KC_NO,   KC_NO,   KC_NO,   KC_NO },
        { KC_V,    KC_O,      KC_NO,   KC_NO,   KC_NO,   KC_NO },
        { KC_NO,   MO(14),    KC_NO,   KC_NO,   KC_NO,   KC_NO },
    },

    [3] = {
        { KC_ESCAPE, KC_ESCAPE, KC_NO,   KC_NO,  KC_NO,     KC_NO },
        { KC_TAB,    KC_TAB,    KC_NO,   KC_M,   KC_E,      KC_NO },
        { KC_LSFT,   KC_LSFT,   KC_NO,   KC_X,   KC_NO,     KC_NO },
        { KC_LCTL,   KC_LCTL,   KC_NO,   KC_C,   KC_V,      KC_V },
        { MO(12),    KC_ENTER,  KC_Z,    KC_NO,  KC_DELETE, KC_NO },
        NO_ROW, NO_ROW, NO_ROW, NO_ROW,
        { KC_NO,     MO(14),    KC_NO,   KC_NO,  KC_NO,     KC_NO },
    },

    [4] = EMPTY_LAYER,
    [5] = EMPTY_LAYER,
    [6] = EMPTY_LAYER,
    [7] = EMPTY_LAYER,
    [8] = EMPTY_LAYER,
    [9] = EMPTY_LAYER,
    [10] = EMPTY_LAYER,
    [11] = EMPTY_LAYER,

    [12] = {
        { KC_F1,   KC_F2,    KC_F3,    KC_F4,    KC_F5,    KC_F6 },
        { KC_TRNS, KC_EQUAL, KC_7,     KC_8,     KC_9,     KC_BSPC },
        { KC_TRNS, KC_MINUS, KC_4,     KC_5,     KC_6,     KC_0 },
        { KC_TRNS, RSFT(KC_EQUAL), KC_1, KC_2, KC_3, KC_DOT },
        { KC_NO,   KC_SPACE, KC_NO,    KC_DELETE, KC_TRNS, KC_NO },
        { KC_F7,   KC_F8,    KC_F9,    KC_F10,   KC_F11,   KC_F12 },
        { KC_MNXT, KC_HOME,  KC_UP,    KC_END,   KC_NO,    KC_NO },
        { KC_MPLY, KC_LEFT,  KC_DOWN,  KC_RIGHT, KC_NO,    KC_NO },
        { KC_MPRV, KC_WBAK,  KC_WFWD,  KC_WSCH,  KC_NO,    KC_NO },
        { KC_ENTER, MO(14),  KC_BSPC,  KC_NO,    KC_NO,    KC_NO },
    },

    [13] = {
        NO_ROW,
        NO_ROW,
        { KC_LSFT, QK_KB_2, QK_KB_1,  QK_KB_0,   KC_NO,     KC_NO },
        { KC_LCTL, KC_NO,    KC_NO,     KC_NO,     KC_NO,     KC_NO },
        { KC_MPRV, KC_MPLY, KC_MNXT,   KC_MUTE,   KC_MSTP,   KC_NO },
        NO_ROW,
        { KC_NO,   QK_KB_4, QK_KB_5,  QK_KB_3,   KC_NO,     KC_NO },
        { KC_NO,   KC_BTN1, KC_BTN2,  KC_BTN3,   KC_NO,     KC_NO },
        NO_ROW,
        { KC_ENTER, MO(14), KC_BSPC,  KC_NO,     KC_NO,     KC_NO },
    },

    [14] = {
        { TO(0), TO(1), TO(2), TO(3), TO(4), TO(5) },
        NO_ROW,
        { KC_NO, KC_NO, KC_NO, TO(0), TO(1), TO(2) },
        NO_ROW,
        { KC_NO, KC_NO, QK_KB_8, QK_KB_9, KC_NO, KC_NO },
        { TO(6), TO(7), TO(8), TO(9), TO(10), TO(11) },
        NO_ROW,
        { TO(3), TO(4), TO(5), KC_NO, KC_NO, KC_NO },
        NO_ROW,
        NO_ROW,
    },
};
