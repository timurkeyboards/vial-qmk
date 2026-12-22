/*
This is the c configuration file for the keymap

Copyright 2012 Jun Wako <wakojun@gmail.com>
Copyright 2015 Jack Humbert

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

#pragma once
#define VIAL_KEYBOARD_UID {0x58, 0x86, 0xF0, 0x10, 0x86, 0x91, 0xF4, 0x33}
#define VIAL_UNLOCK_COMBO_ROWS { 0, 1 }
#define VIAL_UNLOCK_COMBO_COLS { 0, 1 }
#define DYNAMIC_KEYMAP_LAYER_COUNT 15
#define DYNAMIC_KEYMAP_MACRO_COUNT 100
#define VIAL_TAP_DANCE_ENTRIES 100
#define SPLIT_LAYER_STATE_ENABLE
#define RGB_MATRIX_SPLIT { 34, 32 }
#define RGB_MATRIX_SLEEP
#define POINTING_DEVICE_HIRES_SCROLL_ENABLE
#define POINTING_DEVICE_HIRES_SCROLL_MULTIPLIER 30
// Per-mode defaults: multiples of 100, from 100 to 3600 DPI.
#define TRACKBALL_DPI_DEFAULT 1600
#define TRACKBALL_SNIPER_DPI_DEFAULT 800
#define TRACKBALL_SCROLL_DPI_DEFAULT 1600
#define TRACKBALL_VOLUME_DPI_DEFAULT 1600
#define VIALRGB_NO_DIRECT
