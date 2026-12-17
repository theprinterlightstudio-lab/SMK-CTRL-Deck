/*
 * push_mode_phase2.c - PUSH Mode Phase 2 Enhancements
 * Fork directory: do not modify original files
 * 
 * Phase 2 adds: Browser navigation, track control, LCD enhancements.
 * Builds on Phase 1 (Pad colors + encoder navigation + transport).
 * Leverages existing SMK37 firmware infrastructure (encoder scanning, LCD driver, MIDI output).
 */

#include "push_mode_config.h"
#include <string.h>

// ============================================================
// Global Phase 2 State Extensions
// ============================================================
// Browser navigation state (new in Phase 2)
static uint8_t push_browser_page = 0;  // 0=device, 1=preset, 2=sample
static uint8_t push_browser_subpage = 0;  // 0=folder, 1=device, 2=preset
static uint8_t push_browser_direction = 0;  // 1=down/left, 2=up/right

// Track/session navigation state (new in Phase 2)
static int8_t push_track_offset = 0;       // Track offset for page scrolling
static int8_t push_scene_offset = 0;       // Scene offset for session view
static uint8_t push_track_select[16] = {0}; // Selected track per page (16 tracks)

// Pad state extensions (new in Phase 2)
static uint8_t push_pad_mutes[16] = {0};   // Pad mute states (16 pads)
static uint8_t push_pad_solos[16] = {0};   // Pad solo states (16 pads)

// LCD enhancement state
static char push_lcd_param_name[16] = {0}; // Current parameter name string
static uint8_t push_lcd_param_value[16] = {0}; // Current parameter value

// ============================================================
// Phase 2 Initialization
// ============================================================
void push_mode_phase2_init(void) {
    // Initialize Phase 2 state
    push_browser_page = 0;
    push_browser_subpage = 0;
    push_browser_direction = 0;
    push_track_offset = 0;
    push_scene_offset = 0;
    memset(push_track_select, 0, sizeof(push_track_select));
    memset(push_pad_mutes, 0, sizeof(push_pad_mutes));
    memset(push_pad_solos, 0, sizeof(push_pad_solos));
    memset(push_lcd_param_name, 0, sizeof(push_lcd_param_name));
    memset(push_lcd_param_value, 0, sizeof(push_lcd_param_value));

    PUSH_LOG("PUSH mode Phase 2 initialized - browser + track control active");
}

// ============================================================
// Phase 2 Task - Main Loop Entry (Phase 2 only)
// ============================================================
void push_mode_phase2_task(void) {
    // Process based on Phase 2 features

    // 1. Browser navigation (via Shift modifier - KNOB BANK + encoder press)
    //    - Shift+K1-K8: Navigate browser hierarchy
    //    - Phase 0 (Device): Browse devices in selected track
    //    - Phase 1 (Preset): Browse/recall presets
    //    - Phase 2 (Sample): Browse samples (if applicable)
    //    - Cycle: Device → Preset → Sample → Device

    // 2. Track control (encoder presses + shift)
    //    - Encoders K1-K8 can toggle mute/solo/arm per track
    //    - Per-track state tracking in push_pad_mutes[]/push_pad_solos[]

    // 3. LCD enhancements
    //    - Show parameter name + value on LCD rows 1-10
    //    - Show track name + scene info
    //    - Show 16-pad visualization with mute/solo status

    // TODO: Implement browser navigation logic
    // The KNOB BANK button provides Shift modifier
    // When Shift active + encoder turn: navigate browser pages

    // TODO: Implement track control logic
    // Mute/solo/arm toggles from encoder turns or pad presses
    // MIDI messages sent to Ableton via existing MIDI routing

    // TODO: Implement LCD parameter display
    // Show current parameter name and value on LCD
    // Update based on focus track/device/parameter
}

// ============================================================
// Browser Navigation (Phase 2)
// ============================================================
// From CSS script analysis (mode_1_configs_map):
// Browser navigation patterns with Shift modifier

// Device browser navigation (Shift + encoder on channel 9)
static void push_mode_browser_device_nav(uint8_t encoder_idx, int16_t value) {
    // encoder_idx: 0=K1 through 7=K8
    // value: 0-127 (direction/sensitivity)

    push_browser_page = 0;  // Device page
    push_browser_subpage = (push_browser_subpage + value + 4) % 4;  // 0-3 subpages

    PUSH_LOG("Browser device page: %d, subpage: %d (shift+encoder K%d)", 
             push_browser_page, push_browser_subpage, encoder_idx + 1);
}

// Preset browser navigation (Shift + encoder on channel 9)
static void push_mode_browser_preset_nav(uint8_t encoder_idx, int16_t value) {
    push_browser_page = 1;  // Preset page
    push_browser_subpage = (push_browser_subpage + value + 4) % 4;  // 0-3 subpages

    PUSH_LOG("Browser preset page: %d, subpage: %d (shift+encoder K%d)", 
             push_browser_page, push_browser_subpage, encoder_idx + 1);
}

// Sample browser navigation (Shift + encoder on channel 9)
static void push_mode_browser_sample_nav(uint8_t encoder_idx, int16_t value) {
    push_browser_page = 2;  // Sample page
    push_browser_subpage = (push_browser_subpage + value + 4) % 4;  // 0-3 subpages

    PUSH_LOG("Browser sample page: %d, subpage: %d (shift+encoder K%d)", 
             push_browser_page, push_browser_subpage, encoder_idx + 1);
}

// ============================================================
// Track Control (Phase 2)
// ============================================================
// From CSS script analysis - encoder mappings for track control

// Mute toggle per track
static void push_mode_track_mute_toggle(uint8_t track_idx) {
    // track_idx: 0-15 (16 pads/tracks)
    push_pad_mutes[track_idx] = (uint8_t)(!push_pad_mutes[track_idx]);
    // Send MIDI CC to Ableton: mute the track
    // Could use CC#2 (Solo) or a dedicated mute CC
    // Example: midi_send_cc(9, 2, push_pad_mutes[track_idx] > 64 ? 127 : 0);
    PUSH_LOG("Pad %d mute: %s", track_idx + 1, push_pad_mutes[track_idx] ? "ON" : "OFF");
}

// Solo toggle per track
static void push_mode_track_solo_toggle(uint8_t track_idx) {
    // track_idx: 0-15 (16 pads/tracks)
    push_pad_solos[track_idx] = (uint8_t)(!push_pad_solos[track_idx]);
    // Send MIDI CC to Ableton: solo the track
    // Example: midi_send_cc(9, 3, push_pad_solos[track_idx] > 64 ? 127 : 0);
    PUSH_LOG("Pad %d solo: %s", track_idx + 1, push_pad_solos[track_idx] ? "ON" : "OFF");
}

// Record arm toggle per track
static void push_mode_track_arm_toggle(uint8_t track_idx) {
    // track_idx: 0-15 (16 pads/tracks)
    // Could send record arm MIDI message
    PUSH_LOG("Pad %d record armed", track_idx + 1);
}

// ============================================================
// LCD Enhancements (Phase 2)
// ============================================================

// Update LCD with parameter name and value
void push_mode_lcd_update_param_display(const char *param_name, uint8_t value) {
    // Copy parameter name (truncated to fit LCD)
    uint8_t i;
    for (i = 0; i < sizeof(push_lcd_param_name) - 1 && param_name[i] != 0; i++) {
        push_lcd_param_name[i] = param_name[i];
    }
    push_lcd_param_name[i] = 0;

    // Copy value
    push_lcd_param_value[0] = value;

    // TODO: Actual LCD driver update
    // Row 1-10 of 240×240 LCD shows parameter name + value
    // Example: "Vol: 75" or "Send A: 45"
    PUSH_LOG("LCD param: %s = %d", push_lcd_param_name, value);
}

// Update LCD with track name
void push_mode_lcd_update_track_display(const char *track_name) {
    // Copy track name
    uint8_t i;
    for (i = 0; i < sizeof(push_lcd_param_name) - 1 && track_name[i] != 0; i++) {
        push_lcd_param_name[i] = track_name[i];
    }
    push_lcd_param_name[i] = 0;

    // TODO: Actual LCD driver update
    // Header row or dedicated track row
    PUSH_LOG("LCD track: %s", push_lcd_param_name);
}

// Update LCD with scene name
void push_mode_lcd_update_scene_display(const char *scene_name) {
    // Copy scene name
    uint8_t i;
    for (i = 0; i < sizeof(push_lcd_param_name) - 1 && scene_name[i] != 0; i++) {
        push_lcd_param_name[i] = scene_name[i];
    }
    push_lcd_param_name[i] = 0;

    PUSH_LOG("LCD scene: %s", push_lcd_param_name);
}

// ============================================================
// Public API: Phase 2 Extensions
// ============================================================

// Browser navigation (called when Shift + encoder on valid channel)
void push_mode_browser_nav(uint8_t encoder_idx, int16_t value) {
    // Determine current browser page and navigate
    switch (push_browser_page) {
        case 0: // Device navigation
            push_mode_browser_device_nav(encoder_idx, value);
            // Transition to preset phase after device selection
            push_browser_page = 1;
            break;

        case 1: // Preset navigation
            push_mode_browser_preset_nav(encoder_idx, value);
            // Cycle: device -> preset -> sample -> device
            push_browser_page = (push_browser_page + 1) % 3;
            break;

        case 2: // Sample navigation
            push_mode_browser_sample_nav(encoder_idx, value);
            // Cycle back to device
            push_browser_page = 0;
            break;
    }
}

// Track mute toggle (called from encoder/pad handling)
void push_mode_track_mute_toggle(uint8_t track_idx) {
    push_mode_track_mute_toggle(track_idx);
}

// Track solo toggle (called from encoder/pad handling)
void push_mode_track_solo_toggle(uint8_t track_idx) {
    push_mode_track_solo_toggle(track_idx);
}

// LCD parameter display update (called from main task)
void push_mode_lcd_update_param(const char *name, uint8_t value) {
    push_mode_lcd_update_param_display(name, value);
}

// LCD track display update (called from main task)
void push_mode_lcd_update_track(const char *name) {
    push_mode_lcd_update_track_display(name);
}

// LCD scene display update (called from main task)
void push_mode_lcd_update_scene(const char *name) {
    push_mode_lcd_update_scene_display(name);
}

// ============================================================
// End of push_mode_phase2.c
// ============================================================