# Ableton Push Display Pages - Firmware Implementation Plan

**Status:** Implementation starting  
**Target:** 5 interactive display pages for Ableton Push mode  
**Integration:** Python script → MIDI CC → Firmware display pages

---

## Architecture Overview

### File Structure
```
firmware/arbi_midi/
├── am_ableton.c          (MODIFY) - Extend for display data handling
├── am_abl_display.c      (CREATE) - Display page rendering functions
├── am_ui.c               (MODIFY) - Add display page routing for Ableton Push
├── am_personality.c      (MODIFY) - Add CC display handlers
└── am_screen.c           (MODIFY) - Ensure display updates trigger correctly
```

### MIDI CC Protocol (Channel 9 / 10)

**Input (Python → Firmware):**
```
CC 1-4:     Knob values (tracks 1-4 volume, 0-127)
CC 5-8:     Knob values (tracks 1-4 pan, 0-127, center=64)
CC 40-43:   Scene 1 clip LED (pad 1-4)
CC 44-47:   Scene 1 control LED (pad 5-8)
CC 48-51:   Scene 2 clip LED (pad 9-12)
CC 52-55:   Scene 2 control LED (pad 13-16)
CC 70-75:   Transport state (play, stop, record, etc.)
CC 100:     Current page (20=P1, 40=P2, 60=P3, 80=P4, 100=P5)
CC 101:     Current mode (volume, pan, sends, effects, tempo)
CC 102:     Selected track (0-127, map to 1-128)
CC 103:     Tempo (0-127, map to 20-300 BPM)
CC 104:     Current scene (0-127, map to 1-32)
CC 105:     Current bank (0-127, map to 1-8)
```

---

## Implementation Steps

### Step 1: Create Display Data Structure (am_abl_display.c)

Create new file to hold:
- Display page states
- Conversion functions (CC → dB, Pan, BPM)
- Page rendering functions

```c
// Display state struct
typedef struct {
    uint8_t page;                   // Current page (1-5)
    uint8_t mode;                   // Current mode
    uint8_t selected_track;         // Selected track (1-128)
    uint8_t tempo_cc;               // Tempo CC value (0-127)
    uint8_t knob_values[8];         // CC 1-8 values
    uint8_t pad_led[16];            // CC 40-55 LED states
    uint8_t transport;              // CC 70-75 transport state
    uint8_t scene;                  // CC 104 scene
    uint8_t bank;                   // CC 105 bank
    uint32_t update_time;           // Last update timestamp
} am_abl_display_t;
```

### Step 2: Conversion Functions

```c
// CC → dB conversion: CC 0-127 → -∞ to +6 dB
int16_t cc_to_db(uint8_t cc) {
    if (cc == 0) return -999;  // -∞
    return ((int16_t)cc - 64) * 12 / 64;
}

// CC → Pan conversion: CC 0-127 → L100 to R100
int16_t cc_to_pan(uint8_t cc) {
    if (cc < 64) return -((64 - cc) * 100 / 64);  // L
    if (cc > 64) return ((cc - 64) * 100 / 63);   // R
    return 0;  // Center
}

// CC → BPM conversion: CC 0-127 → 20-300 BPM
uint16_t cc_to_bpm(uint8_t cc) {
    return 20 + (uint16_t)cc * 280 / 127;
}

// LED brightness: map CC value to brightness level
uint8_t led_brightness(uint8_t cc) {
    if (cc == 0) return 0;      // Off
    if (cc < 64) return 50;     // Dim
    if (cc < 100) return 100;   // Medium
    return 127;                 // Bright
}
```

### Step 3: Extend MIDI CC Handling (am_ableton.c)

Modify `am_abl_rx()` to handle new CC messages:

```c
static void am_abl_rx_display(const uint8_t *p) {
    uint8_t ch = p[0] & 15u, cc = p[1] & 127u, v = p[2] & 127u;
    
    if (ch != 8) return;  // Channel 9 (0-based: ch=8)
    
    // Handle CC ranges
    if (cc >= 1 && cc <= 8) {
        abl_disp.knob_values[cc - 1] = v;  // CC 1-8
        am.dirty |= AM_D_CARDS;
    }
    else if (cc >= 40 && cc <= 55) {
        abl_disp.pad_led[cc - 40] = v;     // CC 40-55
        am.dirty |= AM_D_PADS;
    }
    else if (cc >= 70 && cc <= 75) {
        abl_disp.transport = v;             // CC 70-75
        am.dirty |= AM_D_HEAD;
    }
    else if (cc == 100) {
        abl_disp.page = v;                  // CC 100
        am.dirty |= AM_D_ALL;
    }
    else if (cc == 101) {
        abl_disp.mode = v;                  // CC 101
        am.dirty |= AM_D_HEAD;
    }
    else if (cc == 102) {
        abl_disp.selected_track = v;        // CC 102
        am.dirty |= AM_D_HEAD;
    }
    else if (cc == 103) {
        abl_disp.tempo_cc = v;              // CC 103
        am.dirty |= AM_D_CARDS;
    }
    else if (cc == 104) {
        abl_disp.scene = v;                 // CC 104
        am.dirty |= AM_D_HEAD;
    }
    else if (cc == 105) {
        abl_disp.bank = v;                  // CC 105
        am.dirty |= AM_D_HEAD;
    }
}
```

### Step 4: Page Rendering Functions

Each page needs:
- Header with metadata (page name, track, tempo)
- Body with specific layout
- Footer with info

**PAGE 1: Clip Launcher** (default)
- 2×4 Knob names (VOL, PAN, SEND, DEVICE, SCENE, BANK, SELECT, TEMPO)
- 4×4 Clip grid with LED states
- Indicators (page, mode, track, tempo)

**PAGE 2: Knob Values**
- 2×4 Knob values grid
- 2×8 Pad labels

**PAGE 3: Track Mixer**
- 4 Track volumes with dB conversion
- 4 Track pan with L/R conversion

**PAGE 4: Device Quick Controls**
- Device name
- 2×4 Parameter grid

**PAGE 5: Track + Tempo**
- Track information
- Tempo adjustment controls

### Step 5: Display Update Pipeline

```
Python Script
    ↓
MIDI CC (Channel 9)
    ↓
am_abl_rx_display()     [Parse CC messages]
    ↓
abl_disp structure      [Update display state]
    ↓
am.dirty |= AM_D_*      [Mark display dirty]
    ↓
Main loop
    ↓
am_ui_draw()            [Check if Ableton Push active]
    ↓
am_abl_display_render() [Render appropriate page]
    ↓
Display updated
```

### Step 6: Performance Requirements

- **Latency:** < 50ms from CC receive to display update
- **Update Rate:** 20Hz minimum (50ms between frames)
- **Memory:** < 2KB for display state
- **CPU:** < 5% per frame

### Step 7: Testing Protocol

1. **Unit Tests**
   - Verify CC → value conversions
   - Test page navigation
   - Check LED feedback mappings

2. **Integration Tests**
   - Send CC stream from Python script
   - Verify display updates in real-time
   - Check latency with oscilloscope

3. **Real-world Testing**
   - Launch clips in Ableton
   - Change tracks, tempo, devices
   - Verify display responds correctly
   - Test with actual Ableton Live

---

## Implementation Sequence

1. ✅ Create am_abl_display.c with data structures
2. ⬜ Implement conversion functions
3. ⬜ Extend am_ableton.c with CC handlers
4. ⬜ Implement PAGE 1 rendering (Clip Launcher)
5. ⬜ Implement PAGE 2 rendering (Knob Values)
6. ⬜ Implement PAGE 3 rendering (Track Mixer)
7. ⬜ Implement PAGE 4 rendering (Device Controls)
8. ⬜ Implement PAGE 5 rendering (Track + Tempo)
9. ⬜ Integrate with am_ui.c display routing
10. ⬜ Test all pages and latency
11. ⬜ Compile and verify firmware builds
12. ⬜ Test on physical SMK-37

---

## Success Criteria

- ✅ All 5 pages render without errors
- ✅ Display updates < 50ms latency
- ✅ Page navigation works (OCTAVE+/-)
- ✅ LED feedback syncs with Ableton
- ✅ No display flicker or lag
- ✅ All CC messages correctly mapped
- ✅ Real-time performance targets met
- ✅ Full integration test passes

---

## Notes

- Display system uses `am.dirty` flags to track what needs updating
- Each flag corresponds to a part: `AM_D_HEAD`, `AM_D_CARDS`, `AM_D_PADS`, `AM_D_ALL`
- Use existing knob/card rendering infrastructure where possible
- Page changes via OCTAVE+/- buttons (existing mechanism)
- LED colors use RGB565 (see am_ui.c for color mappings)
