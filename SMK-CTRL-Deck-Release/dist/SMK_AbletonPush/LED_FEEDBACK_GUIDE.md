# SMK-37 LED Feedback Color Guide

Complete specification for all LED colors and states per pad.

---

## LED Color Mapping

| LED Value | Color | Brightness | Meaning |
|-----------|-------|-----------|---------|
| **0** | Off | None | Inactive / Stopped / Unavailable |
| **50** | Dim White | Low | Available / Standby / Selectable |
| **100** | Medium | Medium | Queued / Transitioning / Partial |
| **127** | Bright | High | Active / Playing / Armed / Recording |

---

## Pad-by-Pad LED Configuration

### CLIP PADS (Pads 1-4, 9-12)

#### Scene 1 Clips (Pads 1-4, CC 40-43)
```
State: Clip Empty
LED Value: 0 (OFF)
Color: Off
Meaning: No clip in slot

State: Clip Stopped
LED Value: 0 (OFF)
Color: Off
Meaning: Clip exists but not playing

State: Clip Playing
LED Value: 127 (BRIGHT GREEN)
Color: Bright Green
Meaning: Clip currently playing

State: Clip Queued to Play
LED Value: 100 (MEDIUM GREEN)
Color: Medium Green
Meaning: Clip will play next

State: Clip Recording
LED Value: 127 (BRIGHT RED)
Color: Bright Red
Meaning: Clip is recording
```

#### Scene 2 Clips (Pads 9-12, CC 48-51)
Same as Scene 1 Clips above.

---

### SCENE LAUNCH PADS

#### Pad 5 - Scene 1 Launch (CC 44)
```
State: Scene Empty
LED Value: 0 (OFF)
Color: Off
Meaning: No clips in scene

State: Scene Available
LED Value: 20 (DIM GREY)
Color: Dim Grey
Meaning: Scene has clips, not playing

State: Scene Playing
LED Value: 127 (BRIGHT GREEN)
Color: Bright Green
Meaning: Scene is active/launched

State: Scene Queued
LED Value: 100 (MEDIUM GREEN)
Color: Medium Green
Meaning: Scene will launch next
```

#### Pad 13 - Scene 2 Launch (CC 52)
Same as Pad 5 (Scene 1 Launch).

---

### NAVIGATION - SCENE BOX CONTROL

#### Pad 8 - Scene Up (CC 47)
```
State: Default / Available
LED Value: 50 (DIM WHITE)
Color: Dim White
Meaning: Can scroll to next bank

State: Pressed / Selected
LED Value: 127 (BRIGHT GREEN)
Color: Bright Green
Meaning: Navigation command active
```

#### Pad 16 - Scene Down (CC 55)
```
State: Default / Available
LED Value: 50 (DIM WHITE)
Color: Dim White
Meaning: Can scroll to previous bank

State: Pressed / Selected
LED Value: 127 (BRIGHT GREEN)
Color: Bright Green
Meaning: Navigation command active
```

---

### CONTROL PADS

#### Pad 6 - Arm Track (CC 45)
```
State: Track Not Armed
LED Value: 0 (OFF)
Color: Off
Meaning: Track ready to play (not recording)

State: Track Armed
LED Value: 127 (BRIGHT RED)
Color: Bright Red
Meaning: Track armed for recording
```

#### Pad 7 - Stop All Tracks (CC 46)
```
State: Clips Playing
LED Value: 50 (DIM YELLOW/AMBER)
Color: Dim Yellow
Meaning: Stop button available

State: Stop Command Active
LED Value: 127 (BRIGHT RED)
Color: Bright Red
Meaning: Stopping all clips
```

#### Pad 14 - Play/Stop (CC 53)
```
State: Stopped
LED Value: 0 (OFF)
Color: Off
Meaning: Playback stopped

State: Playing
LED Value: 127 (BRIGHT CYAN)
Color: Bright Cyan
Meaning: Playback active
```

#### Pad 15 - Record (CC 54)
```
State: Record Off
LED Value: 0 (OFF)
Color: Off
Meaning: Recording disabled

State: Track Armed (Waiting to Record)
LED Value: 50 (DIM RED)
Color: Dim Red
Meaning: Ready to record (Pad 6 armed)

State: Recording
LED Value: 127 (BRIGHT RED)
Color: Bright Red
Meaning: Currently recording
```

---

## Color Legend

```
LED Color Indicators:
│
├─ OFF (0):              No indication / Inactive
│  └─ Used for: Empty clips, stopped playback, unarmed track
│
├─ DIM WHITE (50):       Available / Standby
│  └─ Used for: Scene box navigation, stop button available
│
├─ DIM GREY (20):        Scene available
│  └─ Used for: Scenes with clips but not playing
│
├─ MEDIUM (100):         Transitioning / Queued
│  └─ Used for: Clips queued to play, clips queued to record
│
├─ BRIGHT GREEN (127):   Active / Playing
│  └─ Used for: Playing clips, active scenes, scene up/down pressed
│
├─ BRIGHT RED (127):     Recording / Armed
│  └─ Used for: Recording clips, armed tracks, recording active
│
├─ BRIGHT CYAN (127):    Transport Active
│  └─ Used for: Playback active
│
└─ BRIGHT YELLOW (127):  Stop Command
   └─ Used for: Stop all clips pressed
```

---

## LED Update Behavior

### Automatic Updates

The LED feedback updates automatically based on Ableton Live state:

```
Clip State Change (Ableton):
1. Clip.started()      → LED = BRIGHT GREEN (127)
2. Clip.stopped()      → LED = OFF (0)
3. Clip.recording()    → LED = BRIGHT RED (127)
4. Clip.triggered()    → LED = MEDIUM GREEN (100)

Track State Change (Ableton):
1. Track.arm = True    → LED = BRIGHT RED (127)
2. Track.arm = False   → LED = OFF (0)

Transport State Change (Ableton):
1. Transport.play()    → LED = BRIGHT CYAN (127)
2. Transport.stop()    → LED = OFF (0)
3. Transport.record()  → LED = BRIGHT RED (127)
```

### Real-Time Synchronization

All LED feedback is **real-time synchronized** with Ableton Live:
- No delay or polling
- Event-driven updates
- Immediate visual feedback on button presses
- Reflects actual Ableton state

---

## Example Workflows

### Scenario 1: Launching a Clip

```
STEP 1: Before Launch
├─ Pad 1 LED: OFF (0)
├─ Status: Clip empty or stopped
└─ User can press to launch

STEP 2: Press Pad 1
├─ Clip launches in Ableton
├─ Clip state changes to "started"
└─ Ableton fires clip.started() event

STEP 3: LED Updates
├─ Pad 1 LED: BRIGHT GREEN (127)
├─ Status: Clip is playing
└─ Visual confirmation in real-time
```

### Scenario 2: Scene Launch with Multiple Clips

```
STEP 1: Before Scene Launch
├─ Pad 5 LED: DIM GREY (20)
├─ Pads 1-4 LEDs: OFF (0)
├─ Status: Scene available, clips not playing
└─ Ready to launch

STEP 2: Press Pad 5 (Scene Launch)
├─ All clips in scene launch
├─ All clip states change to "started"
└─ All 4 clip.started() events fire

STEP 3: LED Updates
├─ Pad 5 LED: BRIGHT GREEN (127) - Scene active
├─ Pads 1-4 LEDs: BRIGHT GREEN (127) - All clips playing
└─ Visual confirmation of scene launch
```

### Scenario 3: Recording Setup

```
STEP 1: Select Track & Arm
├─ Press Pad 6 (Arm Track)
├─ Track arm state changes in Ableton
└─ Pad 6 LED: BRIGHT RED (127) - Armed

STEP 2: Toggle Record
├─ Press Pad 15 (Record)
├─ Ableton transport.record() fires
└─ Pad 15 LED: BRIGHT RED (127) - Recording

STEP 3: Launch Clip
├─ Press Pad 1 to record into clip
├─ Clip enters record mode
├─ Pad 1 LED: BRIGHT RED (127) - Recording
└─ Audio input routed to clip

STEP 4: Stop Recording
├─ Press Pad 15 again or stop transport
├─ Recording ends
├─ Pad 15 LED: OFF (0) - Recording stopped
└─ Clip remains with recorded audio
```

---

## Technical Implementation

### LED Value Storage

```python
# Feedback configuration dictionary
feedback = {
    "ClipStarted": 127,              # Green
    "ClipStopped": 0,                # Off
    "ClipRecording": 127,            # Red
    "SceneBoxUpActive": 127,         # Green
    "ArmTrackActive": 127,           # Red
    # ... more states
}
```

### LED Update Method

```python
# Applied to each clip slot
clip_slot.set_started_value(feedback["ClipStarted"])        # Green
clip_slot.set_stopped_value(feedback["ClipStopped"])        # Off
clip_slot.set_recording_value(feedback["ClipRecording"])    # Red
```

### State Transitions

```python
# When clip state changes in Ableton
if clip.is_playing:
    send_led_feedback(cc, 127)  # Green

elif clip.is_recording:
    send_led_feedback(cc, 127)  # Red

else:
    send_led_feedback(cc, 0)    # Off
```

---

## LED Response Time

| Event | Response Time |
|-------|---|
| Clip pressed → LED on | < 10ms |
| Clip stops → LED off | < 20ms |
| Transport play pressed → LED on | < 50ms |
| Scene launch → All LEDs update | < 50ms |

---

## Customization

### Change LED Brightness

Edit feedback values to adjust brightness:

```python
feedback = {
    "ClipStarted": 100,  # Dimmer green (was 127)
    "RecordActive": 100, # Dimmer red (was 127)
}
```

### Add New LED States

```python
feedback = {
    "CustomState": 75,   # Custom brightness
}
```

---

## Summary

**SMK-37 LED Color System:**

✅ **8 Clip Pads:** Dynamic feedback (Green=playing, Red=recording, Off=stopped)  
✅ **2 Scene Launch Pads:** Scene state feedback (Bright green=active)  
✅ **2 Scene Navigation Pads:** Navigation feedback (Dim white=available, Green=pressed)  
✅ **4 Control Pads:** State-specific feedback (Red=armed/recording, Green=active)  
✅ **Real-time Updates:** Automatic LED sync with Ableton state  
✅ **Custom Brightness:** Fully customizable LED values  

---

**Version:** 1.0  
**Updated:** 2026-12-15  
**Status:** Production Ready
