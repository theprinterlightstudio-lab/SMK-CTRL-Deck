/*
 * fl_studio_phase2.c - FL Studio MCU Mode Phase 2 Enhancements
 * Fork directory: do not modify original files
 * 
 * Phase 2 adds: Browser navigation, track control, LCD enhancements.
 * Builds on Phase 1 (mixer control + transport + LCD basic).
 * Leverages existing am_proto_mcu.c MCU/HUI infrastructure.
 */

#include "fl_studio_config.h"
#include <string.h>

// ============================================================
// Global Phase 2 State Extensions
// ============================================================
// Browser navigation state (new in Phase 2)
static uint8_t fl_browser_phase = 0;  // 0=folder, 1=device, 2=preset
static uint8_t fl_browser_folder_idx = 0;
static uint8_t fl_browser_device_idx = 0;
static uint8_t fl_browser_preset_idx = 0;

// Track control state (new in Phase 2)
static uint8_t fl_track_mute[16] = {0};   // Track mute states (16 tracks)
static uint8_t fl_track_solo[16] = {0};   // Track solo states (16 tracks)
static uint8_t fl_track_arm[16] = {0};    // Track record-arm states (16 tracks)

// LCD enhancement state
static char fl_lcd_param_name[16] = {0};  // Current parameter name string
static uint8_t fl_lcd_param_value[16] = {0}; // Current parameter value

// ============================================================
// Phase 2 Initialization
// ============================================================
void fl_mcu_mode_phase2_init(void) {
    // Initialize Phase 2 state
    memset(fl_browser_folder_idx, 0, sizeof(fl_browser_folder_idx));
    memset(fl_browser_device_idx, 0, sizeof(fl_browser_device_idx));
    memset(fl_browser_preset_idx, 0, sizeof(fl_browser_preset_idx));
    memset(fl_track_mute, 0, sizeof(fl_track_mute));
    memset(fl_track_solo, 0, sizeof(fl_track_solo));
    memset(fl_track_arm, 0, sizeof(fl_track_arm));
    memset(fl_lcd_param_name, 0, sizeof(fl_lcd_param_name));
    memset(fl_lcd_param_value, 0, sizeof(fl_lcd_param_value));

    FL_LOG("FL Studio MCU mode Phase 2 initialized - browser + track control active");
}

// ============================================================
// Phase 2 Task - Main Loop Entry (Phase 2 only)
// ============================================================
void fl_mcu_mode_phase2_task(void) {
    // Process based on Phase 2 features

    // 1. Browser navigation (via Shift modifier)
    //    - Shift+K1-K8 on channel 8: navigate folder → device → preset
    //    - Encoder values reflect browser position

    // 2. Track control (mute/solo/arm)
    //    - Encoders on channel 7 can toggle mute/solo/arm
    //    - Per-track state tracking

    // 3. LCD enhancements
    //    - Show track name + parameter value
    //    - Show browser navigation path (folder/device/preset)

    // TODO: Implement browser navigation logic
    // The SMK37 has KNOB BANK button for Shift modifier
    // When Shift active + encoder turn: navigate browser

    // TODO: Implement track control logic
    // Mute/solo/arm toggles from encoder turns
    // MCU messages sent to FL Studio via am_proto_mcu.c

    // TODO: Implement LCD parameter display
    // Show current parameter name and value on row 1-10 of LCD
    // Update based on focus track/device
}

// ============================================================
// Browser Navigation (Phase 2)
// ============================================================
// From Generic.xml MCU mapping, Channel 8 with Shift active:
// K1-K8: Browser navigation

// Folder navigation (channel 8, shift active)
static void fl_mcu_browser_folder_nav(uint8_t encoder_idx, int16_t value) {
    // encoder_idx: 0=K1 through 7=K8
    // value: 0-127 (direction/sensitivity)

    fl_browser_folder_idx = (fl_browser_folder_idx + value) % 8;
    FL_LOG("Browser folder index: %d (shift+encoder K%d)", 
           fl_browser_folder_idx, encoder_idx + 1);

    // Could send MCU messages to FL Studio for browser navigation
    // The host fingerprint code would need to recognize these
}

// Device navigation (channel 8, shift active)
static void fl_mcu_browser_device_nav(uint8_t encoder_idx, int16_t value) {
    fl_browser_device_idx = (fl_browser_device_idx + value + 8) % 8;
    FL_LOG("Browser device index: %d (shift+encoder K%d)", 
           fl_browser_device_idx, encoder_idx + 1);
}

// Preset navigation (channel 8, shift active)
static void fl_mcu_browser_preset_nav(uint8_t encoder_idx, int16_t value) {
    fl_browser_preset_idx = (fl_browser_preset_idx + value + 8) % 8;
    FL_LOG("Browser preset index: %d (shift+encoder K%d)", 
           fl_browser_preset_idx, encoder_idx + 1);
}

// ============================================================
// Track Control (Phase 2)
// ============================================================
// Encoder channel 7 controls per-track parameters

// Mute toggle
static void fl_mcu_track_mute_toggle(uint8_t track_idx) {
    // track_idx: 0-15 (16 tracks)
    fl_track_mute[track_idx] = (uint8_t)(!fl_track_mute[track_idx]);
    // Send MCU message to FL Studio: mute CC for track (track_idx + 2)
    // am_mk_short(0xB0, track_idx + 2, fl_track_mute[track_idx] > 64 ? 127 : 0);
    FL_LOG("Track %d mute: %s", track_idx + 1, fl_track_mute[track_idx] ? "ON" : "OFF");
}

// Solo toggle
static void fl_mcu_track_solo_toggle(uint8_t track_idx) {
    // track_idx: 0-15 (16 tracks)
    fl_track_solo[track_idx] = (uint8_t)(!fl_track_solo[track_idx]);
    // Send MCU message to FL Studio: solo CC for track (track_idx + 3)
    // am_mk_short(0xB0, track_idx + 3, fl_track_solo[track_idx] > 64 ? 127 : 0);
    FL_LOG("Track %d solo: %s", track_idx + 1, fl_track_solo[track_idx] ? "ON" : "OFF");
}

// Record arm toggle
static void fl_mcu_track_arm_toggle(uint8_t track_idx) {
    // track_idx: 0-15 (16 tracks)
    fl_track_arm[track_idx] = (uint8_t)(!fl_track_arm[track_idx]);
    // Send MCU message to FL Studio: record arm CC for track
    FL_LOG("Track %d record armed: %s", track_idx + 1, fl_track_arm[track_idx] ? "ARMED" : "DISARMED");
}

// ============================================================
// LCD Enhancements (Phase 2)
// ============================================================

// Update LCD with parameter name and value
void fl_mcu_lcd_update_param_display(const char *param_name, uint8_t value) {
    // Copy parameter name (truncated to fit LCD)
    uint8_t i;
    for (i = 0; i < sizeof(fl_lcd_param_name) - 1 && param_name[i] != 0; i++) {
        fl_lcd_param_name[i] = param_name[i];
    }
    fl_lcd_param_name[i] = 0;

    // Copy value
    fl_lcd_param_value[0] = value;

    // TODO: Actual LCD driver update
    // Row 1-10 of 240×240 LCD shows parameter name + value
    // Example: "Vol Track 1: 75%" or "Send A: 45"
    FL_LOG("LCD param: %s = %d", fl_lcd_param_name, value);
}

// Update LCD with track name
void fl_mcu_lcd_update_track_display(const char *track_name) {
    // Copy track name
    uint8_t i;
    for (i = 0; i < sizeof(fl_lcd_param_name) - 1 && track_name[i] != 0; i++) {
        fl_lcd_param_name[i] = track_name[i];
    }
    fl_lcd_param_name[i] = 0;

    // TODO: Actual LCD driver update
    FL_LOG("LCD track: %s", fl_lcd_param_name);
}

// ============================================================
// Public API: Phase 2 Extensions
// ============================================================

// Browser navigation (called when Shift + encoder on channel 8)
void fl_mcu_mode_browser_nav(uint8_t encoder_idx, int16_t value) {
    // Determine current browser phase and navigate
    switch (fl_browser_phase) {
        case 0: // Folder navigation
            fl_mcu_browser_folder_nav(encoder_idx, value);
            // Transition to device phase after folder selection
            fl_browser_phase = 1;
            break;

        case 1: // Device navigation
            fl_mcu_browser_device_nav(encoder_idx, value);
            break;

        case 2: // Preset navigation
            fl_mcu_browser_preset_nav(encoder_idx, value);
            // Cycle: folder → device → preset → folder
            fl_browser_phase = (fl_browser_phase + 1) % 3;
            break;
    }
}

// Track mute toggle (called from encoder handling)
void fl_mcu_mode_track_mute_toggle(uint8_t track_idx) {
    fl_mcu_track_mute_toggle(track_idx);
}

// Track solo toggle (called from encoder handling)
void fl_mcu_mode_track_solo_toggle(uint8_t track_idx) {
    fl_mcu_track_solo_toggle(track_idx);
}

// Track record arm toggle (called from encoder handling)
void fl_mcu_mode_track_arm_toggle(uint8_t track_idx) {
    fl_mcu_track_arm_toggle(track_idx);
}

// LCD parameter display update (called from main task)
void fl_mcu_mode_lcd_update_param(const char *name, uint8_t value) {
    fl_mcu_lcd_update_param_display(name, value);
}

// LCD track display update (called from main task)
void fl_mcu_mode_lcd_update_track(const char *name) {
    fl_mcu_lcd_update_track_display(name);
}

// ============================================================
// End of fl_studio_phase2.c
// ============================================================