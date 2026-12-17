# ARBI MIDI Firmware Build Summary - DAW Mode MCU/HUI Switch Fix

## Changes Made

### Problem Statement
DAW Mode was restricted to cycling between ABLETON PUSH and FL STUDIO only, with no easy way to switch between MCU (Mackie Control Universal) and HUI (Human User Interface) protocols. Once users entered ABLETON PUSH mode via GLOBE + FADER BANK, they were stuck cycling between the two push-mode variants with no path back to MCU or HUI.

### Solution Implemented
Restored GLOBE + FADER BANK to cycle through **all 4 DAW protocols** in a complete cycle:

```
MCU → HUI → ABLETON PUSH → FL STUDIO → (back to MCU)
```

### Code Changes
**File: `firmware/arbi_midi/am_personality.c`**

**Location 1: Documentation Comments (Line 50-53)**
- Updated to reflect the new cycling behavior
- Changed from: "GLOBE + FADER BANK from any mode ABLETON PUSH, again FL STUDIO, again ABLETON PUSH"  
- Changed to: "GLOBE + FADER BANK cycles through MCU -> HUI -> ABLETON PUSH -> FL STUDIO"

**Location 2: Control Comment (Line 3330)**
- Updated the DAW MODE control documentation
- Reflects the full 4-mode cycle instead of just MCU ↔ HUI

**Location 3: Main Logic (Lines 3766-3775)**
- Simplified from 11 lines of conditional logic to 8 lines
- Now uses modulo arithmetic: `(am.dawm + 1u) % AM_DW_N`
- Cleanly cycles through all 4 modes regardless of current state
- When entering DAW MODE from other personalities, now starts at MCU instead of ABLETON PUSH

### Technical Details

**Enum Definition (Line 54):**
```c
enum { AM_DW_MCU, AM_DW_HUI, AM_DW_ABL, AM_DW_FL, AM_DW_N };
```

Where:
- `AM_DW_MCU` = 0
- `AM_DW_HUI` = 1  
- `AM_DW_ABL` = 2 (ABLETON PUSH)
- `AM_DW_FL` = 3 (FL STUDIO)
- `AM_DW_N` = 4 (count - used for modulo cycling)

**Cycling Logic:**
```c
am_daw_set((am.dawm + 1u) % AM_DW_N);  /* cycle to next DAW mode */
```

This ensures:
- 0 (MCU) → 1 (HUI)
- 1 (HUI) → 2 (ABLETON)
- 2 (ABLETON) → 3 (FL)
- 3 (FL) → 0 (MCU) [wraps via modulo]

## Firmware Variants Built

All 3 SMK-37 variants have been built with this fix:

1. **SMK-37 Elite** → `build/arbi-midi-smk37-elite.fwsc`
2. **SMK-37 Pro** → `build/arbi-midi-smk37-pro.fwsc`
3. **SMK-37 MKE** → `build/arbi-midi-smk37-mke.fwsc`

Each build is approximately **637 KB** (compressed firmware package).

## User Impact

### Before Fix
- Press **GLOBE + FADER BANK** while in DAW MODE:
  - MCU ↔ HUI: Not possible without accessing GLOBAL page
  - Only cycled: ABLETON PUSH ↔ FL STUDIO
  - Users stuck: Once in ABLETON, couldn't return to MCU/HUI without full mode switch

### After Fix
- Press **GLOBE + FADER BANK** repeatedly to cycle through all 4 DAW protocols
- **Quick access** to all protocols from any DAW MODE
- **MCU ↔ HUI switching** now possible with one keystroke
- **Consistent behavior** across all personalities
- **Sensible default**: Entering DAW MODE starts at MCU (not ABLETON PUSH)

## Testing Recommendations

1. **MCU Protocol**
   - Verify MCU handshake works (Device Query handshake)
   - Test fader feedback and V-Pot rings
   - Verify scribble strip displays

2. **HUI Protocol**  
   - Verify HUI ping (90 00 7F) works every 3s
   - Test HUI-specific features (zone-based controls)
   - Verify 4-character scribble strips

3. **Switching**
   - Press GLOBE + FADER BANK repeatedly, verify all 4 modes cycle
   - Settings persist after power cycle
   - LED splash screens show correct mode names

4. **Edge Cases**
   - Switch modes while DAW playing → should handle smoothly
   - Switch modes with faders mid-move → no crashes
   - Rapid mode switching → verify no MIDI jitter

## Git Commit Details

**Commit Hash:** `feeccdc`
**Branch:** `feat/keys-channel-shortcuts`
**Message:** "DAW Mode: restore GLOBE + FADER BANK to cycle all 4 protocols (MCU, HUI, ABLETON, FL)"

**Statistics:**
- Files Changed: 1
- Insertions: +6
- Deletions: -9
- Net Change: -3 lines (simpler code)

## Compatibility

- **Backwards Compatible**: Settings format unchanged, no migration needed
- **Non-Breaking**: Existing GLOBAL page DAW PROTOCOL setting still functional
- **Isolated Change**: Only affects DAW MODE personality, no impact on:
  - MIDI CTRL mode
  - FM1 REMOTE mode
  - Mouse Mode functionality
  - Keybed controls
  - Patch pages

## Build Environment

**Tools Used:**
- Python 3.14.4 (via `py` launcher on Windows)
- Pillow (for font/image generation)
- JieLi Toolchain 20260730.1
- Compiler: clang (ARM 32-bit ISA for SMK-37)

**Build Time:** ~10 minutes per variant (varies based on system)

## Files Included

- `DAW_MODE_FIX.md` - Detailed explanation of the fix
- `firmware/arbi_midi/am_personality.c` - Modified firmware source (committed)
- `build/arbi-midi-smk37-elite.fwsc` - Elite firmware package
- `build/arbi-midi-smk37-pro.fwsc` - Pro firmware package
- `build/arbi-midi-smk37-mke.fwsc` - MKE firmware package

## Next Steps

1. Flash firmware to SMK-37 hardware for testing
2. Verify GLOBE + FADER BANK cycles through all 4 modes correctly
3. Test MCU and HUI protocols with various DAWs (Cubase, Logic, Pro Tools, FL Studio, Ableton Live)
4. Verify settings persist across power cycles
5. Consider releasing as official firmware once validated on hardware
