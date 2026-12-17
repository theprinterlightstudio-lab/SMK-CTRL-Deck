/*
 * push_mode_api.c - PUSH Mode Public API Implementation
 * Fork directory: do not modify original firmware files.
 * Implements the API declared in push_mode.h.
 */

#include "push_mode.h"
#include "push_mode_config.h"
#include <string.h>

// Static function forward declarations
static void push_internal_midi_cc(uint8_t channel, uint8_t cc, uint8_t value);
static void push_internal_note_on(uint8_t channel, uint8_t note, uint8_t velocity);

// ============================================================
// Global State (defined in push_mode_state.c, referenced here)
 // ============================================================
extern uint8_t push_active_mode;
extern uint8_t push_bank_selection;
extern uint8_t push_pad_colors[16];
extern bool push_transport_playing;
extern bool push_record_armed;
extern int8_t push_track_offset;
extern int8_t push_scene_offset;

// ============================================================
// Public API Implementations
 // ============================================================

void push_mode_begin(void) {
    // Initialize state from push_mode_state.c
    push_mode_init();

    // Set default feature set (Phase 1 only)
    push_mode_set_features(PUSH_FEATURE_PHASE1);

    PUSH_LOG("PUSH mode started - Phase 1 active");
}

void push_mode_end(void) {
    // Could set active_mode back to RemoteMode or sequencer
    // For now, just deactivate PUSH mode
    push_active_mode = 0;
    PUSH_LOG("PUSH mode stopped");
}

void push_mode_task(uint32_t delta_ms) {
    // Main loop task - process events, update LCD, etc.
    if (push_active_mode & PUSH_FEATURE_PHASE1) {
        push_mode_phase1_task();
    }
    if (push_active_mode & PUSH_FEATURE_PHASE2) {
        push_mode_phase2_task();
    }
    if (push_active_mode & PUSH_FEATURE_PHASE3) {
        push_mode_phase3_task();
    }
    push_mode_lcd_update_internal();
}

bool push_mode_set_features(uint8_t features) {
    // Validate that we're not enabling features beyond what's implemented
    // For now, just accept and activate
    uint8_t enabled = features & (PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2 | PUSH_FEATURE_PHASE3);
    if (enabled) {
        push_active_mode = enabled;
        PUSH_LOG("PUSH features activated: 0x%02X", enabled);
        return true;
    }
    return false;
}

uint8_t push_mode_get_features(void) {
    return push_active_mode;
}

// ============================================================
// Phase 2: Browser Navigation
// ============================================================

void push_mode_set_browser_phase(uint8_t phase) {
    push_browser_page = phase % 3;  // Clamp to 0=device, 1=preset, 2=sample
    PUSH_LOG("Browser phase set to: %s", 
             push_browser_phase == 0 ? "Device" : 
             push_browser_phase == 1 ? "Preset" : "Sample");
}

uint8_t push_mode_get_browser_phase(void) {
    return push_browser_page;
}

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

// ============================================================
// Phase 2: Track Control
// ============================================================

void push_mode_track_mute_toggle(uint8_t track_idx) {
    push_mode_track_mute_toggle(track_idx);
}

void push_mode_track_solo_toggle(uint8_t track_idx) {
    push_mode_track_solo_toggle(track_idx);
}

// ============================================================
// Phase 2: LCD Enhancements
// ============================================================

void push_mode_lcd_update_param(const char *name, uint8_t value) {
    push_mode_lcd_update_param_display(name, value);
}

void push_mode_lcd_update_track(const char *name) {
    push_mode_lcd_update_track_display(name);
}

// ============================================================
// Phase 3: Note Mode + Session View + Presets
// ============================================================

void push_mode_note_set_mode(uint8_t mode) {
    push_mode_note_set_mode(mode);
}

void push_mode_scale_set(uint8_t scale_type) {
    push_mode_scale_set(scale_type);
}

void push_mode_scale_set_root(uint8_t root) {
    push_mode_scale_set_root(root);
}

uint8_t push_mode_scale_get_note(uint8_t degree) {
    return push_mode_scale_get_note(degree);
}

void push_mode_arp_set_pattern(uint8_t pattern) {
    push_mode_arp_set_pattern(pattern);
}

void push_mode_arp_set_rate(uint8_t rate) {
    push_mode_arp_set_rate(rate);
}

void push_mode_arp_toggle(void) {
    push_mode_arp_toggle();
}

// Session view functions
void push_mode_session_set_clip(uint8_t x, uint8_t y, uint8_t state) {
    push_mode_session_set_clip(x, y, state);
}

void push_mode_session_set_bank(uint8_t bank) {
    push_mode_session_set_bank(bank);
}

void push_mode_session_scroll(int8_t dx, int8_t dy) {
    push_mode_session_scroll(dx, dy);
}

uint8_t push_mode_session_get_clip(uint8_t x, uint8_t y) {
    return push_mode_session_get_clip(x, y);
}

// Preset functions
void push_mode_preset_save(uint8_t bank) {
    push_mode_preset_save(bank);
}

void push_mode_preset_load(uint8_t bank) {
    push_mode_preset_load(bank);
}

void push_mode_preset_set_name(uint8_t bank, const char *name) {
    push_mode_preset_set_name(bank, name);
}

const char *push_mode_preset_get_name(uint8_t bank) {
    return push_mode_preset_get_name(bank);
}

// LCD display updates
void push_mode_lcd_update_display_lines(const char *line1, const char *line2) {
    push_mode_lcd_update_display_lines(line1, line2);
}

void push_mode_lcd_update_bargraph(uint8_t *values) {
    push_mode_lcd_update_bargraph(values);
}

// ============================================================
// Pad Management
// ============================================================

bool push_mode_pad_pressed(uint8_t pad_idx, uint8_t event_type, const char *color_name) {
    bool handled = false;

    if (pad_idx >= 16) return false;

    switch (event_type) {
        case 1: // PUSH_PAD_PLAY (implementation-defined value)
            // Could map to clip launch or transport
            handled = true;
            break;

        case 2: // PUSH_PAD_STOP
            handled = true;
            break;

        case 3: // PUSH_PAD_REC
            handled = true;
            break;

        case 4: // PAD_COLOR_UPDATE
            if (color_name) {
                push_mode_pad_color_update(pad_idx, color_name);
                handled = true;
            }
            break;

        default:
            handled = false;
            break;
    }

    return handled;
}

bool push_mode_encoder_turn(uint8_t channel, uint8_t encoder_idx, int16_t value, bool shift_active) {
    bool handled = false;

    // Clamp channel to valid range
    if (channel < 9 || channel > 11) return false;
    if (encoder_idx >= 8) return false;

    // Determine which channel's processing to use
    switch (channel) {
        case 9:
            push_process_encoder_channel_9(encoder_idx, value);
            handled = true;
            break;

        case 10:
            push_process_encoder_channel_10(encoder_idx, value);
            handled = true;
            break;

        case 11:
            push_process_encoder_channel_11(encoder_idx, value);
            handled = true;
            break;
    }

    // Handle Shift modifier if active
    if (shift_active) {
        // Browser navigation or transport enhancements
        // Could navigate browser, change banks, etc.
        PUSH_LOG("Shift active with encoder %d on channel %d", encoder_idx, channel);
    }

    return handled;
}

void push_mode_set_bank(uint8_t bank) {
    if (bank == PUSH_PARAM_BANK_1 || bank == PUSH_PARAM_BANK_2) {
        push_bank_selection = bank;
        PUSH_LOG("Parameter bank set to: %s", 
                 bank == PUSH_PARAM_BANK_1 ? "Bank 1 (params 1-8)" : "Bank 2 (params 9-16)");
    }
}

uint8_t push_mode_get_bank(void) {
    return push_bank_selection;
}

void push_mode_ableton_pad_color(uint8_t pad_idx, uint8_t velocity) {
    if (pad_idx < 16) {
        push_pad_colors[pad_idx] = velocity;
        PUSH_LOG("Ableton pad %d color velocity: %d", pad_idx, velocity);
    }
}

void push_mode_ableton_param_change(void) {
    PUSH_LOG("Device parameter changed via encoder");
}

bool push_mode_is_playing(void) {
    return push_transport_playing;
}

bool push_mode_is_record_armed(void) {
    return push_record_armed;
}

int8_t push_mode_get_track_offset(void) {
    return push_track_offset;
}

int8_t push_mode_get_scene_offset(void) {
    return push_scene_offset;
}

void push_mode_lcd_update_internal(void) {
    // Call the LCD update from state .c
    push_mode_lcd_update();
}

// ==========================================================//
// MIDI Output Helpers (static - would be replaced with real MIDI)
// ============================================================

static void push_internal_midi_cc(uint8_t channel, uint8_t cc, uint8_t value) {
    // Placeholder: would call actual MIDI output function
    // e.g., midi_send_cc(channel, cc, value);
    // For now, just log
    // printf("MIDI CC ch=%d cc=%d val=%d\n", channel, cc, value);
}

static void push_internal_note_on(uint8_t channel, uint8_t note, uint8_t velocity) {
    // Placeholder: would call actual MIDI note function
    // printf("MIDI Note ch=%d note=%d vel=%d\n", channel, note, velocity);
}

// ==========================================================//
// End of push_mode_api.c
// ============================================================