/*
 * push_mode_state.c - PUSH Mode State Management
 * Fork directory: do not modify original files
 * 
 * Manages PUSH mode state machine, encoder mappings, and LCD output.
 * Coexists with FM1 RemoteMode and sequencer engines.
 */

#include "push_mode_config.h"
#include <string.h>

// ============================================================
// Global PUSH Mode State
// ============================================================
static uint8_t push_mode_state = PUSH_MODE_IDLE;
static uint8_t push_active_mode = PUSH_FEATURE_PHASE1;  // Feature flag bitmask
static uint8_t push_bank_selection = PUSH_PARAM_BANK_1;  // Current parameter bank
static uint8_t push_shift_modifier = PUSH_SHIFT_MODIFIER_INACTIVE;
static uint8_t push_transport_pending = 0;  // Pending transport action

// Color state: current pad colors (16 pads, velocity 0-127)
static uint8_t push_pad_colors[16] = {0};  // Initialize all pads off

// Encoder state: current values per channel (0-127)
static int16_t push_encoder_values[3][8] = {{0}};  // [channel][encoder]

// Browser navigation state
static uint8_t push_browser_page = 0;  // 0=device, 1=preset, 2=sample
static uint8_t push_browser_direction = 0;  // 1=down/left, 2=up/right

// Track/session navigation state
static int8_t push_track_offset = 0;
static int8_t push_scene_offset = 0;

// Transport state
static bool push_transport_playing = false;
static bool push_record_armed = false;

// ============================================================
// PUSH Mode Initialization
// ============================================================
void push_mode_init(void) {
    // Reset all state
    memset(push_pad_colors, 0, sizeof(push_pad_colors));
    memset(push_encoder_values, 0, sizeof(push_encoder_values));
    push_browser_page = 0;
    push_browser_direction = 0;
    push_track_offset = 0;
    push_scene_offset = 0;
    push_transport_playing = false;
    push_record_armed = false;
    push_shift_modifier = PUSH_SHIFT_MODIFIER_INACTIVE;

    PUSH_LOG("PUSH mode initialized - Phase 1 active");
}

// ============================================================
// PUSH Mode Task - Main Loop Entry
// ============================================================
void push_mode_task(void) {
    // Process based on active features
    if (push_active_mode & PUSH_FEATURE_PHASE1) {
        push_mode_phase1_task();
    }
    if (push_active_mode & PUSH_FEATURE_PHASE2) {
        push_mode_phase2_task();
    }
    if (push_active_mode & PUSH_FEATURE_PHASE3) {
        push_mode_phase3_task();
    }

    // Update LCD display regardless of phase
    push_mode_lcd_update();
}

// ============================================================
// Phase 1 Core: Pad Colors + Encoder Navigation + Transport
// ============================================================
void push_mode_phase1_task(void) {
    // Process MIDI messages from Ableton host
    // - Pad color changes (velocity values)
    // - Encoder CC messages for device parameters
    // - Transport Play/Stop/Record

    // TODO: Implement MIDI input parsing for pad color updates
    // Example: received CC#66 velocity 100 → set pad to Yellow

    // TODO: Process encoder value changes → send CC messages to Ableton
    // Example: encoder K1 turned → send CC#7 value change → Ableton device param

    // TODO: Handle transport button presses
    // Example: Pad 1 pressed → toggle Ableton play/stop
}

// ============================================================
// Encoder Mapping: Channel 9 (Tracks/Session Navigation)
// ============================================================
// From CSS script analysis:
// K1 (CC#7): Fader Selected (volume)
// K2 (CC#8): Pan Selected
// K3 (CC#9): Solo Selected
// K4 (CC#10): Send 1
// K5 (CC#11): Send 2
// K6 (CC#12): Play
// K7 (CC#13): Stop
// K8 (CC#14): Record

// Map SMK37 encoder values to Ableton CC messages for Channel 9
static void push_process_encoder_channel_9(uint8_t encoder_idx, int16_t new_value) {
    // encoder_idx: 0=K1 through 7=K8
    // new_value: 0-127

    push_encoder_values[0][encoder_idx] = new_value;

    switch (encoder_idx) {
        case 0: // K1 - Volume (CC#7)
            // Send CC#7 value to Ableton for track volume
            // midi_send_cc(9, 7, new_value);
            break;

        case 1: // K2 - Pan (CC#8)
            // Send CC#8 value to Ableton for track panning
            // midi_send_cc(9, 8, new_value);
            break;

        case 2: // K3 - Solo (CC#9)
            // Send CC#9 value (on/off) to Ableton for solo
            // midi_send_cc(9, 9, new_value > 64 ? 127 : 0);
            break;

        case 3: // K4 - Send 1 (CC#10)
            // Send CC#10 value to Ableton for send 1 level
            // midi_send_cc(9, 10, new_value);
            break;

        case 4: // K5 - Send 2 (CC#11)
            // Send CC#11 value to Ableton for send 2 level
            // midi_send_cc(9, 11, new_value);
            break;

        case 5: // K6 - Play (CC#12)
            // Toggle play/stop
            // if (new_value > 64) transport_toggle_play();
            break;

        case 6: // K7 - Stop (CC#13)
            // Stop all clips
            // if (new_value > 64) transport_stop_all();
            break;

        case 7: // K8 - Record (CC#14)
            // Record arm toggle
            // if (new_value > 64) transport_toggle_record();
            break;
    }
}

// ============================================================
// Encoder Mapping: Channel 10 (Track Parameters: vol/pan/mute/solo)
// ============================================================
// From CSS script analysis:
// K1 (CC#0): Volume 1
// K2 (CC#1): Pan 1
// K3 (CC#2): Mute 1
// K4 (CC#3): Solo 1
// K5 (CC#4): Volume 2
// K6 (CC#5): Pan 2
// K7 (CC#6): Mute 2
// K8 (CC#7): Solo 2

static void push_process_encoder_channel_10(uint8_t encoder_idx, int16_t new_value) {
    push_encoder_values[1][encoder_idx] = new_value;

    switch (encoder_idx) {
        case 0: // K1 - Volume 1 (CC#0)
            // midi_send_cc(10, 0, new_value);
            break;

        case 1: // K2 - Pan 1 (CC#1)
            // midi_send_cc(10, 1, new_value);
            break;

        case 2: // K3 - Mute 1 (CC#2)
            // midi_send_cc(10, 2, new_value > 64 ? 127 : 0);
            break;

        case 3: // K4 - Solo 1 (CC#3)
            // midi_send_cc(10, 3, new_value > 64 ? 127 : 0);
            break;

        case 4: // K5 - Volume 2 (CC#4)
            // midi_send_cc(10, 4, new_value);
            break;

        case 5: // K6 - Pan 2 (CC#5)
            // midi_send_cc(10, 5, new_value);
            break;

        case 6: // K7 - Mute 2 (CC#6)
            // midi_send_cc(10, 6, new_value > 64 ? 127 : 0);
            break;

        case 7: // K8 - Solo 2 (CC#7)
            // midi_send_cc(10, 7, new_value > 64 ? 127 : 0);
            break;
    }
}

// ============================================================
// Encoder Mapping: Channel 11 (Device Parameters + Bank Nav)
// ============================================================
// From CSS script analysis:
// K1-K8 (CC#0-7): Parameter Bank 1 or 2 (params 1-8 or 9-16)
// CC#8: Bank Prev → picks bank_prev_id_70
// CC#9: Bank Next → picks bank_next_id_71
// device_id_51_active_bank selects which bank

static void push_process_encoder_channel_11(uint8_t encoder_idx, int16_t new_value) {
    push_encoder_values[2][encoder_idx] = new_value;

    // Determine active parameter bank
    bool bank2_active = (/* device_id_51_active_bank == 1 */ true);  // placeholder

    switch (encoder_idx) {
        case 0: // K1 - Param 1 or Param 9
            if (bank2_active) {
                // midi_send_cc(11, 0, new_value); // Param 9
            } else {
                // midi_send_cc(11, 0, new_value); // Param 1
            }
            break;

        case 1: // K2 - Param 2 or Param 10
            if (bank2_active) {
                // midi_send_cc(11, 1, new_value); // Param 10
            } else {
                // midi_send_cc(11, 1, new_value); // Param 2
            }
            break;

        case 2: // K3 - Param 3 or Param 11
            if (bank2_active) {
                // midi_send_cc(11, 2, new_value); // Param 11
            } else {
                // midi_send_cc(11, 2, new_value); // Param 3
            }
            break;

        case 3: // K4 - Param 4 or Param 12
            if (bank2_active) {
                // midi_send_cc(11, 3, new_value); // Param 12
            } else {
                // midi_send_cc(11, 3, new_value); // Param 4
            }
            break;

        case 4: // K5 - Param 5 or Param 13
            if (bank2_active) {
                // midi_send_cc(11, 4, new_value); // Param 13
            } else {
                // midi_send_cc(11, 4, new_value); // Param 5
            }
            break;

        case 5: // K6 - Param 6 or Param 14
            if (bank2_active) {
                // midi_send_cc(11, 5, new_value); // Param 14
            } else {
                // midi_send_cc(11, 5, new_value); // Param 6
            }
            break;

        case 6: // K7 - Param 7 or Param 15
            if (bank2_active) {
                // midi_send_cc(11, 6, new_value); // Param 15
            } else {
                // midi_send_cc(11, 6, new_value); // Param 7
            }
            break;

        case 7: // K8 - Param 8 or Param 16
            if (bank2_active) {
                // midi_send_cc(11, 7, new_value); // Param 16
            } else {
                // midi_send_cc(11, 7, new_value); // Param 8
            }
            break;
    }
}

// ============================================================
// Bank Navigation: Bank Prev / Bank Next
// ============================================================
// From CSS: midi_cc_ch_11_val_8 (CC#8) → bank_prev_id_70
//           midi_cc_ch_11_val_9 (CC#9) → bank_next_id_71

void push_mode_bank_prev(void) {
    // Switch to previous parameter bank
    if (push_bank_selection > PUSH_PARAM_BANK_1) {
        push_bank_selection = PUSH_PARAM_BANK_1;
    }
    // Could also cycle: Bank 1 → Bank 2 → Bank 1
    PUSH_LOG("Bank switched to: Bank %d", push_bank_selection + 1);
}

void push_mode_bank_next(void) {
    // Switch to next parameter bank
    if (push_bank_selection < PUSH_PARAM_BANK_2) {
        push_bank_selection = PUSH_PARAM_BANK_2;
    }
    PUSH_LOG("Bank switched to: Bank %d", push_bank_selection + 1);
}

// ============================================================
// Shift Modifier Detection (KNOB BANK + encoder press)
// ============================================================
// When KNOB BANK button (CC#8 on Ch11) is pressed AND an encoder is turned,
// activate Shift modifier for browser navigation or transport.

bool push_mode_is_shift_active(void) {
    return push_shift_modifier == PUSH_SHIFT_MODIFIER_ACTIVE;
}

void push_mode_set_shift_active(bool active) {
    push_shift_modifier = active ? PUSH_SHIFT_MODIFIER_ACTIVE : PUSH_SHIFT_MODIFIER_INACTIVE;
    if (active) {
        PUSH_LOG("Shift modifier ACTIVE - browser navigation enabled");
    } else {
        PUSH_LOG("Shift modifier INACTIVE - normal encoder mode");
    }
}

// ============================================================
// Transport Controls
// ============================================================
void push_mode_transport_play_toggle(void) {
    push_transport_playing = !push_transport_playing;
    // Send MIDI CC to Ableton: CC#66 (play) with appropriate velocity
    // midi_send_cc(9, 66, push_transport_playing ? 127 : 0);
    PUSH_LOG("Transport %s", push_transport_playing ? "PLAY" : "STOP");
}

void push_mode_transport_stop_all(void) {
    push_transport_playing = false;
    // Send MIDI CC to Ableton: CC#65 (stop)
    // midi_send_cc(9, 65, 127);
    PUSH_LOG("Transport STOP all clips");
}

void push_mode_transport_record_arm(void) {
    push_record_armed = !push_record_armed;
    // Send MIDI CC to Ableton: CC#67 (record)
    // midi_send_cc(9, 67, push_record_armed ? 127 : 0);
    PUSH_LOG("Record %s", push_record_armed ? "ARMED" : "DISARMED");
}

// ============================================================
// LCD Display Update
// ============================================================
void push_mode_lcd_update(void) {
    // Update 240×240 LCD based on current PUSH mode state

    // Header row (row 0): "PUSH MODE" + status indicator
    // lcd_set_cursor(0, 0);
    // lcd_print("PUSH MODE   ");

    // Parameter row (rows 1-10): Show current parameter name + value
    // depending on active phase and encoder focus

    // Pad grid row (row 11): Show 16 pad colors
    // For each of 16 pads: display colored square with velocity value

    // Footer row (row 22): Transport status + browser arrows
    // lcd_set_cursor(0, 22);
    // if (push_transport_playing) lcd_print("│▶│ ");
    // else lcd_print("│◀│ ");

    // TODO: Implement actual LCD driver calls
    PUSH_LOG("LCD update - state: %d", push_mode_state);
}

// ============================================================
// Color Mapping: Ableton Color → SMK37 Pad Velocity
// ============================================================
uint8_t push_mode_get_velocity_for_color(const char *color_name) {
    for (int i = 0; i < PUSH_COLOR_PALETTE_SIZE; i++) {
        if (strcmp(push_color_palette[i].name, color_name) == 0) {
            return push_color_palette[i].velocity;
        }
    }
    // Default: white at full brightness
    return 127;
}

// ============================================================
// Pad Color Update (from Ableton host)
// ============================================================
void push_mode_pad_color_update(uint8_t pad_idx, const char *color_name) {
    // pad_idx: 0-15 (16 pads)
    // color_name: Ableton color string

    if (pad_idx < 16) {
        uint8_t velocity = push_mode_get_velocity_for_color(color_name);
        push_pad_colors[pad_idx] = velocity;

        // Send LED feedback to pad
        // midi_send_note_on(0, pad_idx + 36, velocity); // Middle C octave
        // or: midi_send_cc(... depending on Ableton mapping)

        PUSH_LOG("Pad %d set to %s (velocity=%d)", pad_idx, color_name, velocity);
    }
}

// ==========================================================//
// End of push_mode_state.c
// ============================================================