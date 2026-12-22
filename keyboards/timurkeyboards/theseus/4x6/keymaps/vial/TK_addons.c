#include QMK_KEYBOARD_H
#include "quantum.h"
#include "action.h"
#include "dynamic_keymap.h"

//описание кастомных кейкодов
enum custom_keycodes {
    SCROLL_VERT = QK_KB_0,
    VOLUME_SCROLL,
    SNIPER_MODE,
    DPI_UP,
    DPI_DOWN,
    DPI_DEFAULT,
    SET_COLOR,
    SNIPER_AUTO_TOGGLE,
    INDICATOR_BRIGHTNESS_UP,
    INDICATOR_BRIGHTNESS_DOWN,
};

#define TRACKBALL_DPI_STEP          100
#define TRACKBALL_DPI_MIN           100
#define TRACKBALL_DPI_MAX           3600
#define TRACKBALL_SCROLL_DIVISOR    4
#define TRACKBALL_DPI_EEPROM_LEGACY_MAGIC 0x544B0000UL
#define TRACKBALL_DPI_EEPROM_V2_MAGIC 0x544C0000UL
#define TRACKBALL_DPI_EEPROM_V3_MAGIC 0xA6000000UL
#define TRACKBALL_DPI_EEPROM_MAGIC  0xA4000000UL
#define TRACKBALL_DPI_EEPROM_MAGIC_MASK 0xFE000000UL
#define TRACKBALL_DPI_EEPROM_VALUE_MASK 0x3FUL
#define TRACKBALL_VOLUME_DIVISOR 100
#define TRACKBALL_SNIPER_AUTO_LAYER 13
#define TRACKBALL_SNIPER_AUTO_EEPROM_FLAG 0x01000000UL

static bool     trackball_scroll_mode;
static int16_t  trackball_scroll_accumulator;
static uint16_t trackball_dpi = TRACKBALL_DPI_DEFAULT;
static uint16_t trackball_sniper_dpi = TRACKBALL_SNIPER_DPI_DEFAULT;
static uint16_t trackball_scroll_dpi = TRACKBALL_SCROLL_DPI_DEFAULT;
static uint16_t trackball_volume_dpi = TRACKBALL_VOLUME_DPI_DEFAULT;
static uint16_t trackball_applied_dpi;
static bool     trackball_sniper_held;
static bool     trackball_sniper_auto;
static bool    trackball_volume_mode;
static int16_t trackball_volume_accumulator;

#ifdef VIAL_TAP_DANCE_ENABLE
static const vial_tap_dance_entry_t default_tap_dances[] = {
    [0] = {KC_LGUI, MO(14), KC_NO, KC_NO, 200},
    [1] = {KC_LSFT, KC_LSFT, KC_CAPS, KC_NO, 200},
    [2] = {LGUI(KC_SPACE), KC_LGUI, KC_NO, KC_NO, 250},
    [3] = {KC_J, KC_BTN1, KC_NO, KC_NO, 300},
};

static void reset_default_tap_dances(void) {
    for (uint8_t i = 0; i < ARRAY_SIZE(default_tap_dances); ++i) {
        dynamic_keymap_set_tap_dance(i, &default_tap_dances[i]);
    }
}
#endif

static uint16_t migrate_legacy_custom_keycode(uint16_t keycode) {
    switch (keycode) {
        case QK_KB_0:
            return KC_NO;
        case QK_KB_1 ... QK_KB_7:
            return keycode - 1;
        case QK_KB_8 ... QK_KB_11:
            return KC_NO;
        case QK_KB_12 ... QK_KB_14:
            return keycode - 5;
        default:
            return keycode;
    }
}

static void migrate_legacy_custom_keycodes(void) {
    for (uint8_t layer = 0; layer < DYNAMIC_KEYMAP_LAYER_COUNT; ++layer) {
        for (uint8_t row = 0; row < MATRIX_ROWS; ++row) {
            for (uint8_t column = 0; column < MATRIX_COLS; ++column) {
                uint16_t keycode = dynamic_keymap_get_keycode(layer, row, column);
                uint16_t migrated_keycode = migrate_legacy_custom_keycode(keycode);
                if (migrated_keycode != keycode) {
                    dynamic_keymap_set_keycode(layer, row, column, migrated_keycode);
                }
            }
        }
    }
}

static bool trackball_dpi_is_valid(uint16_t dpi) {
    return dpi >= TRACKBALL_DPI_MIN && dpi <= TRACKBALL_DPI_MAX && dpi % TRACKBALL_DPI_STEP == 0;
}

static bool trackball_sniper_is_active(layer_state_t state) {
    return trackball_sniper_held || (trackball_sniper_auto && layer_state_cmp(state, TRACKBALL_SNIPER_AUTO_LAYER));
}

static uint16_t *trackball_active_dpi(layer_state_t state) {
    // Match the processing order in pointing_device_task_user().
    if (trackball_volume_mode) {
        return &trackball_volume_dpi;
    }
    if (trackball_scroll_mode) {
        return &trackball_scroll_dpi;
    }
    return trackball_sniper_is_active(state) ? &trackball_sniper_dpi : &trackball_dpi;
}

static uint16_t trackball_active_dpi_default(layer_state_t state) {
    if (trackball_volume_mode) {
        return TRACKBALL_VOLUME_DPI_DEFAULT;
    }
    if (trackball_scroll_mode) {
        return TRACKBALL_SCROLL_DPI_DEFAULT;
    }
    return trackball_sniper_is_active(state) ? TRACKBALL_SNIPER_DPI_DEFAULT : TRACKBALL_DPI_DEFAULT;
}

static void trackball_dpi_update(layer_state_t state) {
    uint16_t dpi = *trackball_active_dpi(state);
    if (trackball_applied_dpi != dpi) {
        trackball_applied_dpi = dpi;
        trackball_scroll_accumulator = 0;
        trackball_volume_accumulator = 0;
        pointing_device_set_cpi(dpi);
    }
}

layer_state_t layer_state_set_user(layer_state_t state) {
    trackball_dpi_update(state);
    return state;
}

static void trackball_dpi_save(void) {
    // Four 6-bit DPI values (1-36), an auto-mode flag and a 7-bit signature.
    // Keep using the same user EEPROM word so VIA/Vial offsets do not change.
    uint32_t saved_value = TRACKBALL_DPI_EEPROM_MAGIC |
                           ((uint32_t)(trackball_volume_dpi / TRACKBALL_DPI_STEP) << 18) |
                           ((uint32_t)(trackball_scroll_dpi / TRACKBALL_DPI_STEP) << 12) |
                           ((uint32_t)(trackball_sniper_dpi / TRACKBALL_DPI_STEP) << 6) |
                           (trackball_sniper_auto ? TRACKBALL_SNIPER_AUTO_EEPROM_FLAG : 0) |
                           (trackball_dpi / TRACKBALL_DPI_STEP);
    if (eeconfig_read_user() != saved_value) {
        eeconfig_update_user(saved_value);
    }
}

static void trackball_dpi_set(uint16_t dpi, bool save) {
    uint16_t *active_dpi = trackball_active_dpi(layer_state);
    if (!trackball_dpi_is_valid(dpi) || *active_dpi == dpi) {
        return;
    }

    *active_dpi = dpi;
    trackball_dpi_update(layer_state);
    if (save) {
        trackball_dpi_save();
    }
}

void eeconfig_init_user(void) {
    trackball_dpi = TRACKBALL_DPI_DEFAULT;
    trackball_sniper_dpi = TRACKBALL_SNIPER_DPI_DEFAULT;
    trackball_scroll_dpi = TRACKBALL_SCROLL_DPI_DEFAULT;
    trackball_volume_dpi = TRACKBALL_VOLUME_DPI_DEFAULT;
    trackball_sniper_auto = false;
#ifdef VIAL_TAP_DANCE_ENABLE
    reset_default_tap_dances();
#endif
    trackball_dpi_save();
    trackball_dpi_update(layer_state);
}

void keyboard_post_init_user(void) {
    uint32_t saved_value = eeconfig_read_user();
    uint32_t saved_magic = saved_value & 0xFFFF0000UL;
    bool migrate_custom_keycodes = (saved_value & TRACKBALL_DPI_EEPROM_MAGIC_MASK) != TRACKBALL_DPI_EEPROM_MAGIC;
    trackball_dpi = TRACKBALL_DPI_DEFAULT;
    trackball_sniper_dpi = TRACKBALL_SNIPER_DPI_DEFAULT;
    trackball_scroll_dpi = TRACKBALL_SCROLL_DPI_DEFAULT;
    trackball_volume_dpi = TRACKBALL_VOLUME_DPI_DEFAULT;
    trackball_sniper_auto = false;

    if ((saved_value & TRACKBALL_DPI_EEPROM_MAGIC_MASK) == TRACKBALL_DPI_EEPROM_MAGIC) {
        uint16_t saved_dpi = (saved_value & TRACKBALL_DPI_EEPROM_VALUE_MASK) * TRACKBALL_DPI_STEP;
        uint16_t saved_sniper_dpi = ((saved_value >> 6) & TRACKBALL_DPI_EEPROM_VALUE_MASK) * TRACKBALL_DPI_STEP;
        uint16_t saved_scroll_dpi = ((saved_value >> 12) & TRACKBALL_DPI_EEPROM_VALUE_MASK) * TRACKBALL_DPI_STEP;
        uint16_t saved_volume_dpi = ((saved_value >> 18) & TRACKBALL_DPI_EEPROM_VALUE_MASK) * TRACKBALL_DPI_STEP;
        trackball_sniper_auto = (saved_value & TRACKBALL_SNIPER_AUTO_EEPROM_FLAG) != 0;
        if (trackball_dpi_is_valid(saved_dpi)) {
            trackball_dpi = saved_dpi;
        }
        if (trackball_dpi_is_valid(saved_sniper_dpi)) {
            trackball_sniper_dpi = saved_sniper_dpi;
        }
        if (trackball_dpi_is_valid(saved_scroll_dpi)) {
            trackball_scroll_dpi = saved_scroll_dpi;
        }
        if (trackball_dpi_is_valid(saved_volume_dpi)) {
            trackball_volume_dpi = saved_volume_dpi;
        }
    } else if ((saved_value & TRACKBALL_DPI_EEPROM_MAGIC_MASK) == TRACKBALL_DPI_EEPROM_V3_MAGIC) {
        uint16_t saved_dpi = (saved_value & 0x7F) * TRACKBALL_DPI_STEP;
        uint16_t saved_sniper_dpi = ((saved_value >> 8) & 0xFF) * TRACKBALL_DPI_STEP;
        trackball_sniper_auto = (saved_value & 0x80UL) != 0;
        if (trackball_dpi_is_valid(saved_dpi)) {
            trackball_dpi = saved_dpi;
        }
        if (trackball_dpi_is_valid(saved_sniper_dpi)) {
            trackball_sniper_dpi = saved_sniper_dpi;
        }
    } else if (saved_magic == TRACKBALL_DPI_EEPROM_LEGACY_MAGIC) {
        uint16_t saved_dpi = saved_value & 0xFFFF;
        if (trackball_dpi_is_valid(saved_dpi)) {
            trackball_dpi = saved_dpi;
        }
    }

    if (migrate_custom_keycodes) {
        migrate_legacy_custom_keycodes();
    }

    // Initialize, migrate or repair EEPROM only when the stored value differs.
    trackball_dpi_save();
    // Force the hardware setting even if an earlier init hook applied a DPI.
    trackball_applied_dpi = 0;
    trackball_dpi_update(layer_state);
}

report_mouse_t pointing_device_task_user(report_mouse_t mouse_report) {
    if (trackball_volume_mode) {
        trackball_volume_accumulator += mouse_report.y;

        while (trackball_volume_accumulator <= -TRACKBALL_VOLUME_DIVISOR) {
            tap_code(KC_VOLU);
            trackball_volume_accumulator += TRACKBALL_VOLUME_DIVISOR;
        }

        while (trackball_volume_accumulator >= TRACKBALL_VOLUME_DIVISOR) {
            tap_code(KC_VOLD);
            trackball_volume_accumulator -= TRACKBALL_VOLUME_DIVISOR;
        }

        mouse_report.h = 0;
        mouse_report.v = 0;
        mouse_report.x = 0;
        mouse_report.y = 0;

    } else if (trackball_scroll_mode) {
        trackball_scroll_accumulator += mouse_report.y;
        mouse_report.v = trackball_scroll_accumulator / TRACKBALL_SCROLL_DIVISOR;
        trackball_scroll_accumulator %= TRACKBALL_SCROLL_DIVISOR;
        mouse_report.h = 0;
        mouse_report.x = 0;
        mouse_report.y = 0;
    }

    return mouse_report;
}



//обработка кастомных кейкодов
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    uint16_t active_dpi = *trackball_active_dpi(layer_state);
    switch (keycode) {
        case SCROLL_VERT:
            trackball_scroll_mode        = record->event.pressed;
            trackball_scroll_accumulator = 0;
            trackball_dpi_update(layer_state);
            return false;
        case SNIPER_MODE:
            trackball_sniper_held = record->event.pressed;
            trackball_dpi_update(layer_state);
            return false;
        case SNIPER_AUTO_TOGGLE:
            if (record->event.pressed) {
                trackball_sniper_auto = !trackball_sniper_auto;
                trackball_dpi_update(layer_state);
                trackball_dpi_save();
            }
            return false;
        case DPI_UP:
            if (record->event.pressed && active_dpi < TRACKBALL_DPI_MAX) {
                trackball_dpi_set(active_dpi + TRACKBALL_DPI_STEP, true);
            }
            return false;
        case DPI_DOWN:
            if (record->event.pressed && active_dpi > TRACKBALL_DPI_MIN) {
                trackball_dpi_set(active_dpi - TRACKBALL_DPI_STEP, true);
            }
            return false;
        case DPI_DEFAULT:
            if (record->event.pressed) {
                trackball_dpi_set(trackball_active_dpi_default(layer_state), true);
            }
            return false;
        case VOLUME_SCROLL:
            trackball_volume_mode        = record->event.pressed;
            trackball_volume_accumulator = 0;
            trackball_dpi_update(layer_state);
            return false;
        case INDICATOR_BRIGHTNESS_UP:
        case INDICATOR_BRIGHTNESS_DOWN:
#ifdef RGB_MATRIX_ENABLE
            if (record->event.pressed) {
                theseus_indicator_brightness_step(keycode == INDICATOR_BRIGHTNESS_UP);
            }
#endif
            return false;
        case SET_COLOR:
#ifdef RGB_MATRIX_ENABLE
            if (record->event.pressed) {
                theseus_indicator_color_capture();
            }
#endif
            return false;
    }

    return true;
}

//отключение подсветки при выключении компьютера
void suspend_power_down_user(void) {
#ifdef RGB_MATRIX_ENABLE
    rgb_matrix_set_suspend_state(true);
#endif
}
