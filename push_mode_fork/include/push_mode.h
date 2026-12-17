/*
 * push_mode.h - Ableton PUSH Mode API (Fork)
 * Do not modify original firmware files.
 * Provides clean API for implementing PUSH mode on SMK37 platform.
 */

#ifndef PUSH_MODE_H
#define PUSH_MODE_H

#include "push_mode_config.h"

/*=============================================================================
 * Public API Functions
 *============================================================================/

/** Initialize PUSH mode subsystem.
 *  Must be called once before any other PUSH functions.
 *  @note Resets all state and activates Phase 1 features by default.
 */
void push_mode_begin(void);

/** Shutdown PUSH mode subsystem.
 *  @note Restores previous mode of operation (FM1 RemoteMode, sequencer, etc).
 */
void push_mode_end(void);

/** Main PUSH mode task - call from main firmware loop.
 *  @param[in] delta_ms Time elapsed since last call (for debouncing/timing).
 */
void push_mode_task(uint32_t delta_ms);

/** Set the active PUSH mode feature set (Phase 1, 2, or 3).
 *  @param[in] features Bitmask of PUSH_FEATURE_* flags.
 *  @return true if the feature set was successfully activated.
 */
bool push_mode_set_features(uint8_t features);

/** Get the currently active feature set. */
uint8_t push_mode_get_features(void);

/** Set the browser navigation phase (device/preset/sample). */
void push_mode_set_browser_phase(uint8_t phase);

/** Get the current browser navigation phase. */
uint8_t push_mode_get_browser_phase(void);

/** Navigate browser with Shift+encoder. */
void push_mode_browser_nav(uint8_t encoder_idx, int16_t value);

/** Track mute toggle (called from encoder/pad handling). */
void push_mode_track_mute_toggle(uint8_t track_idx);

/** Track solo toggle (called from encoder/pad handling). */
void push_mode_track_solo_toggle(uint8_t track_idx);

/** LCD parameter display update (called from main task). */
void push_mode_lcd_update_param(const char *name, uint8_t value);

/** LCD track display update (called from main task). */
void push_mode_lcd_update_track(const char *name);

/** Set note mode (Scale/Arpeggiator/Full). */
void push_mode_note_set_mode(uint8_t mode);

/** Set scale type. */
void push_mode_scale_set(uint8_t scale_type);

/** Set scale root note. */
void push_mode_scale_set_root(uint8_t root);

/** Get scale note for degree. */
uint8_t push_mode_scale_get_note(uint8_t degree);

/** Arpeggiator functions. */
void push_mode_arp_set_pattern(uint8_t pattern);
void push_mode_arp_set_rate(uint8_t rate);
void push_mode_arp_toggle(void);

/** Session view functions. */
void push_mode_session_set_clip(uint8_t x, uint8_t y, uint8_t state);
void push_mode_session_set_bank(uint8_t bank);
void push_mode_session_scroll(int8_t dx, int8_t dy);
uint8_t push_mode_session_get_clip(uint8_t x, uint8_t y);

/** Preset save/load functions. */
void push_mode_preset_save(uint8_t bank);
void push_mode_preset_load(uint8_t bank);
void push_mode_preset_set_name(uint8_t bank, const char *name);
const char *push_mode_preset_get_name(uint8_t bank);

/** LCD display updates. */
void push_mode_lcd_update_display_lines(const char *line1, const char *line2);
void push_mode_lcd_update_bargraph(uint8_t *values);

/** Handle a pad press event (from 16 SMK37 pads).
 *  @param[in] pad_idx 0-15 which pad was pressed.
 *  @param[in] event_type PUSH_PAD_PLAY, PUSH_PAD_STOP, PUSH_PAD_REC, or PAD_COLOR_UPDATE.
 *  @param[in] color_name Ableton color string (e.g., "White", "Yellow") if event_type == PAD_COLOR_UPDATE.
 *  @return true if event was handled.
 */
bool push_mode_pad_pressed(uint8_t pad_idx, uint8_t event_type, const char *color_name);

/** Handle an encoder/knob turn event.
 *  @param[in] channel MIDI channel (9, 10, or 11).
 *  @param[in] encoder_idx 0-7 which encoder K1-K8.
 *  @param[in] value New encoder value 0-127.
 *  @param[in] shift_active true if Shift (KNOB BANK + press) is active.
 *  @return true if event was handled.
 */
bool push_mode_encoder_turn(uint8_t channel, uint8_t encoder_idx, int16_t value, bool shift_active);

/** Set the current parameter bank (for device parameter editing).
 *  @param[in] bank PUSH_PARAM_BANK_1 or PUSH_PARAM_BANK_2.
 */
void push_mode_set_bank(uint8_t bank);

/** Get the current parameter bank. */
uint8_t push_mode_get_bank(void);

/** Indicate that Ableton has changed a pad's color.
 *  Called when Ableton sends note-on/off messages with velocity changes.
 *  @param[in] pad_idx 0-15 which pad.
 *  @param[in] velocity 0-127 Ableton color velocity.
 */
void push_mode_ableton_pad_color(uint8_t pad_idx, uint8_t velocity);

/** Indicate that Ableton has changed a device parameter.
 *  Called when encoder values correspond to parameter edits.
 */
void push_mode_ableton_param_change(void);

/** Get the current transport state. */
bool push_mode_is_playing(void);
bool push_mode_is_record_armed(void);

/** Get the current track offset (for session navigation). */
int8_t push_mode_get_track_offset(void);
int8_t push_mode_get_scene_offset(void);

/** LCD display management (internal, called by push_mode_task). */
void push_mode_lcd_update_internal(void);

/*=============================================================================
 * Convenience Macros
 *============================================================================/
#define push_mode_is_phase1_active()   (push_mode_get_features() & PUSH_FEATURE_PHASE1)
#define push_mode_is_phase2_active()   (push_mode_get_features() & PUSH_FEATURE_PHASE2)
#define push_mode_is_phase3_active()   (push_mode_get_features() & PUSH_FEATURE_PHASE3)
#define push_mode_is_shift_on()        (push_mode_is_shift_active())

#ifdef __cplusplus
extern "C" {
#endif

#endif /* PUSH_MODE_H */