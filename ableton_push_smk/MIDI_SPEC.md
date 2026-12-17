# MIDI Specification - Ableton Push SMK-37

Detailed MIDI implementation details for the Ableton Push custom script.

## MIDI Configuration

- **Protocol:** MIDI CC (Control Change)
- **Input Channel:** 9 (1-indexed)
- **Output Channel:** 9 (1-indexed)  
- **Velocity Response:** Yes - velocity determines LED brightness
- **Polling:** Real-time, event-based

## Control Mapping

### Scene 1 Clips (CC 40-43)

```
CC 40: Pad 1 - Scene 1, Track 1 clip trigger
CC 41: Pad 2 - Scene 1, Track 2 clip trigger
CC 42: Pad 3 - Scene 1, Track 3 clip trigger
CC 43: Pad 4 - Scene 1, Track 4 clip trigger
```

**Behavior:**
- **Press (velocity > 0):** Trigger clip launch
- **Release (velocity = 0):** No action
- **LED Feedback:** Reflects clip state (stopped/playing/recording)

### Scene 2 Clips (CC 48-51)

```
CC 48: Pad 9 - Scene 2, Track 1 clip trigger
CC 49: Pad 10 - Scene 2, Track 2 clip trigger
CC 50: Pad 11 - Scene 2, Track 3 clip trigger
CC 51: Pad 12 - Scene 2, Track 4 clip trigger
```

**Behavior:** Same as Scene 1 clips

### Scene Launch (CC 44, 52)

```
CC 44: Pad 5 - Scene 1 launch button
CC 52: Pad 13 - Scene 2 launch button
```

**Behavior:**
- **Press (velocity > 0):** Launch entire scene
- **LED States:**
  - Off: Scene not available
  - Dim (20): Scene available
  - Bright (127): Scene triggered/playing
  - Flash: Scene transitioning

### Scene Navigation (CC 47, 55)

```
CC 47: Pad 8 - Scroll scene up
CC 55: Pad 16 - Scroll scene down
```

**Behavior:**
- **Press:** Move session view up/down by 1 scene
- **Multiple Sessions:** Automatically handle > 2 scenes

### Transport Controls

```
CC 46: Pad 7 - Stop all clips / Master stop
CC 45: Pad 6 - Arm track for recording
CC 53: Pad 14 - Play/Pause toggle
CC 54: Pad 15 - Record toggle
```

### Transport Buttons

```
CC 70: PATCH - Return to song start (time = 0)
CC 71: PARA - Rewind (move -5 seconds)
CC 72: FX - Forward (move +5 seconds)
CC 73: SEQ - Stop playback
CC 74: SEQ PLAY - Play/Pause
CC 75: SEQ REC - Toggle record
```

### Track Navigation

```
CC 65: Knob 7 Left - Select previous track
CC 66: Knob 7 Right - Select next track
CC 67: Oct- - Track box scroll left
CC 68: Oct+ - Track box scroll right
CC 69: Knob 8 - Track volume/navigation
```

## LED Feedback Values

### Clip State Feedback

```python
{
    "ClipStopped": 0,              # LED off (no clip)
    "ClipStarted": 127,            # Bright (playing)
    "ClipRecording": 127,          # Bright (recording - display red)
    "ClipTriggeredPlay": 100,      # Medium bright (queued to play)
    "ClipTriggeredRecord": 100,    # Medium bright (queued to record)
    "RecordButton": 127,           # On when track armed
}
```

### Scene Feedback

```python
{
    "Scene": 20,                   # Scene available (dim)
    "NoScene": 0,                  # Empty scene slot (off)
    "SceneTriggered": 127,         # Scene playing (bright)
}
```

### Stop Controls

```python
{
    "StopClip": 50,                # Stop button available
    "StopClipTriggered": 127,      # Stop queued
    "StopAllOn": 127,              # All clips playing
    "StopAllOff": 0,               # All clips stopped
}
```

## MIDI Message Examples

### Triggering a Clip

**Input (from SMK):**
```
Control Change
Channel: 9
Controller: 40
Value: 100 (velocity)
```

**Output (to SMK LED):**
```
Control Change
Channel: 9
Controller: 40
Value: 127 (LED bright = playing)
```

### Launching a Scene

**Input:**
```
Control Change
Channel: 9
Controller: 44 (Scene 1)
Value: 95
```

**Script Action:**
1. Launch all clips in Scene 1
2. Update all 4 clip LEDs to "SceneTriggered" value
3. Update Scene launch button to "SceneTriggered" value

### Stop All Clips

**Input:**
```
Control Change
Channel: 9
Controller: 46 (Stop All)
Value: 85
```

**Script Action:**
1. Stop all running clips
2. Set all clip LEDs to "ClipStopped" value
3. Set all scene LEDs to "Scene" value

## Multi-Session Behavior

### Scenario: 8 Clips Across 4 Tracks

The script divides the groove box:

```
Pad Layout (always 2x4):
─────────────────────
Scene 1: [Clip1] [Clip2] [Clip3] [Clip4]
Scene 2: [Clip5] [Clip6] [Clip7] [Clip8]
─────────────────────

Track Navigation:
Knob7Left  → Scroll to clips 1-4 (tracks 1-4)
Knob7Right → Scroll to clips 5-8 (tracks 5-8)
```

### Scenario: 8 Scenes Across 2 Tracks

The script shows 2 scenes at a time:

```
Display (Scenes 1-2):
─────────────────────
Scene 1: [Track1] [Track2]
Scene 2: [Track1] [Track2]
─────────────────────

Scene Navigation:
Pad8   → Show Scenes 3-4
Pad16  → Show Scenes 5-6
```

## Velocity Sensitivity

The SMK firmware sends velocity on button press:

```
Pad Press (full velocity):  velocity = 100-127
Pad Press (medium):         velocity = 50-99
Pad Soft Press:             velocity = 1-49
Pad Release:                velocity = 0
```

The script maps velocity to LED brightness:

```python
if velocity > 0:
    led_value = feedback_values["ClipStarted"]  # 127 (bright)
else:
    led_value = feedback_values["ClipStopped"]  # 0 (off)
```

## Synchronization

### LED Update Timing

1. **Input Received** → SMK sends MIDI message (Channel 9, CC X, Velocity Y)
2. **Script Processes** → Checks Ableton clip state
3. **LED Sent** → Script sends MIDI back to SMK (Channel 9, CC X, Value feedback)
4. **Display Updated** → SMK LED illuminates

**Latency:** < 10ms typical

### State Coherence

The script maintains consistency:

```python
# When clip state changes in Ableton
clip.started()    # Clip starts playing
                  → Send LED_ClipStarted (127) to corresponding pad
                  
clip.stopped()    # Clip stops
                  → Send LED_ClipStopped (0) to corresponding pad
                  
clip.recording()  # Clip recording
                  → Send LED_ClipRecording (127) to corresponding pad
```

## Edge Cases

### Empty Clip Slots

```
Scenario: Scene 1, Track 1 has no clip

Behavior:
- Pad 1 LED = "ClipStopped" (0 = off)
- Pad 1 still responds to press
- Pressing creates new clip in that slot
```

### Session Scrolling

```
Scenario: 16 tracks total, displaying tracks 1-4

Behavior:
- Knob7Left press:   No action (already at beginning)
- Knob7Right press:  Scroll to show tracks 5-8
- Knob7Right again:  Scroll to show tracks 9-12
- Knob7Right again:  Scroll to show tracks 13-16
```

### Record Arm

```
Scenario: Multiple tracks armed

Behavior:
- Pad 6 (Arm Track) toggles armed state
- Each press toggles the selected track
- LED reflects current track arm status
- Recording still depends on record button (Pad 15)
```

## Performance Considerations

### MIDI Throttling

The script does **not** throttle MIDI messages:
- Every clip state change → LED update
- Every scene change → LED update
- Real-time, no buffering

### CPU Usage Impact

- **Minimal:** 1-2 scenes × 4 tracks = minimal CPU
- **Low:** 2-4 scenes × 8 tracks = < 2% CPU
- **Medium:** 4-8 scenes × 16 tracks = 2-5% CPU

### MIDI Queue

Ableton's MIDI queue handles up to 128 messages/buffer:
- **Typical use:** 8-16 messages/buffer
- **Peak load:** 32-64 messages/buffer
- **Safety margin:** Always < 128

## Firmware Compatibility

This script requires SMK firmware with MIDI CC output:

```
Firmware Version: v1.0+
Feature: MIDI CC on Channel 9
Pads: Send CC 40-55 (configurable)
Buttons: Send CC 70-75 (configurable)
Knobs: Send CC 65-69 (optional)
```

**Check Version:**
```
SMK Display: Hold GLOBE + rotate KNOB BANK
Look for: "ABLETON PUSH" mode indicator
```

## Customization Examples

### Change Clip LED Brightness

```python
# In __init__.py, _setup_feedback_values()

self.feedback_values = {
    "ClipStarted": 100,        # Slightly dimmer when playing
    "ClipStopped": 0,          # Off when stopped
    "ClipRecording": 127,      # Full bright when recording
}
```

### Remap Pads to Different CC

```python
# In __init__.py, _init_midi_inputs()

self.pads[f"scene1_clip_{i}"] = ConfigurableButtonElement(
    True, MIDI_CC_TYPE, 9, 110 + i   # Change from 40 to 110
)
```

### Add Additional Scenes

```python
# In __init__.py, _build_session_control()

num_scenes = 4   # Instead of 2
num_tracks = 4

# Map additional pads to clips
scene3_clips = [self.pads[...], ...]
scene4_clips = [self.pads[...], ...]
```

---

**Document Version:** 1.0  
**Last Updated:** 2026-12-15  
**SMK Firmware Version:** v1.0+
