/*
 * fl_studio.h - FL Studio MCU Mode API (Fork)
 * Do not modify original firmware files.
 * Provides clean API for implementing FL Studio MCU mode on SMK37 platform.
 * Leverages existing am_proto_mcu.c MCU/HUI infrastructure.
 */

#ifndef FL_STUDIO_H
#define FL_STUDIO_H

#include "fl_studio_config.h"

/*=============================================================================
 * Public API Functions
 *============================================================================/

/** Initialize FL Studio MCU mode subsystem.
 *  Must be called once before any other FL Studio functions.
 *  @note Initializes the MCU protocol state and activates Phase 1 features by default.
 *  @note Does NOT modify the global MCU protocol - it operates on top of it.
 */
void fl_mcu_mode_begin(void);

/** Shutdown FL Studio MCU mode subsystem.
 *  @note Deactivates FL Studio mode; standard MCU/HUI protocol resumes.
 */
void fl_mcu_mode_end(void);

/** Main FL Studio MCU mode task - call from main firmware loop.
 *  @param[in] delta_ms Time elapsed since last call (for debouncing/timing).
 *  @note Processes MCU messages, updates LCD, handles encoder events.
 *  @note Must be called regularly from the main firmware loop.
 */
void fl_mcu_mode_task(uint32_t delta_ms);

/** Set the active FL Studio MCU mode feature set (Phase 1, 2, or 3).
 *  @param[in] features Bitmask of FL_FEATURE_* flags.
 *  @return true if the feature set was successfully activated.
 *  @note Phase 1 is minimum viable; Phases 2+ add browser/device controls.
 */
bool fl_mcu_mode_set_features(uint8_t features);

/** Get the currently active feature set. */
uint8_t fl_mcu_mode_get_features(void);

/** Set the browser navigation phase (folder/device/preset). */
void fl_mcu_mode_set_browser_phase(uint8_t phase);

/** Get the current browser navigation phase. */
uint8_t fl_mcu_mode_get_browser_phase(void);

/** Navigate browser with Shift+encoder on channel 8. */
void fl_mcu_mode_browser_nav(uint8_t encoder_idx, int16_t value);

/** Track mute toggle (called from encoder handling). */
void fl_mcu_mode_track_mute_toggle(uint8_t track_idx);

/** Track solo toggle (called from encoder handling). */
void fl_mcu_mode_track_solo_toggle(uint8_t track_idx);

/** LCD parameter display update (called from main task). */
void fl_mcu_mode_lcd_update_param(const char *name, uint8_t value);

/** LCD track display update (called from main task). */
void fl_mcu_mode_lcd_update_track(const char *name);

/** Note mode functions. */
void fl_mcu_mode_note_set_mode(uint8_t mode);
void fl_mcu_mode_scale_set(uint8_t scale_type);
void fl_mcu_mode_scale_set_root(uint8_t root);
uint8_t fl_mcu_mode_scale_get_note(uint8_t degree);

/** Arpeggiator functions. */
void fl_mcu_mode_arp_set_mode(uint8_t mode);
void fl_mcu_mode_arp_set_rate(uint8_t rate);
void fl_mcu_mode_arp_set_octaves(uint8_t octaves);
void fl_mcu_mode_arp_toggle(void);

/** Session view / device bank functions. */
void fl_mcu_mode_device_bank_change(uint8_t encoder_idx, int16_t value);
void fl_mcu_mode_device_param_select(uint8_t encoder_idx, int16_t value);
void fl_mcu_mode_browser_set_category(uint8_t category);
void fl_mcu_mode_browser_folder_nav(uint8_t encoder_idx, int16_t value);
void fl_mcu_mode_browser_device_nav(uint8_t encoder_idx, int16_t value);
void fl_mcu_mode_browser_preset_select(uint8_t encoder_idx, int16_t value);
void fl_mcu_mode_browser_category_cycle(uint8_t encoder_idx);

/** Preset save/load functions. */
void fl_mcu_mode_preset_save(uint8_t bank);
void fl_mcu_mode_preset_load(uint8_t bank);
void fl_mcu_mode_preset_set_name(uint8_t bank, const char *name);
const char *fl_mcu_mode_preset_get_name(uint8_t bank);

/** LCD display updates. */
void fl_mcu_mode_lcd_update_display_lines(const char *line1, const char *line2);
void fl_mcu_mode_lcd_update_bargraph(uint8_t *values);

/** Convenience: check if Phase 3 features are active. */
bool fl_mcu_mode_is_phase3_active(void);

/** Convenience: check if Phase 2 features are active. */
bool fl_mcu_mode_is_phase2_active(void);

/** Convenience: check if Phase 1 features are active. */
bool fl_mcu_mode_is_phase1_active();

// ============================================================
// Pad Management
// ============================================================

/** Handle a pad press event (from 16 SMK37 pads).
 *  @param[in] pad_idx 0-15 which pad was pressed.
 *  @param[in] event_type Event type (FL_PAD_COLOR_UPDATE, etc.).
 *  @param[in] color_name FL Studio color string (e.g., "Cyan", "Yellow") if event_type == FL_PAD_COLOR_UPDATE.
 *  @return true if event was handled.
 *  @note Updates pad color and sends MCU LED feedback to FL Studio.
 */
bool fl_mcu_mode_pad_pressed(uint8_t pad_idx, uint8_t event_type, const char *color_name);

/** Indicate that FL Studio has changed a pad's color.
 *  Called when FL Studio sends note-on/off messages with velocity changes.
 *  @param[in] pad_idx 0-15 which pad.
 *  @param[in] velocity 0-127 FL Studio color velocity.
 *  @note Sends MCU note-on message to FL Studio for pad LED feedback.
 */
void fl_mcu_mode_ableton_pad_color(uint8_t pad_idx, uint8_t velocity);

/** Get the current pad color velocity for the given pad index. */
uint8_t fl_mcu_mode_get_pad_color(uint8_t pad_idx);

/** Handle an encoder/knob turn event for FL Studio MCU.
 *  @param[in] channel MIDI channel (7, 8, or 9 - MCU default channels).
 *  @param[in] encoder_idx 0-7 which encoder K1-K8.
 *  @param[in] value New encoder value 0-127.
 *  @param[in] shift_active true if Shift (KNOB BANK + press) is active.
 *  @return true if event was handled.
 *  @note Routes to the appropriate channel's encoder mapping.
 *  @note The existing am_proto_mcu.c handles the MCU protocol routing.
 */
bool fl_mcu_mode_encoder_turn(uint8_t channel, uint8_t encoder_idx, int16_t value, bool shift_active);

/** Set the current parameter bank (for device parameter editing).
 *  @param[in] bank FL_PARAM_BANK_1 or FL_PARAM_BANK_2.
 *  @note Controls which set of 8 parameters the encoders map to.
 */
void fl_mcu_mode_set_bank(uint8_t bank);

/** Get the current parameter bank. */
uint8_t fl_mcu_mode_get_bank(void);

/** Indicate that FL Studio has toggled play/stop.
 *  @param[in] playing true if FL Studio is now playing.
 *  @note Sends MCU Play/Stop message to FL Studio.
 */
void fl_mcu_mode_set_playing(bool playing);

/** Indicate that FL Studio record arming has changed.
 *  @param[in] armed true if FL Studio record is armed.
 *  @note Sends MCU Record message to FL Studio.
 */
void fl_mcu_mode_set_record_armed(bool armed);

// ============================================================
// LCD Display Management (internal, called by fl_mcu_mode_task)
// ============================================================

/** LCD display management (internal, called by fl_mcu_mode_task). */
void fl_mcu_mode_lcd_update_internal(void);

/** Get the current track offset (for session navigation). */
int8_t fl_mcu_mode_get_track_offset(void);

/** Get the current scene offset (for scene navigation). */
int8_t fl_mcu_mode_get_scene_offset(void);

// ============================================================
 * Convenience Macros
 *============================================================================/
#define fl_mcu_mode_is_phase1_active()   (fl_mcu_mode_get_features() & FL_FEATURE_PHASE1)
#define fl_mcu_mode_is_phase2_active()   (fl_mcu_mode_get_features() & FL_FEATURE_PHASE2)
#define fl_mcu_mode_is_phase3_active()   (fl_mcu_mode_get_features() & FL_FEATURE_PHASE3)
#define fl_mcu_mode_is_shift_on()        (fl_mcu_mode_is_shift_active())

#ifdef __cplusplus
extern "C" {
#endif

#endif /* FL_STUDIO_H */

/*=============================================================================
 * Inline convenience declarations (static, defined in .c)
 *============================================================================/

/** Check if Shift modifier is currently active. */
bool fl_mcu_mode_is_shift_active(void);

/*=============================================================================
 * End of fl_studio.h
 *============================================================================/
 */

#ifdef __cplusplus
extern "C" {
#endif

#endif /* FL_STUDIO_H */