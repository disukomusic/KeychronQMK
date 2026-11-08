/* Copyright 2025 ~ 2026 @ Keychron (https://www.keychron.com)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 */

#include "keychron.h"
#include "factory_test.h"
#include "qmk_midi.h"
#include "midi.h"
#include "rgb_matrix.h"
#include "keycodes_custom.h"
#include <string.h>

extern MidiDevice midi_device;

/* ==========================================================================
 * 1. MODE DEFINITIONS & STATE VARIABLES
 * ========================================================================== */
typedef enum {
    MODE_LP_DRUM_RACK  = 0, // Kaskobi / Ableton Drum Rack Layout + Velocity LEDs (Default)
    MODE_LP_PROGRAMMER = 1, // XY Programmer Layout + Velocity LEDs
    MODE_MIDI_KC_RGB   = 2, // MIDI Out + Keychron Launcher RGB Effects
    MODE_STANDARD_KBD  = 3, // Standard Keyboard/Macro + Keychron Launcher RGB
    MODE_COUNT
} pad_mode_t;

static pad_mode_t current_mode  = MODE_LP_DRUM_RACK;
static pad_mode_t last_lp_layout = MODE_LP_DRUM_RACK; // Remembers Drum vs XY for Mode 2

// Stores the RGB state of all 100 LEDs for Launchpad Modes
static RGB midi_led_state[RGB_MATRIX_LED_COUNT] = {0};

// Mode switching combo state: Hold (0,0) + (0,4) + (0,5)
static uint8_t  combo_mask        = 0;
static uint32_t combo_hold_timer  = 0;
static bool     combo_triggered   = false;
static uint32_t mode_flash_timer  = 0;

// Keychron factory reset variables
static uint32_t factory_reset_timer = 0;
static uint8_t  factory_reset_state = 0;
static uint8_t  keys_released       = 0;

/* ==========================================================================
 * 2. NOVATION LAUNCHPAD 128-COLOR VELOCITY LOOKUP TABLE (RGB888)
 * ========================================================================== */
static const RGB PROGMEM launchpad_palette[128] = {
    {0x00, 0x00, 0x00}, {0x1C, 0x1C, 0x1C}, {0x7F, 0x7F, 0x7F}, {0xFF, 0xFF, 0xFF}, // 0-3: Greys/White
    {0xFF, 0x4C, 0x4C}, {0xFF, 0x00, 0x00}, {0x59, 0x00, 0x00}, {0x19, 0x00, 0x00}, // 4-7: Reds
    {0xFF, 0xBD, 0x6C}, {0xFF, 0x54, 0x00}, {0x59, 0x1D, 0x00}, {0x27, 0x1B, 0x00}, // 8-11: Oranges
    {0xFF, 0xFF, 0x4C}, {0xFF, 0xFF, 0x00}, {0x59, 0x59, 0x00}, {0x19, 0x19, 0x00}, // 12-15: Yellows
    {0x88, 0xFF, 0x4C}, {0x54, 0xFF, 0x00}, {0x1D, 0x59, 0x00}, {0x14, 0x2B, 0x00}, // 16-19: Lime Greens
    {0x4C, 0xFF, 0x4C}, {0x00, 0xFF, 0x00}, {0x00, 0x59, 0x00}, {0x00, 0x19, 0x00}, // 20-23: Pure Greens
    {0x4C, 0xFF, 0x5E}, {0x00, 0xFF, 0x19}, {0x00, 0x59, 0x0D}, {0x00, 0x19, 0x02}, // 24-27: Spring Greens
    {0x4C, 0xFF, 0x88}, {0x00, 0xFF, 0x55}, {0x00, 0x59, 0x1D}, {0x00, 0x1F, 0x12}, // 28-31: Mint
    {0x4C, 0xFF, 0xB7}, {0x00, 0xFF, 0x99}, {0x00, 0x59, 0x35}, {0x00, 0x19, 0x12}, // 32-35: Turquoise
    {0x4C, 0xC3, 0xFF}, {0x00, 0xA9, 0xFF}, {0x00, 0x41, 0x52}, {0x00, 0x10, 0x19}, // 36-39: Sky Blues
    {0x4C, 0x88, 0xFF}, {0x00, 0x55, 0xFF}, {0x00, 0x1D, 0x59}, {0x00, 0x08, 0x19}, // 40-43: Ocean Blues
    {0x4C, 0x4C, 0xFF}, {0x00, 0x00, 0xFF}, {0x00, 0x00, 0x59}, {0x00, 0x00, 0x19}, // 44-47: Deep Blues
    {0x87, 0x4C, 0xFF}, {0x54, 0x00, 0xFF}, {0x19, 0x00, 0x64}, {0x0F, 0x00, 0x30}, // 48-51: Purples
    {0xFF, 0x4C, 0xFF}, {0xFF, 0x00, 0xFF}, {0x59, 0x00, 0x59}, {0x19, 0x00, 0x19}, // 52-55: Magentas
    {0xFF, 0x4C, 0x87}, {0xFF, 0x00, 0x54}, {0x59, 0x00, 0x1D}, {0x22, 0x00, 0x13}, // 56-59: Pinks
    {0xFF, 0x15, 0x00}, {0x99, 0x35, 0x00}, {0x79, 0x51, 0x00}, {0x43, 0x64, 0x00}, // 60-63: Warm Accents
    {0x03, 0x39, 0x00}, {0x00, 0x57, 0x35}, {0x00, 0x54, 0x7F}, {0x00, 0x00, 0xFF}, // 64-67
    {0x00, 0x45, 0x4F}, {0x25, 0x00, 0xCC}, {0x7F, 0x7F, 0x7F}, {0x20, 0x20, 0x20}, // 68-71
    {0xFF, 0x00, 0x00}, {0xBD, 0xFF, 0x2D}, {0xAF, 0xED, 0x06}, {0x64, 0xFF, 0x09}, // 72-75
    {0x10, 0x8B, 0x00}, {0x00, 0xFF, 0x87}, {0x00, 0xA9, 0xFF}, {0x00, 0x2A, 0xFF}, // 76-79
    {0x3F, 0x00, 0xFF}, {0x7A, 0x00, 0xFF}, {0xB2, 0x1A, 0x7D}, {0x40, 0x21, 0x00}, // 80-83
    {0xFF, 0x4A, 0x00}, {0x88, 0xE1, 0x06}, {0x72, 0xFF, 0x15}, {0x00, 0xFF, 0x00}, // 84-87
    {0x3B, 0xFF, 0x26}, {0x59, 0xFF, 0x71}, {0x38, 0xFF, 0xCC}, {0x5B, 0x8A, 0xFF}, // 88-91
    {0x31, 0x51, 0xC6}, {0x87, 0x7F, 0xE9}, {0xD3, 0x1D, 0xFF}, {0xFF, 0x00, 0x5D}, // 92-95
    {0xFF, 0x7F, 0x00}, {0xB9, 0xB0, 0x00}, {0x90, 0xFF, 0x00}, {0x83, 0x5D, 0x07}, // 96-99
    {0x39, 0x2B, 0x00}, {0x14, 0x4C, 0x10}, {0x0D, 0x50, 0x38}, {0x15, 0x15, 0x2A}, // 100-103
    {0x16, 0x20, 0x5A}, {0x69, 0x3C, 0x1C}, {0xA8, 0x00, 0x0A}, {0xDE, 0x51, 0x3D}, // 104-107
    {0xD8, 0x6A, 0x1C}, {0xFF, 0xE1, 0x26}, {0x9E, 0xE1, 0x2F}, {0x67, 0xB5, 0x0F}, // 108-111
    {0x1E, 0x1E, 0x30}, {0xDC, 0xFF, 0x6B}, {0x80, 0xFF, 0xBD}, {0x9A, 0x99, 0xFF}, // 112-115
    {0x8E, 0x66, 0xFF}, {0x40, 0x40, 0x40}, {0x75, 0x75, 0x75}, {0xE0, 0xFF, 0xFF}, // 116-119
    {0xA0, 0x00, 0x00}, {0x35, 0x00, 0x00}, {0x1A, 0xD0, 0x00}, {0x07, 0x42, 0x00}, // 120-123
    {0xB9, 0xB0, 0x00}, {0x3F, 0x31, 0x00}, {0xB3, 0x5F, 0x00}, {0x4B, 0x15, 0x02}  // 124-127
};

/* ==========================================================================
 * 3. LAUNCHPAD GRID <-> MIDI NOTE & CC MAPPING HELPERS
 * ========================================================================== */

// XY Programmer Layout: Row 9 (bottom) = 0..9, Row 0 (top) = 90..99
static inline uint8_t matrix_to_xy_note(uint8_t row, uint8_t col) {
    return (9 - row) * 10 + col;
}

static inline int8_t xy_note_to_led_index(uint8_t note) {
    if (note >= 100) return -1;
    uint8_t lp_row     = note / 10;
    uint8_t lp_col     = note % 10;
    uint8_t matrix_row = 9 - lp_row;
    return (matrix_row * 10) + lp_col;
}

// Kaskobi / Ableton Drum Rack Layout (Central 8x8 + Perimeter Edges)
static inline int8_t matrix_to_drum_note(uint8_t row, uint8_t col) {
    // Central 8x8 Grid: Two 4x8 Drum Rack banks (Notes 36..67 Left, 68..99 Right)
    if (row >= 1 && row <= 8 && col >= 1 && col <= 8) {
        if (col <= 4) {
            return 36 + (8 - row) * 4 + (col - 1);
        } else {
            return 68 + (8 - row) * 4 + (col - 5);
        }
    }
    // Top Edge (Row 0, Cols 1..8): Notes 28..35
    if (row == 0 && col >= 1 && col <= 8) {
        return 28 + (col - 1);
    }
    // Right Edge (Rows 1..8, Col 9): Notes 100..107 (Top to Bottom)
    if (col == 9 && row >= 1 && row <= 8) {
        return 100 + (row - 1);
    }
    // Left Edge (Rows 1..8, Col 0): Notes 108..115 (Top to Bottom)
    if (col == 0 && row >= 1 && row <= 8) {
        return 108 + (row - 1);
    }
    // Bottom Edge (Row 9, Cols 1..8): Notes 116..123 (Left to Right)
    if (row == 9 && col >= 1 && col <= 8) {
        return 116 + (col - 1);
    }
    // Corners: Top-Right (0,9) = Note 27 (Novation Logo), Top-Left (0,0) = Note 26
    if (row == 0 && col == 9) return 27;
    if (row == 0 && col == 0) return 26;
    if (row == 9 && col == 0) return 124;
    if (row == 9 && col == 9) return 125;
    return -1;
}

// Launchpad Pro MK2 Perimeter Control Change (CC) Numbers
static inline int8_t matrix_to_lpp_cc(uint8_t row, uint8_t col) {
    if (row == 0 && col >= 1 && col <= 8) return 90 + col;        // Top Row: CC 91..98
    if (row == 9 && col >= 1 && col <= 8) return col;             // Bottom Row: CC 1..8
    if (col == 0 && row >= 1 && row <= 8) return (9 - row) * 10;  // Left Col: CC 80, 70 .. 10
    if (col == 9 && row >= 1 && row <= 8) return (9 - row) * 10 + 9; // Right Col: CC 89, 79 .. 19
    if (row == 0 && col == 9) return 99;                          // Top-Right Mode/Logo LED
    if (row == 0 && col == 0) return 90;                          // Top-Left Corner
    return -1;
}

static inline int8_t drum_note_to_led_index(uint8_t note) {
    // Central 8x8 Left Bank (Notes 36..67)
    if (note >= 36 && note <= 67) {
        uint8_t offset = note - 36;
        uint8_t row    = 8 - (offset / 4);
        uint8_t col    = 1 + (offset % 4);
        return row * 10 + col;
    }
    // Central 8x8 Right Bank (Notes 68..99)
    if (note >= 68 && note <= 99) {
        uint8_t offset = note - 68;
        uint8_t row    = 8 - (offset / 4);
        uint8_t col    = 5 + (offset % 4);
        return row * 10 + col;
    }
    // Right Column Scene Buttons (Notes 100..107, Top to Bottom)
    if (note >= 100 && note <= 107) {
        uint8_t row = 1 + (note - 100);
        return row * 10 + 9;
    }
    // Top Row Buttons (Notes 28..35, Left to Right)
    if (note >= 28 && note <= 35) {
        uint8_t col = 1 + (note - 28);
        return col; // row 0
    }
    // Left Column Buttons (Notes 108..115, Top to Bottom)
    if (note >= 108 && note <= 115) {
        uint8_t row = 1 + (note - 108);
        return row * 10 + 0;
    }
    // Bottom Row Buttons (Notes 116..123 OR Notes 20..27, Left to Right)
    if (note >= 116 && note <= 123) {
        uint8_t col = 1 + (note - 116);
        return 90 + col; // row 9
    }
    if (note >= 20 && note <= 26) {
        uint8_t col = 1 + (note - 20);
        return 90 + col; // row 9
    }
    // Novation Logo / Corner Notes
    if (note == 27)  return 9;  // Top-Right (0,9)
    if (note == 124) return 90; // Bottom-Left (9,0)
    if (note == 125) return 99; // Bottom-Right (9,9)
    return -1;
}

static inline int8_t lpp_cc_to_led_index(uint8_t cc) {
    // Top Row: Launchpad Pro (CC 91..98) & Launchpad MK2 (CC 104..111)
    if (cc >= 91 && cc <= 98)   return (cc - 90);
    if (cc >= 104 && cc <= 111) return (cc - 103);

    // Bottom Row: Launchpad Pro (CC 1..8)
    if (cc >= 1 && cc <= 8) return 90 + cc;

    // Left Column: CC 10, 20 .. 80
    if (cc >= 10 && cc <= 80 && (cc % 10 == 0)) {
        uint8_t row = 9 - (cc / 10);
        return row * 10 + 0;
    }
    // Right Column: CC 19, 29 .. 89
    if (cc >= 19 && cc <= 89 && (cc % 10 == 9)) {
        uint8_t row = 9 - (cc / 10);
        return row * 10 + 9;
    }
    // Corners
    if (cc == 99) return 9; // Top-Right Logo LED (0,9)
    if (cc == 90) return 0; // Top-Left Corner (0,0)
    return -1;
}

static void set_mode(pad_mode_t new_mode) {
    // 1. Send Note Off & CC 0 across all channels/notes to prevent stuck triggers
    for (uint8_t i = 0; i < 128; i++) {
        midi_send_noteoff(&midi_device, 0, i, 0);
        midi_send_cc(&midi_device, 0, i, 0);
    }

    // 2. Clear all physical keyboard state
    clear_keyboard();

    current_mode = new_mode % MODE_COUNT;
    if (current_mode == MODE_LP_DRUM_RACK || current_mode == MODE_LP_PROGRAMMER) {
        last_lp_layout = current_mode;
    }

    mode_flash_timer = timer_read32();

    if (current_mode == MODE_MIDI_KC_RGB || current_mode == MODE_STANDARD_KBD) {
        // Restore saved Keychron Launcher RGB effect when entering Mode 2 or 3
        rgb_matrix_reload_from_eeprom();
    }
}

/* ==========================================================================
 * 4. NATIVE QMK MIDI DEVICE CALLBACKS (Receives MIDI In from Ableton/FL)
 * ========================================================================== */
static void set_led_from_palette(int8_t led_idx, uint8_t velocity) {
    if (led_idx >= 0 && led_idx < RGB_MATRIX_LED_COUNT) {
        uint8_t v = velocity & 0x7F;
        RGB color;
        memcpy_P(&color, &launchpad_palette[v], sizeof(RGB));
        midi_led_state[led_idx] = color;
    }
}

static void update_led_by_note(uint8_t note, uint8_t velocity) {
    pad_mode_t active_layout = (current_mode == MODE_LP_PROGRAMMER) ? MODE_LP_PROGRAMMER :
                               (current_mode == MODE_LP_DRUM_RACK)  ? MODE_LP_DRUM_RACK  : last_lp_layout;

    int8_t led_idx = (active_layout == MODE_LP_DRUM_RACK)
                         ? drum_note_to_led_index(note)
                         : xy_note_to_led_index(note);
    set_led_from_palette(led_idx, velocity);
}

static void update_led_by_cc(uint8_t cc, uint8_t val) {
    // Always check standard Launchpad Pro / MK2 perimeter CCs first
    int8_t led_idx = lpp_cc_to_led_index(cc);
    if (led_idx < 0 && current_mode == MODE_LP_PROGRAMMER) {
        led_idx = xy_note_to_led_index(cc);
    }
    set_led_from_palette(led_idx, val);
}

static void midi_in_noteon_cb(MidiDevice *device, uint8_t chan, uint8_t note, uint8_t vel) {
    (void)device;
    (void)chan;
    update_led_by_note(note, vel);
}

static void midi_in_noteoff_cb(MidiDevice *device, uint8_t chan, uint8_t note, uint8_t vel) {
    (void)device;
    (void)chan;
    (void)vel;
    update_led_by_note(note, 0);
}

static void midi_in_cc_cb(MidiDevice *device, uint8_t chan, uint8_t num, uint8_t val) {
    (void)device;
    (void)chan;
    if (num == 120 || num == 123) {
        // All Sound Off / All Notes Off -> Clear Grid
        memset(midi_led_state, 0, sizeof(midi_led_state));
    } else {
        update_led_by_cc(num, val);
    }
}

// Listens for Novation Launchpad Pro Layout SysEx: F0 00 20 29 02 10 2C <layout> F7
static void midi_in_sysex_cb(MidiDevice *device, uint16_t start, uint8_t length, uint8_t *data) {
    (void)device;
    (void)start;
    for (uint8_t i = 0; i + 4 < length; i++) {
        if (data[i] == 0x20 && data[i + 1] == 0x29 && data[i + 2] == 0x02 && data[i + 3] == 0x10) {
            uint8_t cmd = data[i + 4];
            if (cmd == 0x2C && (i + 5 < length)) {
                uint8_t layout = data[i + 5];
                if (layout == 0x01) {
                    current_mode   = MODE_LP_DRUM_RACK;
                    last_lp_layout = MODE_LP_DRUM_RACK;
                } else if (layout == 0x03) {
                    current_mode   = MODE_LP_PROGRAMMER;
                    last_lp_layout = MODE_LP_PROGRAMMER;
                }
            } else if (cmd == 0x0E && (i + 5 < length)) {
                // Set All LEDs SysEx (F0 00 20 29 02 10 0E <color> F7)
                uint8_t v = data[i + 5] & 0x7F;
                RGB color;
                memcpy_P(&color, &launchpad_palette[v], sizeof(RGB));
                for (uint8_t led = 0; led < RGB_MATRIX_LED_COUNT; led++) {
                    midi_led_state[led] = color;
                }
            }
        }
    }
}

/* ==========================================================================
 * 5. RGB MATRIX RENDERING (Overrides Keychron RGB in Modes 0 & 1)
 * ========================================================================== */
static void render_launchpad_leds(uint8_t led_min, uint8_t led_max) {
    uint8_t brightness = rgb_matrix_get_val();
    if (brightness < 32) brightness = 200; // Fallback if Launcher brightness is 0

    // 1. In Launchpad Modes (0 = Drum Rack, 1 = XY Programmer), paint all 100 LEDs
    if (current_mode == MODE_LP_DRUM_RACK || current_mode == MODE_LP_PROGRAMMER) {
        for (uint8_t i = led_min; i < led_max; i++) {
            uint8_t r = ((uint16_t)midi_led_state[i].r * brightness) >> 8;
            uint8_t g = ((uint16_t)midi_led_state[i].g * brightness) >> 8;
            uint8_t b = ((uint16_t)midi_led_state[i].b * brightness) >> 8;
            rgb_matrix_set_color(i, r, g, b);
        }
    }

    // 2. Interactive 3-Key Combo Menu on Top Row: Hold (0,0) + (0,4) + (0,5)
    if (combo_mask == 0x07) {
        if (1 >= led_min && 1 < led_max) rgb_matrix_set_color(1, 255, 180, 0); // (0,1) Yellow = Mode 0 (Drum Rack)
        if (2 >= led_min && 2 < led_max) rgb_matrix_set_color(2, 255, 0, 80);  // (0,2) Pink   = Mode 1 (XY Programmer)
        if (3 >= led_min && 3 < led_max) rgb_matrix_set_color(3, 0, 255, 80);  // (0,3) Green  = Mode 2 (MIDI + KC RGB)
        if (6 >= led_min && 6 < led_max) rgb_matrix_set_color(6, 0, 120, 255); // (0,6) Blue   = Mode 3 (Standard KBD)
    }

    // 3. 600ms Top-Row Mode Switch Flash
    if (mode_flash_timer && timer_elapsed32(mode_flash_timer) < 600) {
        RGB flash_color = {0, 0, 0};
        if (current_mode == MODE_LP_DRUM_RACK)  flash_color = (RGB){255, 180, 0}; // Yellow = Drum Rack
        if (current_mode == MODE_LP_PROGRAMMER) flash_color = (RGB){255, 0, 80};  // Pink   = XY Programmer
        if (current_mode == MODE_MIDI_KC_RGB)   flash_color = (RGB){0, 255, 80};  // Green  = MIDI + KC RGB
        if (current_mode == MODE_STANDARD_KBD)  flash_color = (RGB){0, 120, 255}; // Blue   = Standard KBD

        for (uint8_t i = 0; i < 10; i++) {
            if (i >= led_min && i < led_max) {
                rgb_matrix_set_color(i, flash_color.r, flash_color.g, flash_color.b);
            }
        }
    } else {
        mode_flash_timer = 0;
    }
}

bool rgb_matrix_indicators_user(void) {
    render_launchpad_leds(0, RGB_MATRIX_LED_COUNT);
    return false;
}

bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    render_launchpad_leds(led_min, led_max);
    return false;
}

/* ==========================================================================
 * 6. KEYCHRON INIT, TASK & KEY PROCESSING
 * ========================================================================== */
void keyboard_post_init_kb(void) {
    keychron_common_init();
    memset(midi_led_state, 0, sizeof(midi_led_state));

    // Register incoming USB MIDI callbacks with QMK's midi_device
    midi_register_noteon_callback(&midi_device, midi_in_noteon_cb);
    midi_register_noteoff_callback(&midi_device, midi_in_noteoff_cb);
    midi_register_cc_callback(&midi_device, midi_in_cc_cb);
    midi_register_sysex_callback(&midi_device, midi_in_sysex_cb);

    // Ensure RGB Matrix driver is active so indicators_user runs every frame
    if (!rgb_matrix_is_enabled()) {
        rgb_matrix_enable_noeeprom();
    }

    keyboard_post_init_user();
}

void c100_8k_factory_timer_start(void) {
    factory_reset_timer = timer_read32();
}

static inline void c100_8k_factory_timer_check(void) {
    if (timer_elapsed32(factory_reset_timer) > 4000) {
        factory_reset_timer = 0;
        if (factory_reset_state == 0x03) {
            keys_released = 0x01 | 0x02;
            factory_reset();
        }
        factory_reset_state = 0;
    }
}

void keychron_task_kb(void) {
    if (factory_reset_timer) c100_8k_factory_timer_check();

    // Ensure QMK's MIDI input task processes incoming USB packets every cycle
    midi_device_process(&midi_device);

    if (combo_mask == 0x07 && !combo_triggered && timer_elapsed32(combo_hold_timer) > 1500) {
        combo_triggered = true;
        set_mode((current_mode + 1) % MODE_COUNT);
    }
}

bool process_record_keychron_kb(uint16_t keycode, keyrecord_t *record) {
    uint8_t row = record->event.key.row;
    uint8_t col = record->event.key.col;

    /* --- A. Track 3-Key Mode Switch Combo: (0,0) + (0,4) + (0,5) --- */
    uint8_t c_bit = 0;
    if (row == 0 && col == 0) c_bit = 0x01;
    if (row == 0 && col == 4) c_bit = 0x02;
    if (row == 0 && col == 5) c_bit = 0x04;

    if (c_bit) {
        if (record->event.pressed) {
            combo_mask |= c_bit;
            if (combo_mask == 0x07) {
                combo_hold_timer = timer_read32();
                combo_triggered  = false;
                return false;
            }
        } else {
            combo_mask &= ~c_bit;
            combo_hold_timer = 0;
        }
    }

    if (combo_mask == 0x07 && record->event.pressed) {
        if (row == 0 && col == 1) { set_mode(MODE_LP_DRUM_RACK);  combo_triggered = true; return false; }
        if (row == 0 && col == 2) { set_mode(MODE_LP_PROGRAMMER); combo_triggered = true; return false; }
        if (row == 0 && col == 3) { set_mode(MODE_MIDI_KC_RGB);   combo_triggered = true; return false; }
        if (row == 0 && col == 6) { set_mode(MODE_STANDARD_KBD);  combo_triggered = true; return false; }
    }

    /* --- B. Keychron Factory Reset Check (4-second Corner Hold) --- */
    bool is_prev_corner = (row == 0) && (col == 0 || col == MATRIX_COLS - 1);
    bool is_next_corner = (row == MATRIX_ROWS - 1) && (col == 0 || col == MATRIX_COLS - 1);

    if (is_prev_corner || is_next_corner) {
        uint8_t bit = is_prev_corner ? 0x02 : 0x01;
        if (record->event.pressed) {
            factory_reset_state |= bit;
            if (factory_reset_state == 0x03) {
                c100_8k_factory_timer_start();
            }
        } else {
            factory_reset_state &= ~bit;
            factory_reset_timer = 0;
            if (keys_released & bit) {
                keys_released &= ~bit;
                if (keycode >= QK_BACKLIGHT_ON && keycode <= RGB_MODE_TWINKLE) return false;
            }
        }
    }

    /* --- C. Custom Keycodes for Mode Switching --- */
    if (record->event.pressed) {
        switch (keycode) {
            case KC_LP_MODE_CYCLE: set_mode((current_mode + 1) % MODE_COUNT); return false;
            case KC_LP_MODE_DRUM:  set_mode(MODE_LP_DRUM_RACK);               return false;
            case KC_LP_MODE_PROG:  set_mode(MODE_LP_PROGRAMMER);              return false;
            case KC_LP_MODE_FX:    set_mode(MODE_MIDI_KC_RGB);                return false;
            case KC_LP_MODE_KBD:   set_mode(MODE_STANDARD_KBD);               return false;
        }
    }

    /* --- D. MIDI Mode Interception (Modes 0, 1, and 2) --- */
    if (current_mode != MODE_STANDARD_KBD) {
        pad_mode_t active_layout = (current_mode == MODE_LP_PROGRAMMER) ? MODE_LP_PROGRAMMER :
                                   (current_mode == MODE_LP_DRUM_RACK)  ? MODE_LP_DRUM_RACK  : last_lp_layout;

        if (active_layout == MODE_LP_DRUM_RACK) {
            int8_t note = matrix_to_drum_note(row, col);
            int8_t cc   = matrix_to_lpp_cc(row, col);

            if (record->event.pressed) {
                if (note >= 0) midi_send_noteon(&midi_device, 0, (uint8_t)note, 127);
                if (cc >= 0)   midi_send_cc(&midi_device, 0, (uint8_t)cc, 127);
            } else {
                if (note >= 0) midi_send_noteoff(&midi_device, 0, (uint8_t)note, 0);
                if (cc >= 0)   midi_send_cc(&midi_device, 0, (uint8_t)cc, 0);
            }
        } else {
            uint8_t note = matrix_to_xy_note(row, col);
            int8_t  cc   = matrix_to_lpp_cc(row, col);

            if (record->event.pressed) {
                midi_send_noteon(&midi_device, 0, note, 127);
                if (cc >= 0) midi_send_cc(&midi_device, 0, (uint8_t)cc, 127);
            } else {
                midi_send_noteoff(&midi_device, 0, note, 0);
                if (cc >= 0) midi_send_cc(&midi_device, 0, (uint8_t)cc, 0);
            }
        }
        return false;
    }

    return true;
}
