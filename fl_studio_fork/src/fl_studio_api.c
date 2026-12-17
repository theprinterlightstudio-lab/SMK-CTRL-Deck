/*
 * fl_studio_api.c - FL Studio MCU Mode Public API Implementation
 * Fork directory: do not modify original firmware files.
 * Implements the API declared in fl_studio.h.
 * Leverages existing am_proto_mcu.c MCU/HUI infrastructure.
 */

#include "fl_studio.h"
#include "fl_studio_config.h"
#include <string.h>

// Static function forward declarations
static void fl_internal_mcu_cc(uint8_t channel, uint8_t cc, uint8_t value);

// ============================================================
// Global State (defined in fl_studio_state.c and fl_studio_phase2.c, referenced here)
// ============================================================
extern uint8_t fl_active_mode;
extern uint8_t fl_bank_selection;
extern uint8_t fl_pad_colors[16];
extern bool fl_transport_playing;
extern bool fl_record_armed;
extern int8_t fl_track_offset;
extern int8_t fl_scene_offset;

// Phase 2 state (from fl_studio_phase2.c)
extern uint8_t fl_browser_phase;
extern uint8_t fl_browser_folder_idx;
extern uint8_t fl_browser_device_idx;
extern uint8_t fl_browser_preset_idx;
extern uint8_t fl_track_mute[16];
extern uint8_t fl_track_solo[16];
extern uint8_t fl_track_arm[16];
extern char fl_lcd_param_name[16];
extern uint8_t fl_lcd_param_value[16];
extern int8_t fl_track_offset;

// Phase 3 state (from fl_studio_phase3.c)
extern uint8_t fl_device_bank;
extern uint8_t fl_browser_depth;
extern uint8_t fl_browser_category;
extern uint8_t fl_arp_mode;
extern uint8_t fl_arp_rate;
extern uint8_t fl_arp_octaves;
extern bool fl_arp_running;
extern uint8_t fl_scale_type;
extern uint8_t fl_scale_root;
extern uint8_t fl_scale_notes[8];
extern uint8_t fl_preset_bank;
extern char fl_preset_names[16][16];
extern uint32_t fl_preset_save_offset;
extern char fl_lcd_display_line1[17];
extern char fl_lcd_display_line2[17];
extern uint8_t fl_lcd_bargraph[8];

// ============================================================
// Public API Implementations
// ============================================================

void fl_mcu_mode_begin(void) {
    // Initialize state from fl_studio_state.c and fl_studio_phase2.c
    fl_mcu_mode_init();

    // Set default feature set (Phase 1 only)
    fl_mcu_mode_set_features(FL_FEATURE_PHASE1);

    FL_LOG("FL Studio MCU mode started - Phase 1 active");
}

void fl_mcu_mode_end(void) {
    // Deactivate FL Studio MCU mode
    // The existing am_proto_mcu.c MCU/HUI protocol resumes
    fl_active_mode = 0;
    FL_LOG("FL Studio MCU mode stopped - standard MCU/HUI protocol resumes");
}

void fl_mcu_mode_task(uint32_t delta_ms) {
    // Main loop task - process events, update LCD, handle all phases
    if (fl_active_mode & FL_FEATURE_PHASE1) {
        fl_mcu_phase1_task();
    }
    if (fl_active_mode & FL_FEATURE_PHASE2) {
        fl_mcu_phase2_task();
    }
    if (fl_active_mode & FL_FEATURE_PHASE3) {
        fl_mcu_phase3_task();
    }
    fl_mcu_mode_lcd_update_internal();
}

bool fl_mcu_mode_set_features(uint8_t features) {
    // Validate that we're not enabling features beyond what's implemented
    uint8_t enabled = features & (FL_FEATURE_PHASE1 | FL_FEATURE_PHASE2 | FL_FEATURE_PHASE3);
    if (enabled) {
        fl_active_mode = enabled;
        FL_LOG("FL Studio MCU features activated: 0x%02X", enabled);
        return true;
    }
    return false;
}

uint8_t fl_mcu_mode_get_features(void) {
    return fl_active_mode;
}

// ============================================================
// Phase 2: Browser Navigation (from previous update)
// ============================================================

void fl_mcu_mode_set_browser_phase(uint8_t phase) {
    fl_browser_phase = phase % 3;  // Clamp to 0=folder, 1=device, 2=preset
    FL_LOG("Browser phase set to: %s", 
         fl_browser_phase == 0 ? "Folder" : 
         fl_browser_phase == 1 ? "Device" : "Preset");
}

uint8_t fl_mcu_mode_get_browser_phase(void) {
    return fl_browser_phase;
}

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
            // Cycle: folder -> device -> preset -> folder
            fl_browser_phase = (fl_browser_phase + 1) % 3;
            break;
    }
}

// ============================================================
// Phase 2: Track Control (from previous update)
// ============================================================

void fl_mcu_mode_track_mute_toggle(uint8_t track_idx) {
    fl_mcu_track_mute_toggle(track_idx);
}

void fl_mcu_mode_track_solo_toggle(uint8_t track_idx) {
    fl_mcu_track_solo_toggle(track_idx);
}

// ============================================================
// Phase 2: LCD Enhancements (from previous update)
// ============================================================

void fl_mcu_mode_lcd_update_param(const char *name, uint8_t value) {
    fl_mcu_lcd_update_param_display(name, value);
}

void fl_mcu_mode_lcd_update_track(const char *name) {
    fl_mcu_lcd_update_track_display(name);
}

// ============================================================
// Phase 3: Note Mode + Session View + Presets
// ============================================================

void fl_mcu_mode_note_set_mode(uint8_t mode) {
    fl_arp_mode = mode % 5;  // 0=off, 1=up, 2=down, 3=up-down, 4=random
    fl_arp_running = (fl_arp_mode > 0);
    FL_LOG("Note mode: %s", 
           fl_arp_mode == 0 ? "OFF" :
           fl_arp_mode == 1 ? "UP" :
           fl_arp_mode == 2 ? "DOWN" :
           fl_arp_mode == 3 ? "UP-DOWN" : "RANDOM");
}

void fl_mcu_mode_scale_set(uint8_t scale_type) {
    fl_mcu_scale_set_type(scale_type);
}

void fl_mcu_mode_scale_set_root(uint8_t root) {
    fl_mcu_scale_set_root(root);
}

uint8_t fl_mcu_mode_scale_get_note(uint8_t degree) {
    return fl_mcu_scale_get_note(degree);
}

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

// Session view / device bank functions
void fl_mcu_mode_device_bank_change(uint8_t encoder_idx, int16_t value) {
    fl_mcu_device_bank_change(encoder_idx, value);
}

void fl_mcu_mode_device_param_select(uint8_t encoder_idx, int16_t value) {
    fl_mcu_device_param_select(encoder_idx, value);
}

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
void fl_mcu_mode_lcd_update_display_lines(const char *line1, const char *line2) {
    fl_mcu_lcd_update_display_lines(line1, line2);
}

void fl_mcu_mode_lcd_update_bargraph(uint8_t *values) {
    fl_mcu_lcd_update_bargraph(values);
}

// Convenience checks
bool fl_mcu_mode_is_phase3_active(void) {
    return (fl_active_mode & FL_FEATURE_PHASE3) != 0;
}

bool fl_mcu_mode_is_phase2_active(void) {
    return (fl_active_mode & FL_FEATURE_PHASE2) != 0;
}

bool fl_mcu_mode_is_phase1_active(void) {
    return (fl_active_mode & FL_FEATURE_PHASE1) != 0;
}

// ============================================================
// Pad Management (from previous updates)
// ============================================================

void fl_mcu_mode_ableton_pad_color(uint8_t pad_idx, uint8_t velocity) {
    // Note: This function name is a legacy from the PUSH mode porting.
    // For FL Studio, it sets the pad color velocity.
    if (pad_idx < 16) {
        fl_pad_colors[pad_idx] = velocity;
        FL_LOG("FL Studio pad %d color velocity: %d", pad_idx, velocity);
    }
}

void fl_mcu_mode_set_playing(bool playing) {
    fl_transport_playing = playing;
    // Send MCU Play/Stop message to FL Studio
    // am_mk_fn(AM_MKF_PLAY, playing ? 1 : 0);
    FL_LOG("FL Studio transport %s", playing ? "PLAY" : "STOP");
}

void fl_mcu_mode_set_record_armed(bool armed) {
    fl_record_armed = armed;
    // Send MCU Record message to FL Studio
    // am_mk_fn(AM_MKF_REC, armed ? 1 : 0);
    FL_LOG("FL Studio record %s", armed ? "ARMED" : "DISARMED");
}

void fl_mcu_mode_lcd_update_internal(void) {
    // Call the LCD update from state .c
    fl_mcu_mode_lcd_update();
}

// ============================================================
// MIDI Output Helpers (static - would be replaced with real MCU routing)
// ============================================================

static void fl_internal_mcu_cc(uint8_t channel, uint8_t cc, uint8_t value) {
    // Placeholder: would call actual MCU message routing
    // The existing am_proto_mcu.c routes MCU CC messages via am_mk_short(0xB0, cc, value)
    // For now, just log
    // printf("MCU CC ch=%d cc=%d val=%d\n", channel, cc, value);
}

// ============================================================
// End of fl_studio_api.c
// ============================================================