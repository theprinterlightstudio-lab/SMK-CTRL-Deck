/*
 * fl_studio_config.h - FL Studio MCU Mode Configuration
 * Fork directory: do not modify original files
 * 
 * Resource allocations (provisionally verified, same budget as PUSH mode):
 *   RAM: 1 KiB for Phase 1, up to 3 KiB for Phase 1+2+3
 *   Flash: 5 KiB for Phase 1, up to 15 KiB for Phase 1+2+3
 *   CPU: 5% for Phase 1, up to 10% for Phase 1+2+3
 *   MIDI bandwidth: <1 kbps for Phase 1, up to 3 kbps for Phase 1+2+3
 * 
 * FL Studio uses MCU protocol (Mackie Control Universal)
 * The SMK37 firmware already has MCU/HUI support in am_proto_mcu.c
 * This fork adds FL Studio-specific mappings on top of the existing MCU infrastructure.
 */

/* Guard */
#ifndef FL_STUDIO_CONFIG_H
#define FL_STUDIO_CONFIG_H

/* ============================================================
 * Resource Budget (from verified FM1_SMK37 audit)
 * ============================================================ */
#define FL_RAM_FREE             (69.7f)    // KiB free before FL Studio mode
#define FL_RAM_PHASE1           (1.0f)     // KiB allocated Phase 1
#define FL_RAM_PHASE2           (2.0f)     // KiB allocated Phase 1+2
#define FL_RAM_PHASE3           (3.0f)     // KiB allocated Phase 1+2+3
#define FL_RAM_REMAINING_PHASE1 (FL_RAM_FREE - FL_RAM_PHASE1)   // 68.7 KiB (98.7%)
#define FL_RAM_REMAINING_PHASE2 (FL_RAM_FREE - FL_RAM_PHASE2)   // 67.7 KiB (97.1%)
#define FL_RAM_REMAINING_PHASE3 (FL_RAM_FREE - FL_RAM_PHASE3)   // 66.7 KiB (95.7%)

#define FL_FLASH_FREE           (~50.0f)   // KiB free XIP before FL Studio mode (conservative)
#define FL_FLASH_PHASE1         (5.0f)     // KiB allocated Phase 1
#define FL_FLASH_PHASE2         (10.0f)    // KiB allocated Phase 1+2
#define FL_FLASH_PHASE3         (15.0f)    // KiB allocated Phase 1+2+3
#define FL_FLASH_REMAINING_PHASE1 (FL_FLASH_FREE - FL_FLASH_PHASE1)  // ~45 KiB (90%+)
#define FL_FLASH_REMAINING_PHASE2 (FL_FLASH_FREE - FL_FLASH_PHASE2)  // ~40 KiB (80%+)
#define FL_FLASH_REMAINING_PHASE3 (FL_FLASH_FREE - FL_FLASH_PHASE3)  // ~35 KiB (65%+)

// CPU headroom (code-traced estimates, not hardware-profiled)
#define FL_CPU_PHASE1           (5)        // % of main loop used Phase 1
#define FL_CPU_PHASE2           (8)        // % of main loop used Phase 1+2
#define FL_CPU_PHASE3           (10)       // % of main loop used Phase 1+2+3
#define FL_CPU_REMAINING_PHASE1 (100 - FL_CPU_PHASE1)  // >=95% free
#define FL_CPU_REMAINING_PHASE2 (100 - FL_CPU_PHASE2)  // >=92% free
#define FL_CPU_REMAINING_PHASE3 (100 - FL_CPU_PHASE3)  // >=90% free

// MIDI bandwidth (shared USB pipe, 25-30 kbps effective, MCU subset ~1 kbps)
#define FL_MIDI_BYTES_PER_SECOND_PHASE1  (0.5f)   // bytes/sec Phase 1
#define FL_MIDI_BYTES_PER_SECOND_PHASE2  (1.5f)   // bytes/sec Phase 1+2
#define FL_MIDI_BYTES_PER_SECOND_PHASE3  (2.5f)   // bytes/sec Phase 1+2+3
#define FL_MIDI_REMAINING_PHASE1         (25.0f - FL_MIDI_BYTES_PER_SECOND_PHASE1)  // ~24.5 kbps remaining
#define FL_MIDI_REMAINING_PHASE2         (25.0f - FL_MIDI_BYTES_PER_SECOND_PHASE2)  // ~23.5 kbps remaining
#define FL_MIDI_REMAINING_PHASE3         (25.0f - FL_MIDI_BYTES_PER_SECOND_PHASE3)  // ~22.5 kbps remaining

/* ============================================================
 * FL Studio MCU Mode States
 * ============================================================ */
#define FL_MODE_IDLE          0
#define FL_MODE_MIXER       1
#define FL_MODE_TRANSPORT   2
#define FL_MODE_BROWSER     3
#define FL_MODE_DEVICE      4

/* ============================================================
 * MCU Command Definitions (from am_proto_mcu.c reference)
 * ============================================================ */
// MCU functions (from AM_MK_FN enum, adapted for FL Studio)
#define FL_MCU_FN_BANK_L    0   // Bank left / previous track
#define FL_MCU_FN_BANK_R    1   // Bank right / next track
#define FL_MCU_FN_CH_L      2   // Channel left
#define FL_MCU_FN_CH_R      3   // Channel right
#define FL_MCU_FN_REW       4   // Rewind
#define FL_MCU_FN_FFWD      5   // Fast forward
#define FL_MCU_FN_STOP      6   // Stop
#define FL_MCU_FN_PLAY      7   // Play
#define FL_MCU_FN_REC       8   // Record
#define FL_MCU_FN_RTZ       9   // Return to zero
#define FL_MCU_FN_OPTION   10  // Option key
#define FL_MCU_FN_CYCLE   11   // Cycle
#define FL_MCU_FN_MARKER  12   // Marker
#define FL_MCU_FN_UNDO   13   // Undo
#define FL_MCU_FN_SAVE   14   // Save
#define FL_MCU_FN_CLICK  15   // Click

// FL Studio specific function indices (beyond standard MCU)
#define FL_MCU_FN_F1    24   // F1 - User defined
#define FL_MCU_FN_F2    25   // F2 - User defined
#define FL_MCU_FN_F3    26   // F3 - User defined
#define FL_MCU_FN_F4    27   // F4 - User defined
#define FL_MCU_FN_F5    28   // F5 - User defined
#define FL_MCU_FN_F6    29   // F6 - User defined
#define FL_MCU_FN_F7    30   // F7 - User defined
#define FL_MCU_FN_F8    31   // F8 - User defined

/* Color palette mapping (FL Studio colors → SMK37 pad velocity)
// FL Studio uses a different color scheme than Ableton
// Track colors, folder colors, etc.
// We map the most common FL Studio pad colors to SMK37 velocities
*/
#define FL_COLOR_PALETTE_SIZE  8

typedef struct {
    const char *name;
    uint8_t velocity;      // 0-127 MIDI velocity
    uint8_t rgb_r;         // Red component (0-255)
    uint8_t rgb_g;         // Green component (0-255)
    uint8_t rgb_b;         // Blue component (0-255)
} fl_color_t;

// Known FL Studio colors (approximated for SMK37 velocity mapping)
// Cyan, Yellow, Orange, Red, Green, Purple, Blue, White
static const fl_color_t fl_color_palette[FL_COLOR_PALETTE_SIZE] = {
    {"Cyan",      48, 0, 255, 255},   // Cyan
    {"Yellow",   100, 255, 255, 0},   // Yellow
    {"Orange",    80, 255, 165, 0},    // Orange
    {"Red",       64, 255, 0, 0},      // Red
    {"Green",     64, 0, 255, 0},      // Green
    {"Purple",    48, 128, 0, 128},    // Purple
    {"Blue",      64, 0, 0, 255},      // Blue
    {"White",     127, 255, 255, 0}    // White
};

/* ============================================================
 * Encoder/Knob Bank Configuration (3 channels, 8 encoders each = 24 total)
 * 
 * These map to the existing SMK37 encoders K1-K8
 * The firmware already scans these encoders; this config defines
 * how they map to FL Studio parameters via MCU protocol.
 * ============================================================ */
#define FL_ENCODER_CHANNEL_7   7   // MIDI channel 7: mixer parameters (FL Studio MCU default)
#define FL_ENCODER_CHANNEL_8   8   // MIDI channel 8: mixer parameters (alternate)
#define FL_ENCODER_CHANNEL_9   9   // MIDI channel 9: tracks/session navigation

#define FL_ENCODERS_PER_CHANNEL 8  // 8 encoders K1-K8 per channel

// FL Studio MCU parameter IDs (from Generic.xml mapping)
// The SMK37 has 24 encoders across 3 MIDI channels
// Channel 7: Mixer controls (volume, pan, sends, etc.)
// Channel 8: Device parameters / browser navigation
// Channel 9: Track navigation / session control

// Bank switch definitions
#define FL_PARAM_BANK_1  0  // Active bank 1: params 1-8
#define FL_PARAM_BANK_2  1  // Active bank 2: params 9-16

/* ============================================================
 * Transport Controls (MCU standard + FL Studio extensions)
 * ============================================================ */
// MCU transport CC numbers (from am_proto_mcu.c)
#define FL_CC_PLAY       66  // midi_cc_ch_9_val_66 - Play/Stop
#define FL_CC_STOP       65  // midi_cc_ch_9_val_65 - Stop
#define FL_CC_REC        67  // midi_cc_ch_9_val_67 - Record

// FL Studio transport extensions
#define FL_CC_TAP_TEMPO   21  // Tap tempo
#define FL_CC_COUNT_IN    22  // Count-in

/* ============================================================
 * Shift Modifier (KNOB BANK + encoder press)
 * ============================================================ */
#define FL_SHIFT_MODIFIER_ACTIVE  true
#define FL_SHIFT_MODIFIER_INACTIVE false

#define FL_SHIFT_BROWSER_NAV    1  // Browser: folders → devices → presets
#define FL_SHIFT_TRANSPORT      2  // Transport: tap tempo, count-in
#define FL_SHIFT_MIXER_CONTROL  3  // Mixer: mute, solo, arm, record

/* ============================================================
 * LCD Display Configuration (240×240)
 * ============================================================ */
#define FL_LCD_WIDTH   240
#define FL_LCD_HEIGHT  240

// Display areas (rows, approximate)
#define FL_LCD_HEADER_ROW        0   // "FL STUDIO MCU" + status
#define FL_LCD_PARAM_ROW_START   1   // Parameter name + value
#define FL_LCD_PARAM_ROW_END    10   // Last param row
#define FL_LCD_PAD_GRID_ROW     11   // 16-pad visualization
#define FL_LCD_FOOTER_ROW        22  // Transport, browser arrows

/* ============================================================
 * Feature Enable Flags (per-sprint control)
 * ============================================================ */
#define FL_FEATURE_PHASE1      (1 << 0)  // Mixer control + transport + LCD basic
#define FL_FEATURE_PHASE2      (1 << 1)  // Encoder bank nav + track control + LCD enh.
#define FL_FEATURE_PHASE3      (1 << 2)  // Device params + browser + presets
#define FL_FEATURE_ALL         (FL_FEATURE_PHASE1 | FL_FEATURE_PHASE2 | FL_FEATURE_PHASE3)

// Default: only Phase 1 enabled for initial implementation
#ifndef FL_FEATURES_ENABLED
#define FL_FEATURES_ENABLED  FL_FEATURE_PHASE1
#endif

/* ============================================================
 * Assertion/Logging (conditional)
 * ============================================================ */
#define FL_ENABLE_ASSERT   0  // Set to 1 for debug builds
#define FL_ENABLE_LOGGING  1  // Set to 1 for runtime diagnostics

#if FL_ENABLE_ASSERT
#define FL_ASSERT(cond)     do { if (!(cond)) { \\\n        //printf("FL STUDIO ASSERT FAILED: %s %s %d\\n", #cond, __FILE__, __LINE__); \\\n        while(1); } } while(0)
#else
#define FL_ASSERT(cond)     do { } while(0)
#endif

#if FL_ENABLE_LOGGING
#define FL_LOG(msg)           do { /* printf("FL: %s\\n", msg); */ } while(0)
#else
#define FL_LOG(msg)
#endif

#endif // FL_STUDIO_CONFIG_H