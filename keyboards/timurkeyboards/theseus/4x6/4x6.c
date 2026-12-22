#include "4x6.h"
#include "quantum.h"

#ifdef RGB_MATRIX_ENABLE

#include "eeprom.h"

#ifdef SPLIT_KEYBOARD
#    include "atomic_util.h"
#    include "transactions.h"
#endif

#define INDICATOR_BRIGHTNESS_LEVELS 10
#define INDICATOR_BRIGHTNESS_EEPROM_MAGIC 0x54490000UL
#define INDICATOR_COLOR_EEPROM_ADDR (TOTAL_EEPROM_BYTE_COUNT - THESEUS_INDICATOR_COLOR_EEPROM_SIZE)
#define INDICATOR_COLOR_EEPROM_MAGIC 0xC1000000UL
#define INDICATOR_COLOR_UNSET 0xFFFFFFFFUL

STATIC_ASSERT(sizeof(uint32_t) * THESEUS_INDICATOR_COLOR_LAYER_COUNT == THESEUS_INDICATOR_COLOR_EEPROM_SIZE, "Indicator color EEPROM size mismatch");
STATIC_ASSERT(DYNAMIC_KEYMAP_EEPROM_MAX_ADDR + 1 == INDICATOR_COLOR_EEPROM_ADDR, "Update DYNAMIC_KEYMAP_EEPROM_MAX_ADDR to match the indicator color storage");

// One shared brightness level for every layer, independent of key lighting.
static uint8_t indicator_brightness_level = INDICATOR_BRIGHTNESS_LEVELS;
static uint32_t indicator_layer_colors[THESEUS_INDICATOR_COLOR_LAYER_COUNT];

static uint32_t indicator_color_encode(uint8_t layer, uint8_t hue, uint8_t saturation) {
    uint8_t checksum = layer ^ hue ^ saturation ^ 0xA5;
    return INDICATOR_COLOR_EEPROM_MAGIC | ((uint32_t)checksum << 16) | ((uint32_t)hue << 8) | saturation;
}

static bool indicator_color_is_valid(uint8_t layer, uint32_t color) {
    return color == indicator_color_encode(layer, (color >> 8) & 0xFF, color & 0xFF);
}

static uint32_t *indicator_color_eeprom_address(uint8_t layer) {
    return (uint32_t *)(uintptr_t)(INDICATOR_COLOR_EEPROM_ADDR + layer * sizeof(uint32_t));
}

static void indicator_color_save(uint8_t layer) {
    uint32_t *address = indicator_color_eeprom_address(layer);
    if (eeprom_read_dword(address) != indicator_layer_colors[layer]) {
        eeprom_update_dword(address, indicator_layer_colors[layer]);
    }
}

void theseus_indicator_color_capture(void) {
    uint8_t layer = get_highest_layer(layer_state | default_layer_state);
    if (layer >= THESEUS_INDICATOR_COLOR_LAYER_COUNT) {
        return;
    }
    // Copy hue and saturation; indicator brightness remains shared by all layers.
    hsv_t hsv = rgb_matrix_get_hsv();
    uint32_t color = indicator_color_encode(layer, hsv.h, hsv.s);
    if (indicator_layer_colors[layer] != color) {
        indicator_layer_colors[layer] = color;
        indicator_color_save(layer);
    }
}

static bool indicator_brightness_is_valid(uint8_t level) {
    return level >= 1 && level <= INDICATOR_BRIGHTNESS_LEVELS;
}

static void indicator_brightness_save(void) {
    uint32_t value = INDICATOR_BRIGHTNESS_EEPROM_MAGIC | indicator_brightness_level;
    if (eeconfig_read_kb() != value) {
        eeconfig_update_kb(value);
    }
}

void theseus_indicator_brightness_step(bool increase) {
    if (increase && indicator_brightness_level < INDICATOR_BRIGHTNESS_LEVELS) {
        ++indicator_brightness_level;
    } else if (!increase && indicator_brightness_level > 1) {
        --indicator_brightness_level;
    } else {
        return;
    }
    indicator_brightness_save();
}

#ifdef SPLIT_KEYBOARD
static volatile bool indicator_brightness_save_pending;
static volatile uint16_t indicator_colors_save_pending;

typedef struct {
    uint8_t layer;
    uint8_t hue;
    uint8_t saturation;
    uint8_t valid;
} indicator_color_sync_t;

static void indicator_color_sync(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    (void)out_len;
    (void)out_data;
    if (in_len != sizeof(indicator_color_sync_t)) {
        return;
    }
    const indicator_color_sync_t *data = in_data;
    if (data->layer >= THESEUS_INDICATOR_COLOR_LAYER_COUNT || data->valid > 1) {
        return;
    }
    uint32_t color = data->valid ? indicator_color_encode(data->layer, data->hue, data->saturation) : INDICATOR_COLOR_UNSET;
    if (indicator_layer_colors[data->layer] != color) {
        indicator_layer_colors[data->layer] = color;
        indicator_colors_save_pending |= (uint16_t)1 << data->layer;
    }
}

static void indicator_brightness_sync(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    (void)out_len;
    (void)out_data;
    if (in_len != sizeof(indicator_brightness_level)) {
        return;
    }
    uint8_t level = *(const uint8_t *)in_data;
    if (indicator_brightness_is_valid(level) && level != indicator_brightness_level) {
        indicator_brightness_level = level;
        // Defer EEPROM access until outside the split transport callback.
        indicator_brightness_save_pending = true;
    }
}

void housekeeping_task_kb(void) {
    if (!is_keyboard_master()) {
        bool brightness_pending;
        uint16_t colors_pending;
        // Take pending flags together so a transport callback cannot lose a save.
        ATOMIC_BLOCK_RESTORESTATE {
            brightness_pending = indicator_brightness_save_pending;
            colors_pending = indicator_colors_save_pending;
            indicator_brightness_save_pending = false;
            indicator_colors_save_pending = 0;
        }
        if (brightness_pending) {
            indicator_brightness_save();
        }
        for (uint8_t layer = 0; layer < THESEUS_INDICATOR_COLOR_LAYER_COUNT; ++layer) {
            uint16_t mask = (uint16_t)1 << layer;
            if (colors_pending & mask) {
                indicator_color_save(layer);
            }
        }
        return;
    }

    static uint8_t last_synced_level;
    static uint32_t last_attempt;
    static uint32_t last_success;
    // Retry changes at most every 100 ms; periodically refresh after reconnects.
    if ((last_synced_level != indicator_brightness_level || timer_elapsed32(last_success) >= 1000) && timer_elapsed32(last_attempt) >= 100) {
        last_attempt = timer_read32();
        if (transaction_rpc_send(THESEUS_SYNC_INDICATOR_BRIGHTNESS, sizeof(indicator_brightness_level), &indicator_brightness_level)) {
            last_synced_level = indicator_brightness_level;
            last_success = timer_read32();
        }
    }

    static uint32_t last_synced_colors[THESEUS_INDICATOR_COLOR_LAYER_COUNT];
    static uint32_t last_color_success[THESEUS_INDICATOR_COLOR_LAYER_COUNT];
    static uint32_t last_color_attempt;
    static uint8_t next_color_layer;
    if (timer_elapsed32(last_color_attempt) < 20) {
        return;
    }
    last_color_attempt = timer_read32();
    // Send at most one layer per pass, including periodic reconnect refreshes.
    for (uint8_t i = 0; i < THESEUS_INDICATOR_COLOR_LAYER_COUNT; ++i) {
        uint8_t layer = (next_color_layer + i) % THESEUS_INDICATOR_COLOR_LAYER_COUNT;
        uint32_t color = indicator_layer_colors[layer];
        if (last_synced_colors[layer] == color && timer_elapsed32(last_color_success[layer]) < 1000) {
            continue;
        }
        indicator_color_sync_t data = {
            .layer = layer,
            .hue = (color >> 8) & 0xFF,
            .saturation = color & 0xFF,
            .valid = indicator_color_is_valid(layer, color),
        };
        if (transaction_rpc_send(THESEUS_SYNC_INDICATOR_COLOR, sizeof(data), &data)) {
            last_synced_colors[layer] = color;
            last_color_success[layer] = timer_read32();
        }
        next_color_layer = (layer + 1) % THESEUS_INDICATOR_COLOR_LAYER_COUNT;
        break;
    }
}
#endif

void eeconfig_init_kb(void) {
    indicator_brightness_level = INDICATOR_BRIGHTNESS_LEVELS;
    indicator_brightness_save();
    for (uint8_t layer = 0; layer < THESEUS_INDICATOR_COLOR_LAYER_COUNT; ++layer) {
        indicator_layer_colors[layer] = INDICATOR_COLOR_UNSET;
        indicator_color_save(layer);
    }
    eeconfig_init_user();
}

void keyboard_post_init_kb(void) {
    uint32_t saved_value = eeconfig_read_kb();
    uint8_t saved_level = saved_value & 0xFF;
    indicator_brightness_level = INDICATOR_BRIGHTNESS_LEVELS;
    if ((saved_value & 0xFFFFFF00UL) == INDICATOR_BRIGHTNESS_EEPROM_MAGIC && indicator_brightness_is_valid(saved_level)) {
        indicator_brightness_level = saved_level;
    }
    indicator_brightness_save();
    for (uint8_t layer = 0; layer < THESEUS_INDICATOR_COLOR_LAYER_COUNT; ++layer) {
        uint32_t color = eeprom_read_dword(indicator_color_eeprom_address(layer));
        indicator_layer_colors[layer] = indicator_color_is_valid(layer, color) ? color : INDICATOR_COLOR_UNSET;
    }
#ifdef SPLIT_KEYBOARD
    transaction_register_rpc(THESEUS_SYNC_INDICATOR_BRIGHTNESS, indicator_brightness_sync);
    transaction_register_rpc(THESEUS_SYNC_INDICATOR_COLOR, indicator_color_sync);
#endif
    keyboard_post_init_user();
}


led_config_t g_led_config = { {
    // ============================================================
    // Key Matrix -> LED Index
    // ============================================================

    // ---------------- Left Hand ----------------

    {  5,  9, 13, 17, 21, 25 },
    {  6, 10, 14, 18, 22, 26 },
    {  7, 11, 15, 19, 23, 27 },
    {  8, 12, 16, 20, 24, 28 },
    { 29, 30, 31, 32, 33, NO_LED },

    // ---------------- Right Hand ----------------

    { 39, 43, 47, 51, 55, 59 },
    { 40, 44, 48, 52, 56, 60 },
    { 41, 45, 49, 53, 57, 61 },
    { 42, 46, 50, 54, 58, 62 },
    { 63, 64, 65, NO_LED, NO_LED, NO_LED }

}, {
    // ============================================================
    // LED Index -> Physical Position
    // ============================================================

    // ------------------------------------------------------------
    // Left controller indicators
    // LED 0 - 4
    // ------------------------------------------------------------

    { 50, 30 },   // 0
    { 50, 25 },   // 1
    { 50, 20 },   // 2
    { 50, 15 },   // 3
    { 50, 10 },   // 4


    // ------------------------------------------------------------
    // Left Hand
    // LED 5 - 33
    // ------------------------------------------------------------

    { 40,  3 },   // 5
    { 40, 13 },   // 6
    { 40, 23 },   // 7
    { 40, 33 },   // 8

    // Physical column 4
    { 32,  3 },   // 9
    { 32, 13 },   // 10
    { 32, 23 },   // 11
    { 32, 33 },   // 12

    // Physical column 3
    { 24,  0 },   // 13
    { 24, 10 },   // 14
    { 24, 20 },   // 15
    { 24, 30 },   // 16

    // Physical column 2
    { 16,  3 },   // 17
    { 16, 13 },   // 18
    { 16, 23 },   // 19
    { 16, 33 },   // 20

    // Physical column 1
    {  8,  8 },   // 21
    {  8, 18 },   // 22
    {  8, 28 },   // 23
    {  8, 38 },   // 24

    // Physical column 0 — leftmost
    {  0,  8 },   // 25
    {  0, 18 },   // 26
    {  0, 28 },   // 27
    {  0, 38 },   // 28


    { 38, 45 },   // 29
    { 45, 50 },   // 30
    { 52, 55 },   // 31
    { 48, 64 },   // 32
    { 41, 59 },   // 33


    // ------------------------------------------------------------
    // Right controller indicators
    // LED 34 - 38
    // ------------------------------------------------------------

    { 78, 30 },   // 34
    { 78, 25 },   // 35
    { 78, 20 },   // 36
    { 78, 15 },   // 37
    { 78, 10 },   // 38


    // ------------------------------------------------------------
    // Right Hand
    // LED 39 - 65
    // ------------------------------------------------------------

    { 88,  3 },   // 39
    { 88, 13 },   // 40
    { 88, 23 },   // 41
    { 88, 33 },   // 42

    { 96,  3 },   // 43
    { 96, 13 },   // 44
    { 96, 23 },   // 45
    { 96, 33 },   // 46

    {104,  0 },   // 47
    {104, 10 },   // 48
    {104, 20 },   // 49
    {104, 30 },   // 50

    {112,  3 },   // 51
    {112, 13 },   // 52
    {112, 23 },   // 53
    {112, 33 },   // 54

    {120,  8 },   // 55
    {120, 18 },   // 56
    {120, 28 },   // 57
    {120, 38 },   // 58

    {128,  8 },   // 59
    {128, 18 },   // 60
    {128, 28 },   // 61
    {128, 38 },   // 62

    { 85, 49 },   // 63
    { 78, 54 },   // 64
    { 82, 63 }    // 65

}, {
    // ============================================================
    // LED Flags
    // ============================================================

    // 0-4: Left controller indicators
    LED_FLAG_INDICATOR,
    LED_FLAG_INDICATOR,
    LED_FLAG_INDICATOR,
    LED_FLAG_INDICATOR,
    LED_FLAG_INDICATOR,

    // 5-33: Left key LEDs
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT,

    // 34-38: Right controller indicators
    LED_FLAG_INDICATOR,
    LED_FLAG_INDICATOR,
    LED_FLAG_INDICATOR,
    LED_FLAG_INDICATOR,
    LED_FLAG_INDICATOR,

    // 39-65: Right key LEDs
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT,
    LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT, LED_FLAG_KEYLIGHT
} };


// ================================================================
// Layer indicator colours
// ================================================================
//
// Эти цвета относятся ТОЛЬКО к LED с флагом LED_FLAG_INDICATOR.
// Подсветка клавиш продолжает работать независимо.
//
// Цвета можно свободно менять.
//
// QMK HSV:
// H = hue
// S = saturation
// V = brightness
//
// HSV_WHITE / HSV_RED / HSV_BLUE и т.д. определены самим QMK.
//

static hsv_t get_layer_indicator_color(uint8_t layer) {

    if (layer < THESEUS_INDICATOR_COLOR_LAYER_COUNT && indicator_color_is_valid(layer, indicator_layer_colors[layer])) {
        uint32_t color = indicator_layer_colors[layer];
        return (hsv_t){(color >> 8) & 0xFF, color & 0xFF, 255};
    }

    switch (layer) {

        // Base layer
        case 0:
            return (hsv_t){ HSV_WHITE };

        // Layer 1
        case 1:
            return (hsv_t){HSV_RED };

        // Layer 2
        case 2:
            return (hsv_t){ HSV_ORANGE };

        // Layer 3
        case 3:
            return (hsv_t){ HSV_YELLOW };

        // Layer 4
        case 4:
            return (hsv_t){ HSV_PURPLE };

        // Layer 5
        case 5:
            return (hsv_t){ HSV_CYAN };

        // Layer 6
        case 6:
            return (hsv_t){ HSV_SPRINGGREEN };

        // Layer 7
        case 7:
            return (hsv_t){ HSV_BLACK };

        // Layer 8: magenta
        case 8:
            return (hsv_t){ HSV_GOLD };

        // Layer 9: lime
        case 9:
            return (hsv_t){ HSV_CHARTREUSE };

        // Layer 10: pastel pink
        case 10:
            return (hsv_t){ HSV_MAGENTA };

        // Layer 11: spring green
        case 11:
            return (hsv_t){ HSV_TEAL };

        // Layer 12: pale sky blue
        case 12:
            return (hsv_t){ HSV_BLUE };

        // Layer 13: coral
        case 13:
            return (hsv_t){ HSV_GREEN };

        default:
            return (hsv_t){ HSV_MAGENTA };
    }
}


// ================================================================
// RGB Matrix layer indicators
// ================================================================

bool rgb_matrix_indicators_advanced_kb(uint8_t led_min, uint8_t led_max) {

    // Сначала разрешаем пользовательскому keymap.c
    // выполнить собственную indicator-логику.
    if (!rgb_matrix_indicators_advanced_user(led_min, led_max)) {
        return false;
    }


    // Берём самый верхний активный слой.
    uint8_t layer = get_highest_layer(
        layer_state | default_layer_state
    );


    // Получаем цвет этого слоя.
    hsv_t hsv = get_layer_indicator_color(layer);


    // Общая для всех слоёв яркость индикаторов: 10 уровней от 10% до 100%.
    uint8_t current_brightness = (uint16_t)RGB_MATRIX_MAXIMUM_BRIGHTNESS * indicator_brightness_level / INDICATOR_BRIGHTNESS_LEVELS;

    // Keep black indicators off; every lit layer uses the same brightness.
    if (hsv.v != 0) {
        hsv.v = current_brightness;
    }


    rgb_t rgb = hsv_to_rgb(hsv);


    // Меняем цвет только LED_FLAG_INDICATOR.
    //
    // То есть:
    //
    // Left:
    // 0 1 2 3 4
    //
    // Right:
    // 34 35 36 37 38
    //
    // Все остальные светодиоды остаются под управлением
    // обычного RGB Matrix эффекта.

    for (uint8_t i = led_min; i < led_max; i++) {

        if (g_led_config.flags[i] & LED_FLAG_INDICATOR) {

            // Layer 14: mirrored rainbow, bottom to top on both halves.
            // Matching heights: 0/34, 1/35, 2/36, 3/37, 4/38.
            if (layer == 14) {
                static const hsv_t rainbow[] = {
                    { HSV_RED },
                    { HSV_YELLOW },
                    { HSV_GREEN },
                    { HSV_BLUE },
                    { HSV_MAGENTA },
                };
                uint8_t position = (i < 5) ? i : i - 34;
                if (position < ARRAY_SIZE(rainbow)) {
                    hsv_t rainbow_hsv = rainbow[position];
                    rainbow_hsv.v = current_brightness;
                    rgb = hsv_to_rgb(rainbow_hsv);
                }
            }

            rgb_matrix_set_color(
                i,
                rgb.r,
                rgb.g,
                rgb.b
            );
        }
    }


    return true;
}


#endif // RGB_MATRIX_ENABLE
