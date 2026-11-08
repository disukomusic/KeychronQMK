/* Copyright 2025 ~ 2026 @ Keychron (https://www.keychron.com)
*
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "keycodes.h"

enum custom_keycodes {
    KC_MAC_MISSION_CONTROL = QK_KB_0,
    KC_MAC_LAUCHPAD,
    KC_LOPTN,
    KC_ROPTN,
    KC_LCMMD,
    KC_RCMMD,
    KC_MAC_SIRI,
    KC_WIN_TASK_VIEW,
    KC_WIN_FILE_EXPLORER,
    KC_MAC_SCREEN_SHOT,
    KC_WIN_CORTANA,
    OS_TOGGL,
    KC_LP_MODE_CYCLE, // Cycles through Mode 0 -> 1 -> 2 -> 3
    KC_LP_MODE_DRUM,  // Jumps to Mode 0 (Kaskobi Drum Rack Layout)
    KC_LP_MODE_PROG,  // Jumps to Mode 1 (XY Programmer Layout)
    KC_LP_MODE_FX,    // Jumps to Mode 2 (MIDI + Keychron RGB)
    KC_LP_MODE_KBD,   // Jumps to Mode 3 (Standard Keyboard)
    NEW_SAFE_RANGE,
};

#define KC_MCTRL KC_MAC_MISSION_CONTROL
#define KC_LNPAD KC_MAC_LAUCHPAD
#define KC_SIRI KC_MAC_SIRI
#define KC_TASK KC_WIN_TASK_VIEW
#define KC_FILE KC_WIN_FILE_EXPLORER
#define KC_SNAP KC_MAC_SCREEN_SHOT
#define KC_CTANA KC_WIN_CORTANA
