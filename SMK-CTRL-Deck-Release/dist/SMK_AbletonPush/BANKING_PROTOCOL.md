# SMK-37 Custom Banking Protocol

## ⚠️ Important: This is NOT Standard MCU Protocol

The SMK-37 Ableton Push implementation uses a **custom 4-track banking system** optimized for the 2×4 groove box layout, NOT the standard Mackie Control Universal (MCU) protocol which uses 8-track banks.

---

## Overview

**Banking System:** Custom 4-track per bank  
**Total Visible Tracks:** 4 (matches groove box columns)  
**Scenes per Bank:** 2 (matches groove box rows)  
**Navigation:** Via Pads 8 & 16 (Scene Up/Down)  

---

## Banking Structure

### Bank Layout

```
BANK 1:
├─ Tracks 1-4
├─ Scenes: All available
└─ Faders 1-4: Control Tracks 1-4

BANK 2:
├─ Tracks 5-8
├─ Scenes: All available
└─ Faders 1-4: Control Tracks 5-8

BANK 3:
├─ Tracks 9-12
├─ Scenes: All available
└─ Faders 1-4: Control Tracks 9-12

BANK 4:
├─ Tracks 13-16
├─ Scenes: All available
└─ Faders 1-4: Control Tracks 13-16
```

### Maximum Configuration

- **Total Tracks:** 128 (Ableton limit)
- **Tracks per Bank:** 4 (custom SMK-37)
- **Total Banks:** 32
- **Visible Banks:** 1 at a time
- **Visible Tracks:** 4 at a time
- **Visible Scenes:** 2 at a time
- **Visible Clips:** 8 (2×4 groove box)

---

## Navigation - How Banking Works

### Bank Navigation Controls

**Pad 8 (Scene Up / CC 47):**
```
Press → Next Bank
Example: Bank 1 (Tracks 1-4) → Bank 2 (Tracks 5-8)
```

**Pad 16 (Scene Down / CC 55):**
```
Press → Previous Bank
Example: Bank 2 (Tracks 5-8) → Bank 1 (Tracks 1-4)
```

### Navigation Behavior

```
Pad 8 Sequence:
Tracks 1-4 → Tracks 5-8 → Tracks 9-12 → Tracks 13-16 → ... → Tracks 1-4 (wrap)

Pad 16 Sequence:
Tracks 1-4 ← Tracks 5-8 ← Tracks 9-12 ← Tracks 13-16 ← ... ← Tracks 1-4 (wrap)
```

### Real-World Example

**Scenario: 12-Track Project**

```
START: Bank 1 (Tracks 1-4 visible)
Faders 1-4 control: Track 1, Track 2, Track 3, Track 4

Press Pad 8 (Scene Up):
NOW: Bank 2 (Tracks 5-8 visible)
Faders 1-4 control: Track 5, Track 6, Track 7, Track 8

Press Pad 8 again (Scene Up):
NOW: Bank 3 (Tracks 9-12 visible)
Faders 1-4 control: Track 9, Track 10, Track 11, Track 12

Press Pad 8 again (Scene Up):
NOW: Wraps back to Bank 1 (Tracks 1-4 visible)
Faders 1-4 control: Track 1, Track 2, Track 3, Track 4
```

---

## Fader Behavior

### Fader Mapping Per Bank

**All Banks:**
- Fader 1 (Knob 1, CC 1): Controls Track Volume (Bank-dependent)
- Fader 2 (Knob 2, CC 2): Controls Track Volume (Bank-dependent)
- Fader 3 (Knob 3, CC 3): Controls Track Volume (Bank-dependent)
- Fader 4 (Knob 4, CC 4): Controls Track Volume (Bank-dependent)

### Volume Range

| CC Value | Ableton dB | Fader Position |
|----------|-----------|-----------------|
| 0 | -∞ | Min (off) |
| 64 | 0 dB | Center |
| 127 | +6 dB | Max |

### Fader Updates

When you navigate to a new bank:
1. **Pad 8/16 pressed** → Navigation command sent
2. **Session offset changes** → Mixer updates
3. **Faders 1-4 immediately control new 4 tracks**
4. **LED feedback updates** to reflect new track states

---

## Groove Box Integration

### Why 4-Track Banks?

The SMK-37 2×4 groove box has:
- **2 scenes** (vertical)
- **4 tracks** (horizontal)
- **8 clip slots** (2 × 4)

**Banking system matches this layout:**
- Each fader controls 1 clip column
- Banking lets you scroll through all tracks
- Scenes remain visible across banks

### Scene Navigation vs Bank Navigation

**Important Distinction:**

```
SCENE Navigation (Session View Scroll):
├─ Pad 5/13: Launch Scene 1 or 2
├─ Function: Launch all clips in a scene
└─ Effect: No bank/track change

BANK Navigation (Track Selection):
├─ Pad 8/16: Scroll to next/previous 4 tracks
├─ Function: Change which tracks are visible
└─ Effect: Faders 1-4 now control different tracks
```

---

## Comparison: MCU vs SMK-37 Custom Protocol

### Standard MCU Protocol

```
8 Tracks per Bank
├─ Faders: 8 (CC 7-14)
├─ Pots: 8 (CC 15-22)
├─ Buttons: 8 track buttons
├─ Navigation: Rotary encoder
└─ Total Visible: 8 tracks at once
```

### SMK-37 Custom Protocol

```
4 Tracks per Bank
├─ Faders: 4 (CC 1-4)
├─ Device Params: 4 (CC 5-8)
├─ Buttons: Pad 8/16 for banking
├─ Navigation: Pad-based
└─ Total Visible: 4 tracks at once (matches groove box)
```

### Key Differences

| Feature | MCU | SMK-37 |
|---------|-----|--------|
| **Tracks/Bank** | 8 | **4** |
| **Faders** | 8 | **4** |
| **Device Params** | None | **4 direct** |
| **Groove Box** | None | **2×4 built-in** |
| **Navigation Buttons** | Rotary encoder | **Pads 8/16** |
| **Bank Wrap-Around** | Optional | **Yes, automatic** |
| **LED Feedback** | Per-track | **Per-clip** |

---

## Implementation Details

### Session Offset Tracking

```python
# Current session offset
self._session._track_offset = 0  # Bank 1: Tracks 0-3
self._session._scene_offset = 0  # Always 0 (scenes always visible)

# After Pad 8 pressed
self._session._track_offset = 4  # Bank 2: Tracks 4-7
self._session._scene_offset = 0  # Still 0

# After Pad 8 pressed again
self._session._track_offset = 8  # Bank 3: Tracks 8-11
```

### Mixer Component Configuration

```python
# 4-track mixer (not 8)
self._mixer = MixerComponent(4, 4)

# Faders always map to current 4-track bank
for i in range(4):
    channel_strip = self._mixer.channel_strip(i)
    channel_strip.set_volume_control(self.track_faders[i])
```

### Navigation Logic

```python
# Pad 8 (Scene Up) = Next Bank
def on_scene_up_pressed():
    new_offset = (self._session._track_offset + 4) % 128
    self._session.set_offsets(new_offset, 0)

# Pad 16 (Scene Down) = Previous Bank
def on_scene_down_pressed():
    new_offset = (self._session._track_offset - 4) % 128
    self._session.set_offsets(new_offset, 0)
```

---

## Workflow Examples

### Example 1: 16-Track Mix

**Goal:** Mix tracks 1-16 using 4 faders

```
Session has 16 tracks

STEP 1: Mix Tracks 1-4
├─ Faders 1-4 control Tracks 1-4
├─ Adjust volumes as needed
└─ View clips in 2×4 grid

STEP 2: Move to Tracks 5-8
├─ Press Pad 8 (Scene Up)
├─ Now in Bank 2
├─ Faders 1-4 now control Tracks 5-8
└─ Adjust their volumes

STEP 3: Move to Tracks 9-12
├─ Press Pad 8 again
├─ Now in Bank 3
├─ Faders 1-4 now control Tracks 9-12
└─ Continue mixing

STEP 4: Move to Tracks 13-16
├─ Press Pad 8 again
├─ Now in Bank 4
├─ Faders 1-4 now control Tracks 13-16
└─ Finish mix
```

### Example 2: Switching Banks During Performance

```
PERFORMING: 8-Track Set

SONG 1: Use Tracks 1-4
├─ Pad 8/16 at Bank 1
├─ Launch clips via Pads 1-4, 9-12
└─ Mix with Faders 1-4

SONG 2: Switch to Tracks 5-8 (Different Instruments)
├─ Press Pad 8 → Bank 2 activated
├─ Faders 1-4 now control new 4 tracks
├─ Launch different clips
└─ No need to touch Ableton - seamless switch

SONG 3: Back to Tracks 1-4 (Reprise)
├─ Press Pad 16 → Back to Bank 1
├─ Faders 1-4 control original tracks again
└─ Smooth transition
```

### Example 3: Multi-Bank Parameter Tweaking

```
TWEAKING: Device Parameters Across Banks

STEP 1: Bank 1 - Adjust Reverb on Tracks 1-4
├─ Knobs 5-8 control Reverb parameters
├─ Select Reverb on Track 1
├─ Twist Knob 5 to adjust decay
└─ Sounds good

STEP 2: Bank 2 - Adjust EQ on Tracks 5-8
├─ Press Pad 8 → Switch to Bank 2
├─ Knobs 5-8 still available for device params
├─ Select EQ8 on Track 5
├─ Twist Knobs 5-8 to tweak EQ
└─ Perfect mix achieved
```

---

## Important Notes

### No MCU Compatibility

This is **NOT** MCU (Mackie Control Universal) compliant because:
1. ✗ Uses 4-track banks, not 8
2. ✗ Uses custom CC mapping (1-8 for volumes, 5-8 for params)
3. ✗ Navigation via pads, not rotary encoder
4. ✗ Integrated groove box, not separate

### Switching Between Banks

**Banks wrap around automatically:**
- At Bank 4 (Tracks 13-16), press Pad 8 → Back to Bank 1
- At Bank 1 (Tracks 1-4), press Pad 16 → Back to Bank 4 (or last bank)

### Scenes Always Visible

**Scenes do NOT change with banks:**
- Pad 8/16 only scroll tracks, not scenes
- Both scenes always remain visible
- Scene navigation is separate from bank navigation

---

## Technical Specifications

| Parameter | Value |
|-----------|-------|
| Faders Per Bank | 4 |
| Tracks Per Bank | 4 |
| Maximum Banks | 32 |
| Navigation Buttons | 2 (Pads 8, 16) |
| Scenes Per Bank | 2 (always) |
| Clips Per Bank | 8 (2×4) |
| Wrap-Around | Yes |
| Bank Jump Size | 4 tracks |

---

## Troubleshooting

### Faders Don't Change When Banking

**Check:**
1. Navigation command sent (Pad 8 or 16 pressed)
2. Session offset updated (check Ableton mixer)
3. MIDI port set to ARBI MIDI (Port 2)
4. Faders sending CC 1-4 on Channel 9

### Banks Don't Wrap Around

**Check:**
1. Script properly initialized
2. Session component has 128+ track capacity
3. Pad 8/16 generating navigation commands

### Wrong Tracks Controlled

**Check:**
1. Current bank position (which 4 tracks visible?)
2. Session offset value in mixer
3. Track numbering in Ableton (1-based, not 0-based)

---

## Migration from MCU

If you're familiar with MCU protocol and switching to SMK-37:

**MCU Habit:** Bank button cycles through 8-track banks  
**SMK-37:** Pad 8 cycles through 4-track banks

**MCU Habit:** 8 faders visible  
**SMK-37:** 4 faders visible (1 per groove box column)

**MCU Habit:** Extra fader for master  
**SMK-37:** Master control via mixer component (Ableton mixer)

---

## Future Extensions

### Possible Enhancements

1. **Bank Jump:** Direct bank selection via MIDI CC
2. **Bank Indicator:** LED display showing current bank
3. **Quick Banks:** Buttons to jump to specific banks
4. **Extended Parameter Mode:** More than 4 device params
5. **Custom Bank Size:** User-configurable banks (3, 4, 5, 6 tracks)

---

## Summary

The SMK-37 uses a **custom 4-track banking protocol** that is **NOT MCU-compatible**. This design optimizes the control surface for the 2×4 groove box layout while still providing access to all tracks via intuitive bank navigation using Pads 8 & 16.

**Key Points:**
- ✅ 4 tracks per bank (not 8)
- ✅ 4 faders (not 8)
- ✅ 4 device parameters included
- ✅ Automatic wrap-around banking
- ✅ Pad-based navigation
- ✅ 2×4 groove box always visible

---

**Version:** 1.0  
**Protocol:** SMK-37 Custom (Non-MCU)  
**Last Updated:** 2026-12-15  
**Status:** Production Ready
