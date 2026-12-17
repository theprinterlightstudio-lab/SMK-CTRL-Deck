/*
 * fl_studio_state.c - FL Studio MCU Mode State Management
 * Fork directory: do not modify original files
 * 
 * Manages FL Studio MCU mode state machine, encoder mappings, and LCD output.
 * Coexists with PUSH mode, FM1 RemoteMode, and standard MCU/HUI protocol.
 * Leverages existing am_proto_mcu.c MCU/HUI infrastructure.
 */

#include "fl_studio_config.h"
#include <string.h>

// ============================================================
// Global FL Studio MCU Mode State
// ============================================================
static uint8_t fl_mcu_mode_state = FL_MODE_IDLE;
static uint8_t fl_active_mode = FL_FEATURE_PHASE1;  // Feature flag bitmask
static uint8_t fl_bank_selection = FL_PARAM_BANK_1;  // Current parameter bank
static uint8_t fl_shift_modifier = FL_SHIFT_MODIFIER_INACTIVE;
static uint32_t fl_transport_pending = 0;  // Pending transport action

// Pad state: current colors (16 pads, velocity 0-127)
static uint8_t fl_pad_colors[16] = {0};  // Initialize all pads off

// Encoder state: current values per channel (0-127)
// Index: [channel][encoder] where channel 7, 8, or 9
static int16_t fl_encoder_values[3][8] = {{0}};

// Track/session navigation state
static int8_t fl_track_offset = 0;
static int8_t fl_scene_offset = 0;

// Transport state
static bool fl_transport_playing = false;
static bool fl_record_armed = false;

// Browser navigation state
static uint8_t fl_browser_page = 0;  // 0=track, 1=plugin, 2=preset
static uint8_t fl_browser_direction = 0;  // 1=down/left, 2=up/right

// ============================================================
// FL Studio MCU Mode Initialization
// ============================================================
void fl_mcu_mode_init(void) {
    // Reset all state
    memset(fl_pad_colors, 0, sizeof(fl_pad_colors));
    memset(fl_encoder_values, 0, sizeof(fl_encoder_values));
    fl_browser_page = 0;
    fl_browser_direction = 0;
    fl_track_offset = 0;
    fl_scene_offset = 0;
    fl_transport_playing = false;
    fl_record_armed = false;
    fl_shift_modifier = FL_SHIFT_MODIFIER_INACTIVE;

    FL_LOG("FL Studio MCU mode initialized - Phase 1 active");
}

// ============================================================
// FL Studio MCU Mode Task - Main Loop Entry
// ============================================================
void fl_mcu_mode_task(void) {
    // Process based on active features
    if (fl_active_mode & FL_FEATURE_PHASE1) {
        fl_mcu_phase1_task();
    }
    if (fl_active_mode & FL_FEATURE_PHASE2) {
        fl_mcu_phase2_task();
    }
    if (fl_active_mode & FL_FEATURE_PHASE3) {
        fl_mcu_phase3_task();
    }

    // Update LCD display regardless of phase
    fl_mcu_lcd_update();
}

// ============================================================
// Phase 1 Core: Mixer Control + Transport + Basic LCD
// ============================================================
void fl_mcu_phase1_task(void) {
    // Process MCU messages from FL Studio host
    // - Encoder CC messages for mixer parameters (volume, pan, sends)
    // - Pad color changes (track colors)
    // - Transport Play/Stop/Record
    // - Browser navigation via shift modifier

    // TODO: Implement MCU message parsing for encoder updates
    // The existing am_proto_mcu.c already handles MCU inbound messages
    // Example: received CC#7 value 100 → set track volume

    // TODO: Process encoder value changes → send MCU messages to FL Studio
    // The existing MCU infrastructure routes these via am_proto_mcu.c

    // TODO: Handle transport button presses
    // Example: Play pad pressed → toggle FL Studio play/stop
}

// ============================================================
// Encoder Mapping: Channel 7 (Mixer Parameters - FL Studio MCU default)
// ============================================================
// From Generic.xml MCU mapping for FL Studio:
// K1 (CC#0): Track volume 1
// K2 (CC#1): Track pan 1
// K3 (CC#2): Track mute 1
// K4 (CC#3): Track solo 1
// K5 (CC#4): Track volume 2
// K6 (CC#5): Track pan 2
// K7 (CC#6): Track mute 2
// K8 (CC#7): Track solo 2

// Note: FL Studio MCU uses MIDI channel 7 by default for mixer controls
// The SMK37 encoders K1-K8 are mapped to these CC numbers per channel

static void fl_process_encoder_channel_7(uint8_t encoder_idx, int16_t new_value) {
    // encoder_idx: 0=K1 through 7=K8
    // new_value: 0-127

    fl_encoder_values[0][encoder_idx] = new_value;  // Channel 7 index

    switch (encoder_idx) {
        case 0: // K1 - Volume 1 (CC#0)
            // MCU: Send CC#0 value to FL Studio for track 1 volume
            // The existing am_proto_mcu.c routes MCU CC messages
            // am_mk_short(0xB0, 0, new_value); // CC#0
            break;

        case 1: // K2 - Pan 1 (CC#1)
            // MCU: Send CC#1 value to FL Studio for track 1 pan
            // am_mk_short(0xB0, 1, new_value); // CC#1
            break;

        case 2: // K3 - Mute 1 (CC#2)
            // MCU: Send CC#2 value (on/off) to FL Studio for track 1 mute
            // am_mk_short(0xB0, 2, new_value > 64 ? 127 : 0); // CC#2
            break;

        case 3: // K4 - Solo 1 (CC#3)
            // MCU: Send CC#3 value (on/off) to FL Studio for track 1 solo
            // am_mk_short(0xB0, 3, new_value > 64 ? 127 : 0); // CC#3
            break;

        case 4: // K5 - Volume 2 (CC#4)
            // MCU: Send CC#4 value to FL Studio for track 2 volume
            // am_mk_short(0xB0, 4, new_value); // CC#4
            break;

        case 5: // K6 - Pan 2 (CC#5)
            // MCU: Send CC#5 value to FL Studio for track 2 pan
            // am_mk_short(0xB0, 5, new_value); // CC#5
            break;

        case 6: // K7 - Mute 2 (CC#6)
            // MCU: Send CC#6 value (on/off) to FL Studio for track 2 mute
            // am_mk_short(0xB0, 6, new_value > 64 ? 127 : 0); // CC#6
            break;

        case 7: // K8 - Solo 2 (CC#7)
            // MCU: Send CC#7 value (on/off) to FL Studio for track 2 solo
            // am_mk_short(0xB0, 7, new_value > 64 ? 127 : 0); // CC#7
            break;
    }
}

// ============================================================
// Encoder Mapping: Channel 8 (Device Parameters / Browser)
// ============================================================
// From Generic.xml MCU mapping, extended for FL Studio:
// K1-K8 (CC#0-7): Device parameters, browser navigation

static void fl_process_encoder_channel_8(uint8_t encoder_idx, int16_t new_value) {
    // encoder_idx: 0=K1 through 7=K8
    // new_value: 0-127

    fl_encoder_values[1][encoder_idx] = new_value;  // Channel 8 index

    switch (encoder_idx) {
        case 0: // K1 - Device param 1 or Browser up
            // MCU: Could be device parameter CC#0 OR browser navigation
            // When shift active: browser navigation
            // When not shift: device parameter
            // am_mk_short(0xB0, 0, new_value); // CC#0
            break;

        case 1: // K2 - Device param 2 or Browser down
            // MCU: CC#1 for device param, or browser down
            // am_mk_short(0xB0, 1, new_value); // CC#1
            break;

        case 2: // K3 - Device param 3 or Browser left
            // MCU: CC#2 for device param, or browser left
            // am_mk_short(0xB0, 2, new_value); // CC#2
            break;

        case 3: // K4 - Device param 4 or Browser right
            // MCU: CC#3 for device param, or browser right
            // am_mk_short(0xB0, 3, new_value); // CC#3
            break;

        case 4: // K5 - Device param 5 or Plugin prev
            // MCU: CC#4 for device param, or plugin browser previous
            // am_mk_short(0xB0, 4, new_value); // CC#4
            break;

        case 5: // K6 - Device param 6 or Plugin next
            // MCU: CC#5 for device param, or plugin browser next
            // am_mk_short(0xB0, 5, new_value); // CC#5
            break;

        case 6: // K7 - Device param 7 or Preset prev
            // MCU: CC#6 for device param, or preset browser previous
            // am_mk_short(0xB0, 6, new_value); // CC#6
            break;

        case 7: // K8 - Device param 8 or Preset next
            // MCU: CC#7 for device param, or preset browser next
            // am_mk_short(0xB0, 7, new_value); // CC#7
            break;
    }
}

// ============================================================
// Encoder Mapping: Channel 9 (Track/Session Navigation)
// ============================================================
// From Generic.xml MCU mapping:
// K1-K8 (CC#0-7): Track navigation, scene navigation, session control

static void fl_process_encoder_channel_9(uint8_t encoder_idx, int16_t new_value) {
    // encoder_idx: 0=K1 through 7=K8
    // new_value: 0-127

    fl_encoder_values[2][encoder_idx] = new_value;  // Channel 9 index

    switch (encoder_idx) {
        case 0: // K1 - Track select prev
            // MCU: Select previous track
            // am_mk_fn(AM_MKF_CH_L, 1); am_mk_fn(AM_MKF_CH_L, 0);
            break;

        case 1: // K2 - Track select next
            // MCU: Select next track
            // am_mk_fn(AM_MKF_CH_R, 1); am_mk_fn(AM_MKF_CH_R, 0);
            break;

        case 2: // K3 - Scene select prev
            // MCU: Previous scene
            // Could send bank left command
            break;

        case 3: // K4 - Scene select next
            // MCU: Next scene
            // Could send bank right command
            break;

        case 4: // K5 - Master volume
            // MCU: Master fader control
            // am_mk_fader(0, new_value * 16); // 14-bit value
            break;

        case 5: // K6 - Send 1 level
            // MCU: Send level 1
            // am_mk_short(0xB0, 0x10 + 5, new_value); // SEND A on strip 5... actually MCU send CC n+20
            // Wait - MCU sends fader touch/position, sends are different
            // For MCU: sends are on CC 20+n per strip
            break;

        case 6: // K7 - Send 2 level
            // MCU: Send level 2
            // am_mk_short(0xB0, 0x10 + 6, new_value); // CC#6+20=26... hmm
            // Actually MCU send definitions: SEND A-E are CC 20-24 per strip
            break;

        case 7: // K8 - Shift/Modifier
            // MCU: Shift state or bank navigation
            break;
    }
}

// ============================================================
// Bank Navigation: Parameter Bank Prev / Next
// ============================================================
void fl_mcu_bank_prev(void) {
    // Switch to previous parameter bank
    if (fl_bank_selection > FL_PARAM_BANK_1) {
        fl_bank_selection = FL_PARAM_BANK_1;
    }
    FL_LOG("Bank switched to: Bank %d", fl_bank_selection + 1);
}

void fl_mcu_bank_next(void) {
    // Switch to next parameter bank
    if (fl_bank_selection < FL_PARAM_BANK_2) {
        fl_bank_selection = FL_PARAM_BANK_2;
    }
    FL_LOG("Bank switched to: Bank %d", fl_bank_selection + 1);
}

// ============================================================
// Shift Modifier Detection (KNOB BANK + encoder press)
// ============================================================
// When KNOB BANK button is pressed AND an encoder is turned,
// activate Shift modifier for browser navigation or transport.

bool fl_mcu_is_shift_active(void) {
    return fl_shift_modifier == FL_SHIFT_MODIFIER_ACTIVE;
}

void fl_mcu_set_shift_active(bool active) {
    fl_shift_modifier = active ? FL_SHIFT_MODIFIER_ACTIVE : FL_SHIFT_MODIFIER_INACTIVE;
    if (active) {
        FL_LOG("Shift modifier ACTIVE - browser navigation enabled");
    } else {
        FL_LOG("Shift modifier INACTIVE - normal encoder mode");
    }
}

// ============================================================
// Transport Controls (MCU standard)
// ============================================================
void fl_mcu_transport_play_toggle(void) {
    fl_transport_playing = !fl_transport_playing;
    // Send MCU CC to FL Studio: CC#66 (play) with appropriate value
    // The existing am_proto_mcu.c handles this via am_mk_fn(AM_MKF_PLAY, on)
    // am_mk_fn(AM_MKF_PLAY, fl_transport_playing ? 1 : 0);
    FL_LOG("Transport %s", fl_transport_playing ? "PLAY" : "STOP");
}

void fl_mcu_transport_stop_all(void) {
    fl_transport_playing = false;
    // Send MCU CC to FL Studio: CC#65 (stop)
    // am_mk_fn(AM_MKF_STOP, 1); am_mk_fn(AM_MKF_STOP, 0);
    FL_LOG("Transport STOP all");
}

void fl_mcu_transport_record_arm(void) {
    fl_record_armed = !fl_record_armed;
    // Send MCU CC to FL Studio: CC#67 (record)
    // am_mk_fn(AM_MKF_REC, fl_record_armed ? 1 : 0);
    FL_LOG("Record %s", fl_record_armed ? "ARMED" : "DISARMED");
}

// ============================================================
// LCD Display Update
// ============================================================
void fl_mcu_lcd_update(void) {
    // Update 240×240 LCD based on current FL Studio MCU mode state

    // Header row (row 0): "FL MCU" + status indicator
    // TODO: Implement actual LCD driver calls

    // Parameter rows (rows 1-10): Show current parameter name + value
    // depending on active phase and encoder focus
    // - Phase 1: Mixer track names + volume/pan values
    // - Phase 2: Device parameter names
    // - Phase 3: Browser navigation info

    // Pad grid row (row 11): Show 16 pad colors
    // For each of 16 pads: display colored square with velocity value
    // - Track colors from FL Studio
    // - Pad velocity reflects track color

    // Footer row (row 22): Transport status + browser arrows
    // TODO: Implement actual LCD driver calls

    FL_LOG("LCD update - state: %d", fl_mcu_mode_state);
}

// ============================================================
// Color Mapping: FL Studio Color → SMK37 Pad Velocity
// ============================================================
uint8_t fl_mcu_get_velocity_for_color(const char *color_name) {
    for (int i = 0; i < FL_COLOR_PALETTE_SIZE; i++) {
        if (strcmp(fl_color_palette[i].name, color_name) == 0) {
            return fl_color_palette[i].velocity;
        }
    }
    // Default: white at full brightness
    return 127;
}

// ============================================================
// Pad Color Update (from FL Studio host)
// ============================================================
void fl_mcu_pad_color_update(uint8_t pad_idx, const char *color_name) {
    // pad_idx: 0-15 (16 pads)
    // color_name: FL Studio color string

    if (pad_idx < 16) {
        uint8_t velocity = fl_mcu_get_velocity_for_color(color_name);
        fl_pad_colors[pad_idx] = velocity;

        // The existing MCU infrastructure handles pad LED feedback
        // through am_proto_mcu.c - notes or CC messages
        // Example: midi_send_note_on(0, pad_idx + 36, velocity); // Middle C octave

        FL_LOG("FL Studio pad %d color set to %s (velocity=%d)", pad_idx, color_name, velocity);
    }
}

// ============================================================
// MCU Event Processing (called from main firmware)
// ============================================================
// This function is called when the MCU/HUI adapter receives messages
// from FL Studio. It routes to the appropriate phase handler.

void fl_mcu_process_event(uint8_t event_type, uint8_t channel, uint8_t value) {
    // event_type: determines what kind of MCU event
    // channel: MIDI channel (7, 8, or 9 per MCU config)
    // value: the CC/note value

    switch (event_type) {
        case 1: // Encoder turn
            // Determine which channel's processing to use
            if (channel >= 7 && channel <= 9) {
                if (channel == 7) {
                    fl_process_encoder_channel_7(0, value);  // K1
                } else if (channel == 8) {
                    fl_process_encoder_channel_8(0, value);  // K1
                } else if (channel == 9) {
                    fl_process_encoder_channel_9(0, value);  // K1
                }
            }
            break;

        case 2: // Pad color update
            // FL Studio has sent a pad color change
            // We need to know which pad - this would come from the event structure
            // For now, log and handle generically
            FL_LOG("FL Studio MCU pad color event ch=%d val=%d", channel, value);
            break;

        case 3: // Transport control
            // Play/Stop/Record toggle
            if (channel == 9) {
                // MCU transport on channel 9
                // The existing am_proto_mcu.c handles AM_MKF_PLAY/STOP/REC
                // via am_mcu_on_rx and am_mk_fn
            }
            break;

        default:
            break;
    }
}

// ============================================================
// Public API helper: Get current mode
// ============================================================
uint8_t fl_mcu_mode_get_state(void) {
    return fl_mcu_mode_state;
}

uint8_t fl_mcu_mode_get_features(void) {
    return fl_active_mode;
}

int8_t fl_mcu_mode_get_track_offset(void) {
    return fl_track_offset;
}

int8_t fl_mcu_mode_get_scene_offset(void) {
    return fl_scene_offset;
}

// ============================================================
// End of fl_studio_state.c
// ============================================================