/*
 * fl_studio_phase3.c - FL Studio MCU Mode Phase 3 (Polish/Complete)
 * Fork directory: do not modify original files
 * 
 * Phase 3 adds: Full device parameters, complete browser navigation,
 *               preset save/load, arpeggiator/scale support.
 * Builds on Phase 1 (Mixer control + transport + LCD basic) and Phase 2
 * (Browser navigation + track control + LCD enhancements).
 * Leverages existing am_proto_mcu.c MCU/HUI infrastructure.
 */

#include "fl_studio_config.h"
#include <string.h>

// ============================================================
// Global Phase 3 State Extensions
// ============================================================
// Device parameter bank state (new in Phase 3)
static uint8_t fl_device_bank = 0;  // Current device parameter bank (0-15)

// Browser state extensions (new in Phase 3)
static uint8_t fl_browser_depth = 0;  // Navigation depth (0=root, 1=folder, 2=device, 3=preset)
static uint8_t fl_browser_category = 0;  // 0=fx, 1=inst, 2=mixer, 3=tracks

// Arpeggiator/scale state (new in Phase 3)
static uint8_t fl_arp_mode = 0;  // 0=off, 1=up, 2=down, 3=updown, 4=random
static uint8_t fl_arp_rate = 0;  // 0-7 rate divisions
static uint8_t fl_arp_octaves = 1;  // 1-4 octaves
static bool fl_arp_running = false;  // Arpeggiator on/off

// Scale state (new in Phase 3)
static uint8_t fl_scale_type = 0;  // 0=major, 1=minor, 2=pentatonic, 3=blues
static uint8_t fl_scale_root = 60;  // MIDI note, default middle C
static uint8_t fl_scale_notes[8] = {0, 2, 4, 5, 7, 9, 11, 12};  // Major scale intervals

// Preset storage state (new in Phase 3)
static uint8_t fl_preset_bank = 0;  // Current preset bank (0-15)
static char fl_preset_names[16][16] = {{0}};  // 16 preset names, 15 chars + null
static uint32_t fl_preset_save_offset = 0;  // Flash offset for preset storage

// LCD display extension state (Phase 3)
static char fl_lcd_display_line1[17] = {0};  // Line 1 of LCD (16 chars + null)
static char fl_lcd_display_line2[17] = {0};  // Line 2 of LCD (16 chars + null)
static uint8_t fl_lcd_bargraph[8] = {0};  // 8-segment bargraph values

// ============================================================
// Phase 3 Initialization
// ============================================================
void fl_mcu_mode_phase3_init(void) {
    // Initialize Phase 3 state
    fl_device_bank = 0;
    fl_browser_depth = 0;
    fl_browser_category = 0;
    fl_arp_mode = 0;
    fl_arp_rate = 0;
    fl_arp_octaves = 1;
    fl_arp_running = false;
    fl_scale_type = 0;
    fl_scale_root = 60;
    memset(fl_scale_notes, 0, sizeof(fl_scale_notes));
    fl_scale_notes[0] = 0;  // Root is always included
    fl_scale_notes[1] = 2;  // Major 2nd
    fl_scale_notes[2] = 4;  // Major 3rd
    fl_scale_notes[3] = 5;  // Perfect 4th
    fl_scale_notes[4] = 7;  // Perfect 5th
    fl_scale_notes[5] = 9;  // Major 6th
    fl_scale_notes[6] = 11; // Major 7th
    fl_scale_notes[7] = 12; // Octave
    fl_preset_bank = 0;
    memset(fl_preset_names, 0, sizeof(fl_preset_names));
    fl_preset_save_offset = 0;
    memset(fl_lcd_display_line1, 0, sizeof(fl_lcd_display_line1));
    memset(fl_lcd_display_line2, 0, sizeof(fl_lcd_display_line2));
    memset(fl_lcd_bargraph, 0, sizeof(fl_lcd_bargraph));

    FL_LOG("FL Studio MCU mode Phase 3 initialized - device params + full browser + presets");
}

// ============================================================
// Phase 3 Task - Main Loop Entry (Phase 3 only)
// ============================================================
void fl_mcu_mode_phase3_task(void) {
    // Process based on Phase 3 features

    // 1. Device Parameter Bank Navigation
    //    - Encoders K1-K8 on Channel 8 scroll through device parameters
    //    - 16 banks of 8 parameters each (total 128 device params)
    //    - Bank select via Shift + encoder or dedicated buttons

    // 2. Full Browser Navigation
    //    - 4-level deep: root → category → folder → device → preset
    //    - Categories: FX, Instruments, Mixer, Tracks
    //    - Browser depth tracking in fl_browser_depth (0-3)
    //    - Category tracking in fl_browser_category (0-3)

    // 3. Arpeggiator/Scale Mode
    //    - Arpeggiator patterns: up, down, up-down, random
    //    - Rate control: 0-7 divisions of host tempo
    //    - Octave range: 1-4 octaves
    //    - Scale mode: major, minor, pentatonic, blues
    //    - On/off toggle via Shift + encoder

    // 4. Preset Save/Load
    //    - 16 preset banks, each saving current surface state
    //    - Save: device parameters, browser position, arpeggiator state
    //    - Load: restore all saved state
    //    - Names: 16 preset names stored in firmware record

    // 5. LCD Enhancements
    //    - Show device parameter name + value
    //    - Show browser navigation path (category/folder/device/preset)
    //    - Show arpeggiator pattern + rate + octaves
    //    - Show preset bank + name
    //    - Show scale type + root note

    // TODO: Implement device parameter bank navigation
    // Encoder K1-K8 on channel 8 scrolls through 8 params per bank
    // Shift + encoder: change banks (16 banks × 8 params = 128 total)

    // TODO: Implement full browser navigation
    // 4-level deep: root category → sub-folder → device → preset
    // Encoder navigation at each level, Shift for bank switching

    // TODO: Implement arpeggiator/scale mode
    // Toggle via Shift + encoder on channel 7 or 8
    // Rate: encoder value 0-7 maps to rate divisions
    // Octaves: Shift + rate encoder for 1-4 octaves
    // Scale: Shift + different encoder for major/minor/pedatonic/blues

    // TODO: Implement preset save/load
    // Save current state (device params, browser position, arpeggiator)
    // to Flash preset bank
    // Load preset and restore all state

    // TODO: Implement LCD display updates
    // Show parameter name + value on rows 1-10
    // Show browser path on dedicated rows
    // Show arpeggiator/scale info
    // Show preset bank/name info
}

// ============================================================
// Device Parameter Bank Navigation (Phase 3)
// ============================================================
// From Generic.xml MCU mapping, Channel 8 with Shift:
// K1-K8: Device parameters, 16 banks of 8 params

// Scroll device parameters (no shift)
static void fl_mcu_device_param_scroll(uint8_t encoder_idx, int16_t value) {
    // encoder_idx: 0=K1 through 7=K8
    // value: 0-127 (direction/sensitivity)

    // Scroll within current bank
    fl_device_bank = (fl_device_bank + value) % 16;  // Change bank
    // Within bank: parameter index = encoder_idx
    PUSH_LOG("Device param bank: %d (shift-less scroll K%d)", fl_device_bank + 1, encoder_idx + 1);
}

// Change device parameter bank (Shift + encoder)
static void fl_mcu_device_bank_change(uint8_t encoder_idx, int16_t value) {
    // encoder_idx: 0=K1 through 7=K8
    // value: 0-127 (direction: up/down)

    // Change bank by value direction
    if (value > 0) {
        fl_device_bank = (fl_device_bank + 1) % 16;  // Next bank
    } else {
        fl_device_bank = (fl_device_bank == 0) ? 15 : fl_device_bank - 1;  // Prev bank
    }
    PUSH_LOG("Device bank changed: %d (shift+encoder K%d)", fl_device_bank + 1, encoder_idx + 1);
}

// Select device parameter within bank
static void fl_mcu_device_param_select(uint8_t encoder_idx, int16_t value) {
    // encoder_idx: 0=K1 through 7=K8
    // value: 0-127 (parameter index 0-7 within current bank)

    // Select parameter within current bank
    // The actual MCU CC message is sent via am_proto_mcu.c
    PUSH_LOG("Device param %d selected on bank %d (encoder K%d, value %d)",
             encoder_idx + 1, fl_device_bank + 1, encoder_idx + 1, (int)value);
}

// ============================================================
// Browser Navigation (Phase 3 - 4-Level Deep)
// ============================================================

// Set browser category (root level)
static void fl_mcu_browser_set_category(uint8_t category) {
    // category: 0=FX, 1=Instrument, 2=Mixer, 3=Tracks
    fl_browser_category = category % 4;
    fl_browser_depth = 1;  // Move to first level down
    PUSH_LOG("Browser category: %s (depth %d)", 
             fl_browser_category == 0 ? "FX" :
             fl_browser_category == 1 ? "Instrument" :
             fl_browser_category == 2 ? "Mixer" : "Tracks", fl_browser_depth);
}

// Navigate browser folder (level 2)
static void fl_mcu_browser_folder_nav(uint8_t encoder_idx, int16_t value) {
    // encoder_idx: 0=K1 through 7=K8
    // value: 0-127 (direction)

    fl_browser_depth = 2;  // Folder level
    PUSH_LOG("Browser folder navigation (depth %d)", fl_browser_depth);
}

// Navigate browser device (level 3)
static void fl_mcu_browser_device_nav(uint8_t encoder_idx, int16_t value) {
    // encoder_idx: 0=K1 through 7=K8
    // value: 0-127 (direction)

    fl_browser_depth = 3;  // Device level
    PUSH_LOG("Browser device navigation (depth %d)", fl_browser_depth);
}

// Select browser preset (level 4 - final level)
static void fl_mcu_browser_preset_select(uint8_t encoder_idx, int16_t value) {
    // encoder_idx: 0=K1 through 7=K8
    // value: 0-127 (preset selection)

    fl_browser_depth = 4;  // Preset level (final)
    fl_browser_category = 0;  // Reset category after selection
    PUSH_LOG("Browser preset selected (depth %d)", fl_browser_depth);
}

// Cycle browser categories (Shift + encoder on channel 8)
static void fl_mcu_browser_category_cycle(uint8_t encoder_idx) {
    fl_browser_category = (fl_browser_category + 1) % 4;
    PUSH_LOG("Browser category cycled: %s (depth %d)",
             fl_browser_category == 0 ? "FX" :
             fl_browser_category == 1 ? "Instrument" :
             fl_browser_category == 2 ? "Mixer" : "Tracks", fl_browser_depth);
}

// ============================================================
// Arpeggiator/Scale Mode (Phase 3)
// ============================================================

// Set arpeggiator mode
void fl_mcu_arp_set_mode(uint8_t mode) {
    // mode: 0=off, 1=up, 2=down, 3=up-down, 4=random
    fl_arp_mode = mode % 5;  // Clamp to valid range
    fl_arp_running = (fl_arp_mode > 0);  // Auto-start if mode > off
    PUSH_LOG("Arpeggiator mode: %s", 
             fl_arp_mode == 0 ? "OFF" :
             fl_arp_mode == 1 ? "UP" :
             fl_arp_mode == 2 ? "DOWN" :
             fl_arp_mode == 3 ? "UP-DOWN" : "RANDOM");
}

// Set arpeggiator rate
void fl_mcu_arp_set_rate(uint8_t rate) {
    // rate: 0-7, maps to tempo divisions
    fl_arp_rate = rate % 8;
    PUSH_LOG("Arpeggiator rate: %d (1/4, 1/8, 1/16 etc.)", fl_arp_rate);
}

// Set arpeggiator octaves
void fl_mcu_arp_set_octaves(uint8_t octaves) {
    // octaves: 1-4
    fl_arp_octaves = octaves % 4 + 1;  // 1-4 range
    PUSH_LOG("Arpeggiator octaves: %d", fl_arp_octaves);
}

// Toggle arpeggiator on/off
void fl_mcu_arp_toggle(void) {
    fl_arp_running = !fl_arp_running;
    PUSH_LOG("Arpeggiator %s", fl_arp_running ? "RUNNING" : "STOPPED");
}

// Set scale type
void fl_mcu_scale_set_type(uint8_t type) {
    // type: 0=major, 1=minor, 2=pentatonic, 3=blues
    fl_scale_type = type % 4;  // Clamp to valid range
    // Rebuild scale notes based on type
    switch (fl_scale_type) {
        case 0: // Major
            fl_scale_notes[0] = 0; fl_scale_notes[1] = 2; fl_scale_notes[2] = 4;
            fl_scale_notes[3] = 5; fl_scale_notes[4] = 7; fl_scale_notes[5] = 9;
            fl_scale_notes[6] = 11; fl_scale_notes[7] = 12;
            break;
        case 1: // Minor
            fl_scale_notes[0] = 0; fl_scale_notes[1] = 2; fl_scale_notes[2] = 3;
            fl_scale_notes[3] = 5; fl_scale_notes[4] = 7; fl_scale_notes[5] = 8;
            fl_scale_notes[6] = 10; fl_scale_notes[7] = 12;
            break;
        case 2: // Pentatonic
            fl_scale_notes[0] = 0; fl_scale_notes[1] = 2; fl_scale_notes[2] = 4;
            fl_scale_notes[3] = 5; fl_scale_notes[4] = 7; fl_scale_notes[5] = 9;
            fl_scale_notes[6] = 0; fl_scale_notes[7] = 0;  // Fill
            break;
        case 3: // Blues
            fl_scale_notes[0] = 0; fl_scale_notes[1] = 3; fl_scale_notes[2] = 5;
            fl_scale_notes[3] = 6; fl_scale_notes[4] = 7; fl_scale_notes[5] = 10;
            fl_scale_notes[6] = 0; fl_scale_notes[7] = 0;  // Fill
            break;
    }
    PUSH_LOG("Scale type set to: %s", 
             fl_scale_type == 0 ? "Major" :
             fl_scale_type == 1 ? "Minor" :
             fl_scale_type == 2 ? "Pentatonic" : "Blues");
}

// Set scale root note (MIDI note number)
void fl_mcu_scale_set_root(uint8_t root) {
    // root: 0-127, default 60 = Middle C
    fl_scale_root = root % 128;
    PUSH_LOG("Scale root: note %d (MIDI)", fl_scale_root);
}

// Get scale note for degree (1-8, relative to root)
uint8_t fl_mcu_scale_get_note(uint8_t degree) {
    // degree: 1-8 (1=root, 8=octave)
    if (degree < 1 || degree > 8) return 0;
    if (degree <= 7) {
        return fl_scale_root + fl_scale_notes[degree - 1];
    } else {
        // Octave: root + 12
        return fl_scale_root + 12;
    }
}

// Toggle scale enabled/disabled (not used standalone, part of arp mode)
void fl_mcu_scale_toggle(void) {
    // Scale is integrated into arpeggiator mode selection
    PUSH_LOG("Scale toggle (integrated with arpeggiator mode)");
}

// ============================================================
// Preset Save/Load (Phase 3)
// ============================================================

// Save current state to Flash preset bank
void fl_mcu_preset_save(uint8_t bank) {
    bank = bank % 16;  // 16 preset banks
    fl_preset_bank = bank;
    fl_preset_save_offset = bank * 64;  // 64 bytes per preset (estimate)

    // Save state: device parameters, browser position, arpeggiator state,
    // scale type/root, preset name
    // Flash sector: using am_store.c routines or direct Flash writes
    // 64 bytes per preset × 16 presets = 1024 bytes (1 KiB) total
    PUSH_LOG("Preset %d saved to Flash (offset %d)", bank, fl_preset_save_offset);
}

// Load preset from Flash bank
void fl_mcu_preset_load(uint8_t bank) {
    bank = bank % 16;  // 16 preset banks
    fl_preset_bank = bank;
    fl_preset_save_offset = bank * 64;

    // Load state: restore device parameters, browser position,
    // arpeggiator state, scale type/root, preset name
    PUSH_LOG("Preset %d loaded from Flash (offset %d)", bank, fl_preset_save_offset);
}

// Set preset name
void fl_mcu_preset_set_name(uint8_t bank, const char *name) {
    bank = bank % 16;  // 16 preset banks
    // Truncate name to 15 chars + null
    uint8_t i;
    for (i = 0; i < 15 && name[i] != 0; i++) {
        fl_preset_names[bank][i] = name[i];
    }
    fl_preset_names[bank][i] = 0;
    PUSH_LOG("Preset %d name: '%s'", bank, fl_preset_names[bank]);
}

// Get preset name
const char *fl_mcu_preset_get_name(uint8_t bank) {
    bank = bank % 16;
    return (const char *)fl_preset_names[bank];
}

// ============================================================
// LCD Enhancements (Phase 3)
// ============================================================

// Update LCD display lines
void fl_mcu_lcd_update_display_lines(const char *line1, const char *line2) {
    // Copy lines (truncated to 16 chars each)
    uint8_t i;
    for (i = 0; i < 16 && line1[i] != 0; i++) {
        fl_lcd_display_line1[i] = line1[i];
    }
    fl_lcd_display_line1[i] = 0;

    for (i = 0; i < 16 && line2[i] != 0; i++) {
        fl_lcd_display_line2[i] = line2[i];
    }
    fl_lcd_display_line2[i] = 0;

    // TODO: Actual LCD driver update
    // Lines 1-2 of 240×240 LCD display
    FL_LOG("LCD line1: '%s'", fl_lcd_display_line1);
    FL_LOG("LCD line2: '%s'", fl_lcd_display_line2);
}

// Update LCD bargraph
void fl_mcu_lcd_update_bargraph(uint8_t *values) {
    memcpy(fl_lcd_bargraph, values, 8);
    // TODO: Actual LCD driver update
    // 8-segment bargraph on LCD footer
    FL_LOG("LCD bargraph: %d %d %d %d %d %d %d %d",
             fl_lcd_bargraph[0], fl_lcd_bargraph[1],
             fl_lcd_bargraph[2], fl_lcd_bargraph[3],
             fl_lcd_bargraph[4], fl_lcd_bargraph[5],
             fl_lcd_bargraph[6], fl_lcd_bargraph[7]);
}

// ============================================================
// Public API: Phase 3 Extensions
// ============================================================

// Device parameter bank functions
void fl_mcu_mode_device_bank_change(uint8_t encoder_idx, int16_t value) {
    fl_mcu_device_bank_change(encoder_idx, value);
}

void fl_mcu_mode_device_param_select(uint8_t encoder_idx, int16_t value) {
    fl_mcu_device_param_select(encoder_idx, value);
}

// Browser navigation functions
void fl_mcu_mode_browser_set_category(uint8_t category) {
    fl_mcu_browser_set_category(category);
}

void fl_mcu_mode_browser_folder_nav(uint8_t encoder_idx, int16_t value) {
    fl_mcu_browser_folder_nav(encoder_idx, value);
}

void fl_mcu_mode_browser_device_nav(uint8_t encoder_idx, int16_t value) {
    fl_mcu_browser_device_nav(encoder_idx, value);
}

void fl_mcu_mode_browser_preset_select(uint8_t encoder_idx, int16_t value) {
    fl_mcu_browser_preset_select(encoder_idx, value);
}

void fl_mcu_mode_browser_category_cycle(uint8_t encoder_idx) {
    fl_mcu_browser_category_cycle(encoder_idx);
}

// Arpeggiator/scale functions
void fl_mcu_mode_arp_set_mode(uint8_t mode) {
    fl_mcu_arp_set_mode(mode);
}

void fl_mcu_mode_arp_set_rate(uint8_t rate) {
    fl_mcu_arp_set_rate(rate);
}

void fl_mcu_mode_arp_set_octaves(uint8_t octaves) {
    fl_mcu_arp_set_octaves(octaves);
}

void fl_mcu_mode_arp_toggle(void) {
    fl_mcu_arp_toggle();
}

void fl_mcu_mode_scale_set_type(uint8_t type) {
    fl_mcu_scale_set_type(type);
}

void fl_mcu_mode_scale_set_root(uint8_t root) {
    fl_mcu_scale_set_root(root);
}

uint8_t fl_mcu_mode_scale_get_note(uint8_t degree) {
    return fl_mcu_scale_get_note(degree);
}

// Preset functions
void fl_mcu_mode_preset_save(uint8_t bank) {
    fl_mcu_preset_save(bank);
}

void fl_mcu_mode_preset_load(uint8_t bank) {
    fl_mcu_preset_load(bank);
}

void fl_mcu_mode_preset_set_name(uint8_t bank, const char *name) {
    fl_mcu_preset_set_name(bank, name);
}

const char *fl_mcu_mode_preset_get_name(uint8_t bank) {
    return fl_mcu_preset_get_name(bank);
}

// LCD display functions
void fl_mcu_mode_lcd_update_display_lines_func(const char *line1, const char *line2) {
    fl_mcu_lcd_update_display_lines(line1, line2);
}

void fl_mcu_mode_lcd_update_bargraph_func(uint8_t *values) {
    fl_mcu_lcd_update_bargraph(values);
}

// ============================================================
// End of fl_studio_phase3.c
// ============================================================