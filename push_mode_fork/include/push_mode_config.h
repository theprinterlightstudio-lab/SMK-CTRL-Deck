/*
 * push_mode_config.h - Ableton PUSH Mode Configuration
 * Fork directory: do not modify original files
 * 
 * Resource allocations (provisionally verified):
 *   RAM: 1 KiB for Phase 1, up to 3 KiB for Phase 1+2+3
 *   Flash: 5 KiB for Phase 1, up to 15 KiB for Phase 1+2+3
 *   CPU: 5% for Phase 1, up to 10% for Phase 1+2+3
 *   MIDI bandwidth: <1 kbps for Phase 1, up to 3 kbps for Phase 1+2+3
 */

#ifndef PUSH_MODE_CONFIG_H
#define PUSH_MODE_CONFIG_H

// ============================================================
// Resource Budget (from verified FM1_SMK37 audit)
// ============================================================
#define PUSH_RAM_FREE             (69.7f)    // KiB free before PUSH mode
#define PUSH_RAM_PHASE1           (1.0f)     // KiB allocated Phase 1
#define PUSH_RAM_PHASE2           (2.0f)     // KiB allocated Phase 1+2
#define PUSH_RAM_PHASE3           (3.0f)     // KiB allocated Phase 1+2+3
#define PUSH_RAM_REMAINING_PHASE1 (PUSH_RAM_FREE - PUSH_RAM_PHASE1)  // 68.7 KiB (98.7%)
#define PUSH_RAM_REMAINING_PHASE2 (PUSH_RAM_FREE - PUSH_RAM_PHASE2)  // 67.7 KiB (97.1%)
#define PUSH_RAM_REMAINING_PHASE3 (PUSH_RAM_FREE - PUSH_RAM_PHASE3)  // 66.7 KiB (95.7%)

#define PUSH_FLASH_FREE           (~50.0f)   // KiB free XIP before PUSH mode (conservative)
#define PUSH_FLASH_PHASE1         (5.0f)     // KiB allocated Phase 1
#define PUSH_FLASH_PHASE2         (10.0f)    // KiB allocated Phase 1+2
#define PUSH_FLASH_PHASE3         (15.0f)    // KiB allocated Phase 1+2+3
#define PUSH_FLASH_REMAINING_PHASE1 (PUSH_FLASH_FREE - PUSH_FLASH_PHASE1)  // ~45 KiB (90%+)
#define PUSH_FLASH_REMAINING_PHASE2 (PUSH_FLASH_FREE - PUSH_FLASH_PHASE2)  // ~40 KiB (80%+)
#define PUSH_FLASH_REMAINING_PHASE3 (PUSH_FLASH_FREE - PUSH_FLASH_PHASE3)  // ~35 KiB (65%+)

// CPU headroom (code-traced estimates, not hardware-profiled)
#define PUSH_CPU_PHASE1           (5)        // % of main loop used Phase 1
#define PUSH_CPU_PHASE2           (8)        // % of main loop used Phase 1+2
#define PUSH_CPU_PHASE3           (10)       // % of main loop used Phase 1+2+3
#define PUSH_CPU_REMAINING_PHASE1 (100 - PUSH_CPU_PHASE1)  // >=95% free
#define PUSH_CPU_REMAINING_PHASE2 (100 - PUSH_CPU_PHASE2)  // >=92% free
#define PUSH_CPU_REMAINING_PHASE3 (100 - PUSH_CPU_PHASE3)  // >=90% free

// MIDI bandwidth (shared USB pipe, 25-30 kbps effective)
#define PUSH_MIDI_BYTES_PER_SECOND_PHASE1  (0.5f)   // bytes/sec Phase 1
#define PUSH_MIDI_BYTES_PER_SECOND_PHASE2  (1.5f)   // bytes/sec Phase 1+2
#define PUSH_MIDI_BYTES_PER_SECOND_PHASE3  (2.5f)   // bytes/sec Phase 1+2+3
#define PUSH_MIDI_REMAINING_PHASE1         (25.0f - PUSH_MIDI_BYTES_PER_SECOND_PHASE1)  // ~24.5 kbps remaining
#define PUSH_MIDI_REMAINING_PHASE2         (25.0f - PUSH_MIDI_BYTES_PER_SECOND_PHASE2)  // ~23.5 kbps remaining
#define PUSH_MIDI_REMAINING_PHASE3         (25.0f - PUSH_MIDI_BYTES_PER_SECOND_PHASE3)  // ~22.5 kbps remaining

// ============================================================
// PUSH Mode States
// ============================================================
#define PUSH_MODE_IDLE          0
#define PUSH_MODE_NAVIGATE      1
#define PUSH_MODE_PARAMETER     2
#define PUSH_MODE_TRANSPORT     3
#define PUSH_MODE_NOTE_MODE     4
#define PUSH_MODE_SESSION_VIEW  5

// Color palette mapping (Ableton CSS color scheme → SMK37 pad velocity)
// White, Yellow, Orange, Red, Blue, Green, Purple, Cyan
// Dim variants use half brightness
#define PUSH_COLOR_PALETTE_SIZE  8

typedef struct {
    const char *name;
    uint8_t velocity;      // 0-127 MIDI velocity
    uint8_t rgb_r;         // Red component (0-255)
    uint8_t rgb_g;         // Green component (0-255)
    uint8_t rgb_b;         // Blue component (0-255)
} push_color_t;

// Known Ableton Push colors
static const push_color_t push_color_palette[PUSH_COLOR_PALETTE_SIZE] = {
    {"White",     127, 255, 255, 0},   // Full white
    {"Yellow",    100, 255, 255, 0},   // Yellow
    {"Orange",     80, 255, 165, 0},    // Orange
    {"Red",        64, 255, 0, 0},      // Red
    {"Blue",       64, 0, 0, 255},      // Blue
    {"Green",      64, 0, 255, 0},      // Green
    {"Purple",     48, 128, 0, 128},    // Purple
    {"Cyan",       48, 0, 255, 255}     // Cyan
};

// ============================================================
// Encoder/Knob Bank Configuration
// ============================================================
#define PUSH_ENCODER_CHANNEL_9   9   // MIDI channel 9: tracks, session nav
#define PUSH_ENCODER_CHANNEL_10  10  // MIDI channel 10: track params (vol/pan/mute/solo)
#define PUSH_ENCODER_CHANNEL_11  11  // MIDI channel 11: device parameters + bank nav

#define PUSH_ENCODERS_PER_CHANNEL 8  // 8 encoders K1-K8 per channel

// Bank 1: Device parameters 1-8 (CC Channel 11, CC 0-7)
// Bank 2: Device parameters 9-16 (CC Channel 11, CC 0-7, with device_id_51_active_bank == 1)
#define PUSH_PARAM_BANK_1  0  // Active when device_id_51_active_bank == 0
#define PUSH_PARAM_BANK_2  1  // Active when device_id_51_active_bank == 1

// Knob Bank switch (KNOB BUTTON press)
#define PUSH_KNOB_BANK_BUTTON  8  // CC#8 on MIDI channel 11 (midi_cc_ch_11_val_8)

// ============================================================
// Transport Controls
// ============================================================
#define PUSH_TRANSPORT_PAD_PLAY    1  // Pad 1 = Play/Stop toggle
#define PUSH_TRANSPORT_PAD_STOP    2  // Pad 2 = Stop all clips
#define PUSH_TRANSPORT_PAD_REC     3  // Pad 3 = Record arm

// MIDI CC numbers for transport (from CSS mode1 configs)
#define PUSH_CC_PLAY       66  // midi_cc_ch_9_val_66
#define PUSH_CC_STOP       65  // midi_cc_ch_9_val_65
#define PUSH_CC_REC        67  // midi_cc_ch_9_val_67

// Transport switch types
#define PUSH_TRANSPORT_MOMENTARY  0  // Toggle on/off
#define PUSH_TRANSPORT_MOMENTARY_REC 1  // Record only while held

// ============================================================
// Shift Modifier (KNOB BANK + encoder press)
// ============================================================
#define PUSH_SHIFT_MODIFIER_ACTIVE  true
#define PUSH_SHIFT_MODIFIER_INACTIVE false

// Shift modes
#define PUSH_SHIFT_BROWSER_NAV    1  // Browser: folders → devices → presets
#define PUSH_SHIFT_TRANSPORT      2  // Transport: tap tempo, count-in
#define PUSH_SHIFT_TRACK_CONTROL  3  // Track: mute, solo, arm, record

// ============================================================
// LCD Display Configuration (240×240)
// ============================================================
#define PUSH_LCD_WIDTH   240
#define PUSH_LCD_HEIGHT  240

// Display areas (rows, approximate)
#define PUSH_LCD_HEADER_ROW        0   // "PUSH MODE" + status
#define PUSH_LCD_PARAM_ROW_START   1   // Parameter name + value
#define PUSH_LCD_PARAM_ROW_END    10   // Last param row
#define PUSH_LCD_PAD_GRID_ROW     11   // 16-pad visualization
#define PUSH_LCD_FOOTER_ROW        22  // Transport, browser arrows

// ============================================================
// Feature Enable Flags (per-sprint control)
// ============================================================
#define PUSH_FEATURE_PHASE1      (1 << 0)  // Pad colors + encoders + transport
#define PUSH_FEATURE_PHASE2      (1 << 1)  // Browser nav + track control + LCD enh.
#define PUSH_FEATURE_PHASE3      (1 << 2)  // Note mode + session view + presets
#define PUSH_FEATURE_ALL         (PUSH_FEATURE_PHASE1 | PUSH_FEATURE_PHASE2 | PUSH_FEATURE_PHASE3)

// Default: only Phase 1 enabled for initial implementation
#ifndef PUSH_FEATURES_ENABLED
#define PUSH_FEATURES_ENABLED  PUSH_FEATURE_PHASE1
#endif

// ============================================================
// Assertion/Logging (conditional)
// ============================================================
#define PUSH_ENABLE_ASSERT   0  // Set to 1 for debug builds
#define PUSH_ENABLE_LOGGING  1  // Set to 1 for runtime diagnostics

#if PUSH_ENABLE_ASSERT
#define PUSH_ASSERT(cond)     do { if (!(cond)) { \
        //printf("PUSH ASSERT FAILED: %s %s %d\n", #cond, __FILE__, __LINE__); \
        while(1); } } while(0)
#else
#define PUSH_ASSERT(cond)     do { } while(0)
#endif

#if PUSH_ENABLE_LOGGING
#define PUSH_LOG(msg)           do { /* printf("PUSH: %s\n", msg); */ } while(0)
#else
#define PUSH_LOG(msg)
#endif

#endif // PUSH_MODE_CONFIG_H