# SMK-37 Firmware ↔ Python Script Integration Spec

**Bidirectional MIDI Communication for Ableton Push Display System**

---

## Overview

The firmware's 5-page Ableton Push display system must respond to and display data from the SMK_AbletonPush Python control surface script.

```
SMK-37 Hardware
    ↓↑ MIDI CC (Channel 9)
Firmware (Display Rendering)
    ↓↑ MIDI CC (Channel 9)
SMK_AbletonPush Python Script
    ↓↑ Ableton Live API
Ableton Live (Mixer, Transport, Devices)
```

---

## Communication Protocol

### MIDI Channel
- **Input Channel:** 9 (Python script sends to firmware)
- **Output Channel:** 9 (Firmware sends LED feedback to hardware)
- **Port:** ARBI MIDI (Port 2)

### Message Types

**Type 1: Control Change (CC) - Display Updates**
```
Format: CC [Channel 9] [CC #] [Value 0-127]

Python Script → Firmware (Display Data):
├─ CC 1-4:    Track 1-4 Volume (display value: 0-127)
├─ CC 5-8:    Device Params 1-4 (display value: 0-127)
├─ CC 70-75:  Transport state (play, stop, record status)
├─ CC 100:    Current page (1-5)
├─ CC 101:    Current mode (volume, pan, sends, effects, tempo)
├─ CC 102:    Current track selected (0-127)
├─ CC 103:    Tempo value (20-200 → map to 0-127)
├─ CC 104:    Current scene (1-32 → map to 0-127)
└─ CC 105:    Current bank (1-8 → map to 0-127)

Firmware → Python Script (Feedback):
├─ CC 40-55:  Pad state (LED values: 0, 50, 100, 127)
├─ CC 1-8:    Knob position feedback
└─ CC 100-105: Status feedback
```

### Display Update Frequency
- **Real-time:** Every MIDI message received
- **Refresh rate:** 100ms minimum (prevent flicker)
- **Priority:** Always display current page data
- **Fallback:** Show last known state if no update received

---

## Page Display Specifications

### PAGE 1: CLIP LAUNCHER (Default)

**Display Data to Send:**

```
Top Section (2x4 Knob Names):
├─ Via CC display buffer or hardcoded in firmware
├─ Show: "VOL", "PAN", "SEND", "PARAM", etc.
└─ Update: Page change only (not real-time)

Middle Section (4x4 Clip Grid):
├─ Pads 1-4 (CC 40-43):   Scene 1 clip state
│  └─ LED values: Stopped=0, Queued=100, Playing=127
├─ Pads 5-8:              Control state
│  ├─ Pad 5: Scene 1 launch (Scene available=20, Active=127)
│  ├─ Pad 6: Mute state (Off=0, On=127)
│  ├─ Pad 7: Stop all state
│  └─ Pad 8: Scene Up button
├─ Pads 9-12 (CC 48-51):  Scene 2 clip state
│  └─ LED values: Stopped=0, Queued=100, Playing=127
└─ Pads 13-16:           Control state
   ├─ Pad 13: Scene 2 launch
   ├─ Pad 14: Play/Stop state
   ├─ Pad 15: Record state
   └─ Pad 16: Scene Down button

Bottom Section (Indicators):
├─ Current page: "PAGE 1" or indicator
├─ Current mode: "VOLUME" / "PAN" / "SENDS" / etc.
├─ Current track selected: "Track 3"
└─ Tempo: "120.5 BPM"
```

**MIDI Messages Needed:**
```
CC 1-4:    Track volumes (from knobs) → Display on top
CC 40-55:  Pad states → Display LED status
CC 100:    Page number (value=1) → Show page 1
CC 101:    Mode (value for volume mode) → Show "VOLUME"
CC 102:    Selected track → Show track number
CC 103:    Tempo × 2 (map 20-300 BPM to 40-127) → Show BPM
```

### PAGE 2: KNOB VALUES DETAIL

**Display Data to Send:**

```
Top Section (2x4 Knob Values):
├─ Knob 1: "VOL" with value "120" (dB converted to 0-127)
├─ Knob 2: "PAN" with value "050" (center = 64)
├─ Knob 3: "SEND A" with value "095"
├─ Knob 4: "SEND B" with value "080"
├─ Knob 5: "SCENE" with value "02" (scene number)
├─ Knob 6: "BANK" with value "01" (bank 1-8)
├─ Knob 7: "SELECT" with value "03" (track 1-128)
└─ Knob 8: "TEMPO" with value "120.5"

Bottom Section (2x8 Pad Grid):
├─ Row 1: Pads 1-8 with labels and state
│  ├─ P1-4: "Clip" with on/off state
│  └─ P5-8: "Scene1", "Mute", "StopAll", "SceneUp"
└─ Row 2: Pads 9-16 with labels and state
   ├─ P9-12: "Clip" with on/off state
   └─ P13-16: "Scene2", "Play", "Rec", "SceneDown"
```

**MIDI Messages Needed:**
```
CC 1-8:    All knob values (0-127)
CC 40-55:  All pad states (0, 50, 100, 127)
CC 100:    Page number (value=2) → Show page 2
CC 102-105: Track, bank, scene, tempo for display
```

### PAGE 3: TRACK MIXER

**Display Data to Send:**

```
Top Section (4 Track Volumes):
├─ Track 1: "Track 1" | "VOL" | "-5.2 dB" | Meter [████░░]
├─ Track 2: "Track 2" | "VOL" | "0.0 dB"  | Meter [██████]
├─ Track 3: "Track 3" | "VOL" | "+3.1 dB" | Meter [████░░]
└─ Track 4: "Track 4" | "VOL" | "-∞ dB"   | Meter [░░░░░░]

Bottom Section (4 Track Pan):
├─ Track 1: "PAN" | "L 25" (Pan position)
├─ Track 2: "PAN" | "C"    (Center)
├─ Track 3: "PAN" | "R 50" (Pan position)
└─ Track 4: "PAN" | "C"
```

**MIDI Messages Needed:**
```
CC 1-4:    Volume values → Display with dB conversion
CC 5-8:    Pan values → Display with L/C/R
CC 102:    Current track selected → Highlight
CC 100:    Page number (value=3) → Show page 3
```

### PAGE 4: DEVICE QUICK CONTROLS

**Display Data to Send:**

```
Top Section (Device Name):
├─ "Device: Wavetable" or "Device: EQ8"
├─ Track number: "Track 2"
└─ Device active indicator: "●" (on/off)

Middle Section (2x4 Parameters):
├─ Param 1: "Osc 1 Tune" | "55" | Knob position [████░░]
├─ Param 2: "Osc 2 Pitch" | "12" | Knob position [██████]
├─ Param 3: "Filter Freq" | "95" | Knob position [████░░]
├─ Param 4: "Resonance" | "30" | Knob position [███░░░]
├─ Param 5: "LFO Rate" | "80" | Knob position [█████░]
├─ Param 6: "Env Attack" | "10" | Knob position [██░░░░]
├─ Param 7: "Reverb" | "50" | Knob position [████░░]
└─ Param 8: "Delay" | "25" | Knob position [███░░░]
```

**MIDI Messages Needed:**
```
CC 1-8:    Device parameters 1-8 (0-127)
CC 100:    Page number (value=4) → Show page 4
CC 102:    Current device type (encoded) → Show device name
CC 101:    Current track → Show track number
```

### PAGE 5: TRACK SELECTED + TEMPO

**Display Data to Send:**

```
Top-Left Section (Track Info):
├─ "Track: Synth Bass" (track name)
├─ "Volume: -5.2 dB" (from CC 1)
├─ "Pan: L 25" (from CC 5)
├─ "Status: Armed ● Recording" or "Playing"
└─ "Mute: Off | Solo: Off"

Top-Right Section (Tempo):
├─ "TEMPO" header
├─ "120.5 BPM" (from CC 103)
├─ "Fine: Knob 1" (fine tempo adjustment)
├─ "Coarse: Knob 2" (coarse tempo adjustment)
└─ "Sync: On ●"

Bottom Section (Navigation):
├─ "Track Select: 03"
├─ "Scene: 01"
├─ "Bank: 01"
└─ "Knobs 1-4: Fine Controls"
```

**MIDI Messages Needed:**
```
CC 1-2:    Tempo fine/coarse → Display BPM
CC 102:    Current track → Display track number
CC 103:    Tempo value (20-200) → Display BPM
CC 104:    Current scene → Display scene
CC 105:    Current bank → Display bank
CC 100:    Page number (value=5) → Show page 5
```

---

## Real-Time Update Flow

### Scenario: User Rotates Knob 1 (Volume)

```
TIME    ACTION
T0:     User rotates Knob 1 on SMK hardware
T1:     Firmware reads knob ADC value → CC 1 sent
T2:     Python script receives CC 1
T3:     Python script updates mixer volume in Ableton
T4:     Ableton fires track.mixer_device.volume listener
T5:     Python script sends CC 1 back to firmware (display update)
T6:     Firmware receives CC 1 → Updates PAGE display
T7:     Display updates (< 50ms total latency)

USER SEES: Knob 1 position changes immediately
           Display value updates in real-time (PAGE 2 or 3)
```

### Scenario: Clip Launches in Ableton (External)

```
TIME    ACTION
T0:     User plays clip in Ableton (not via SMK)
T1:     Clip.started() event fires
T2:     Python SessionComponent detects state change
T3:     Python sends updated LED feedback to SMK (CC 40-43)
T4:     Firmware receives LED value
T5:     Firmware updates PAGE 1 display (Clip LED)
T6:     SMK LED illuminates green

USER SEES: Pad LED lights up immediately
           PAGE 1 clip indicator updates
```

---

## MIDI CC Reference for Firmware

### Input from Python Script (Display Data)

```
CC 1-4:    Track 1-4 Volume/Pan/Send values (0-127)
CC 5-8:    Device Parameters 1-4 or Send B (0-127)
CC 40-55:  Pad state feedback (LED brightness: 0,50,100,127)
CC 70-75:  Transport state (play=127, stop=0, etc.)
CC 100:    Current page (1-5 → map to 20,40,60,80,100)
CC 101:    Current mode (volume, pan, sends, effects, tempo)
CC 102:    Current track selected (1-128 → 0-127)
CC 103:    Tempo value (20-300 BPM → map to 0-127)
CC 104:    Current scene (1-32 → map to 0-127)
CC 105:    Current bank (1-8 → map to 0-127)
```

### Output from Firmware (LED Feedback)

```
CC 40-55:  Pad LED brightness (0=off, 50=dim, 100=medium, 127=bright)
CC 1-8:    Knob position feedback (for display)
CC 100-105: Status feedback (echo back current page/mode/track/etc.)
```

---

## Implementation in Python Script

**Location:** `SMK_AbletonPush/smk_ableton_push_full.py`

**Functions to Add:**

```python
def send_display_update(self):
    """Send current state to firmware for display update"""
    # Send CC values for current page
    # Update every 100ms or on change
    pass

def update_page_display(self, page_number):
    """Update firmware display for new page"""
    # Send page-specific CC values
    # PAGE 1: Clip states (CC 40-55)
    # PAGE 2: Knob values (CC 1-8) + pad states
    # PAGE 3: Volume + Pan (CC 1-4, 5-8)
    # PAGE 4: Device params (CC 1-8)
    # PAGE 5: Track info + Tempo (CC 102-103)
    pass

def send_tempo_display(self, tempo_bpm):
    """Send tempo value to firmware display"""
    # CC 103: map 20-300 BPM to 0-127
    tempo_cc = int((tempo_bpm - 20) * 127 / 280)
    self.send_cc(103, tempo_cc)
    pass

def send_pad_feedback(self, pad_cc, led_value):
    """Send LED feedback for pad"""
    # CC 40-55: LED brightness (0,50,100,127)
    self.send_cc(pad_cc, led_value)
    pass
```

---

## Implementation in Firmware

**New Functions Needed:**

```c
// Display update handler
void update_display_from_midi(uint8_t cc, uint8_t value) {
    switch (cc) {
        case 1-4:    store_knob_value(cc, value);    break;
        case 100:    current_page = value;            break;
        case 101:    current_mode = value;            break;
        case 102-105: store_state(cc, value);         break;
    }
    schedule_display_update();
}

// Page-specific rendering
void render_page_1(void) {
    // Render clip launcher page
    display_clip_grid(knob_values[1-4], pad_states[40-55]);
    display_indicators(current_page, current_mode, selected_track, tempo);
}

void render_page_2(void) {
    // Render knob values detail
    display_knob_values(knob_names, knob_values);
    display_pad_grid(pad_names, pad_states);
}

void render_page_3(void) {
    // Render track mixer
    display_volumes(knob_values[1-4], track_meters);
    display_pans(knob_values[5-8], pan_positions);
}

void render_page_4(void) {
    // Render device controls
    display_device_name(current_device);
    display_parameters(knob_values[1-8], param_names);
}

void render_page_5(void) {
    // Render track + tempo
    display_track_info(selected_track);
    display_tempo(tempo_value);
}

// MIDI input handler
void handle_midi_cc(uint8_t channel, uint8_t cc, uint8_t value) {
    if (channel == 9) {  // Channel 9
        update_display_from_midi(cc, value);
    }
}
```

---

## Testing Protocol

### Unit Tests

```
1. Page Navigation
   ├─ Send CC 100 = 20 → Verify PAGE 1 displays
   ├─ Send CC 100 = 40 → Verify PAGE 2 displays
   └─ Send CC 100 = 60-100 → Verify PAGE 3-5 display

2. Knob Value Display
   ├─ Send CC 1 = 0 → Verify "VOL -∞"
   ├─ Send CC 1 = 64 → Verify "VOL 0.0"
   └─ Send CC 1 = 127 → Verify "VOL +6"

3. Real-Time Updates
   ├─ Send CC 1-4 stream → Verify smooth display updates
   ├─ No display lag (< 50ms)
   └─ No flickering

4. LED Feedback
   ├─ Send CC 40-55 with values 0,50,100,127
   ├─ Verify LED brightness correct per page
   └─ Verify real-time updates as clips change
```

---

## Performance Requirements

| Metric | Target | Method |
|--------|--------|--------|
| Display Update Latency | < 50ms | MIDI interrupt processing |
| Page Switch Time | < 100ms | Firmware rendering |
| LED Feedback | Real-time | Direct CC mapping |
| Flicker | None | Refresh rate ≥ 20Hz |
| Memory | < 2KB | Display buffer only |
| CPU | < 5% | Event-driven updates |

---

## Troubleshooting

### Display Not Updating

**Check:**
1. MIDI CC values being sent (use MIDI monitor)
2. Firmware receiving CC messages (add debug logging)
3. Page number correct (CC 100 = current page)
4. Display refresh enabled

### LED Feedback Not Working

**Check:**
1. Pad state CC values (40-55) being sent
2. LED value range 0, 50, 100, 127
3. MIDI channel 9 correct
4. Feedback loop in Python script working

---

**Version:** 1.0  
**Updated:** 2026-12-15  
**Status:** Ready for Firmware Implementation
