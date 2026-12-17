# DAW Mode Protocol Selection Fix

## Issue
DAW Mode was locked in a limited cycle between ABLETON PUSH and FL STUDIO only, with no easy way to switch between MCU and HUI protocols.

## Root Cause
The GLOBE + FADER BANK behavior only cycled between ABLETON PUSH ↔ FL STUDIO, leaving MCU and HUI inaccessible once you entered ABLETON PUSH mode.

## Solution
Restored GLOBE + FADER BANK to cycle through **all 4 DAW modes** in sequence:
```
MCU → HUI → ABLETON PUSH → FL STUDIO → (back to MCU)
```

## Changes Made

### File: `firmware/arbi_midi/am_personality.c`

#### 1. Main Fix (lines 3766-3775)
Simplified the DAW mode switching logic to use modulo arithmetic:

**Before:**
```c
if (am.pers == AM_P_MCU && (am.dawm == AM_DW_ABL || am.dawm == AM_DW_FL)) {
    am_daw_set(am.dawm == AM_DW_ABL ? AM_DW_FL : AM_DW_ABL);
} else if (am.pers == AM_P_MCU) {
    am_daw_set(AM_DW_ABL);
} else {
    am.dawm = AM_DW_ABL;
    am_pers_set(AM_P_MCU);
}
```

**After:**
```c
if (am.pers == AM_P_MCU) {
    am_daw_set((am.dawm + 1u) % AM_DW_N);  /* cycle to next DAW mode */
} else {
    am.dawm = AM_DW_MCU;                   /* from other personalities, start at MCU */
    am_pers_set(AM_P_MCU);
}
```

#### 2. Documentation Updates
- **Line 50-53**: Updated comment explaining DAW modes
- **Line 3330**: Corrected the DAW Mode behavior comment
- **Line 3767**: Updated inline comment for the fix

## Usage

### Quick DAW Mode Switching
When in DAW MODE, repeatedly press **GLOBE + FADER BANK** to cycle:
1. MCU (Mackie Control Universal)
2. HUI (Human User Interface)
3. ABLETON PUSH
4. FL STUDIO
5. (loops back to MCU)

### From Other Modes
Pressing **GLOBE + FADER BANK** enters DAW MODE starting at **MCU**, allowing you to cycle to your preferred protocol.

## Testing
- The fix uses existing infrastructure (`am_daw_set()` and `AM_DW_N` enum)
- No new dependencies or complex logic added
- Simple modulo arithmetic ensures predictable cycling through all 4 modes

## Firmware Variants
Built for all 3 SMK-37 variants:
- SMK-37 Elite
- SMK-37 Pro  
- SMK-37 MKE

## Compatibility
- Fully backwards compatible - settings records unchanged
- Existing GLOBAL page DAW PROTOCOL setting still works
- No impact on other modes (MIDI CTRL, FM1 REMOTE)
