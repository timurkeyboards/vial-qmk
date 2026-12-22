#pragma once

#include "quantum.h"
#define XXX KC_NO

#ifdef RGB_MATRIX_ENABLE
void theseus_indicator_brightness_step(bool increase);
void theseus_indicator_color_capture(void);
#endif
