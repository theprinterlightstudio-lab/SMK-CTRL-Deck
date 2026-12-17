# Ableton Push Custom Script for SMK-37

Professional Ableton Push emulation script for the SMK-37 CTRL Deck controller with scene triggering, groove box control, and velocity-based LED feedback.

## Features

### 🎛️ Scene & Clip Triggering
- **2x4 Groove Box Layout** - 8 clip triggers across 2 scenes
- **Scene 1 Clips** - Pads 1-4 (CC 40-43) trigger clips in Scene 1
- **Scene 2 Clips** - Pads 9-12 (CC 48-51) trigger clips in Scene 2
- **Velocity-Based Feedback** - LED colors respond to clip state (playing, stopped, recording)

### 🎚️ Transport & Navigation
- **Play/Pause** - Pad 14 (CC 53)
- **Record** - Pad 15 (CC 54)
- **Stop** - SEQ button (CC 73)
- **Return to Zero** - PATCH button (CC 70)
- **Rewind/Forward** - PARA/FX buttons (CC 71-72)

### 🔧 Scene Management
- **Scene Enable/Disable** - Pads 5 & 13 (CC 44, 52) launch scenes
- **Scene Navigation** - Pad 8 & 16 (CC 47, 55) for scene up/down
- **Stop All Clips** - Pad 7 (CC 46) stops all playback
- **Arm Track** - Pad 6 (CC 45) arms selected track for recording

### 💡 LED Feedback States

| State | LED Value | Color (RGB) |
|-------|-----------|------------|
| Clip Playing | 127 | Green |
| Clip Stopped | 0 | Off |
| Clip Recording | 127 | Red |
| Scene Available | 20 | Dim Green |
| Scene Triggered | 127 | Bright Green |
| Transport Active | 127 | Cyan |

## Installation

### Requirements
- Ableton Live 11 or later
- Python 3.6+ (included with Ableton)
- SMK-37 controller with ARBI MIDI firmware v1.0+

### Installation Steps

1. **Locate Ableton Remote Scripts Folder**
   - **Windows:** `C:\Users\[USERNAME]\AppData\Roaming\Ableton\Live [VERSION]\Remote Scripts\`
   - **macOS:** `~/Library/Preferences/Ableton/Live [VERSION]/Remote Scripts/`
   - **Linux:** `~/.config/Ableton/Live [VERSION]/Remote Scripts/`

2. **Copy Script to Remote Scripts**
   ```powershell
   # Windows (PowerShell)
   Copy-Item -Path ".\ableton_push_smk" -Destination $env:APPDATA\Ableton\Live 11.1\Remote Scripts\ -Recurse
   ```
   
   ```bash
   # macOS/Linux
   cp -r ableton_push_smk ~/Library/Preferences/Ableton/Live\ 11.1/Remote Scripts/
   ```

3. **Restart Ableton Live**
   - Close Ableton completely
   - Reopen Ableton Live
   - Script will appear in Control Surfaces

4. **Configure in Ableton**
   - Go to **Preferences → Link, Tempo, MIDI**
   - Under **Control Surfaces**, add new device
   - Select **Ableton Push SMK** from dropdown
   - Set Input: **ARBI MIDI (Port 2)**
   - Set Output: **ARBI MIDI (Port 2)**
   - **Important:** Always use Port 2, not Port 1
   - Enable Remote Control checkboxes

5. **Verify Connection**
   - SMK should show in MIDI input/output dropdowns
   - LED feedback should illuminate when clicking clips in Ableton

## MIDI Implementation

### Pad Layout (16 Pads Total)

```
╔════════════════════════════════════╗
║  SCENE 1 (Pads 1-4)                ║
║  P1(40) P2(41) P3(42) P4(43)       ║
║                                    ║
║  P5(44) P6(45) P7(46) P8(47)       ║
║  Scene1  Arm    StopAll  SceneUp   ║
║                                    ║
║  SCENE 2 (Pads 9-12)               ║
║  P9(48) P10(49) P11(50) P12(51)    ║
║                                    ║
║  P13(52) P14(53) P15(54) P16(55)   ║
║  Scene2  Play/Stop Record SceneDown║
╚════════════════════════════════════╝
```

### Transport Controls

| Control | Pad | CC | Function |
|---------|-----|----|-|
| Return Zero | PATCH | 70 | Go to song start |
| Rewind | PARA | 71 | Rewind 5 seconds |
| Forward | FX | 72 | Forward 5 seconds |
| Stop | SEQ | 73 | Stop playback |
| Play/Pause | P14 | 53 | Toggle play |
| Record | P15 | 54 | Toggle record |

### Track Navigation

| Control | Pad | CC | Function |
|---------|-----|----|-|
| Track Left | Knob 7 Left | 65 | Select previous track |
| Track Right | Knob 7 Right | 66 | Select next track |
| Scene Up | Pad 8 | 47 | Scroll scene up |
| Scene Down | Pad 16 | 55 | Scroll scene down |

## Configuration

### Customize LED Feedback

Edit `ableton_push_smk/__init__.py` and modify the `_setup_feedback_values()` method:

```python
self.feedback_values = {
    "ClipStarted": 127,        # Green (playing)
    "ClipStopped": 0,          # Off (stopped)
    "ClipRecording": 127,      # Red (recording)
    "SceneTriggered": 127,     # Scene active
    # ... more values
}
```

### Adjust Groove Box Size

Change `num_tracks` and `num_scenes` in `_build_session_control()`:

```python
num_tracks = 4   # Number of clips per scene
num_scenes = 2   # Number of scenes
```

## Troubleshooting

### Script Not Appearing in Control Surfaces
- **Check folder path** - Verify correct Ableton version folder
- **Restart Ableton** - Close completely, not just minimize
- **Check Python syntax** - Look for errors in Ableton's Error Console (Ctrl+Shift+E)
- **Verify file permissions** - Ensure read access to script folder

### LEDs Not Lighting Up
- **Check MIDI channels** - Firmware must send on channel 9 (0-indexed: channel 9)
- **Verify CC numbers** - Pads must send correct CC values (40-55)
- **Test MIDI monitor** - Use Ableton's built-in MIDI monitor to verify messages
- **Check velocity** - Ensure velocity > 0 for LED feedback

### Scene Clips Not Triggering
- **Verify clip grid** - Ensure clips exist in both scenes and tracks
- **Check channel 9** - SMK must send MIDI on channel 9
- **Review clip slots** - Empty clip slots should still respond to triggers
- **Test with clips** - Try dragging audio clips into the grid

## Advanced Features

### Velocity Sensitivity
The script responds to MIDI velocity values to provide real-time feedback:

- **Velocity 0** - Button released (LED off)
- **Velocity 1-63** - Button pressed (dim LED)
- **Velocity 64-127** - Button pressed with force (bright LED)

### Session Offset
The 2x4 groove box automatically handles multiple tracks/scenes:

- Use track navigation (Knob 7) to scroll through additional tracks
- Use scene navigation (Pad 8/16) to scroll through additional scenes
- Session remembers position when switching between modes

### Real-Time Clip State
LEDs update in real-time based on clip state:

```python
# From Ableton Live API
clip.state  # 0=stopped, 1=playing, 2=trigged_to_play
```

## Performance Tips

1. **Reduce number of tracks** - Fewer tracks = less CPU usage
2. **Disable unnecessary listeners** - Comment out unused feature listeners
3. **Use efficient MIDI mapping** - Map only needed controls
4. **Monitor CPU usage** - Use Ableton's built-in CPU meter

## Development

### File Structure
```
ableton_push_smk/
├── __init__.py          # Main script
├── README.md           # This file
├── INSTALL.md          # Installation guide
└── MIDI_SPEC.md        # Detailed MIDI specification
```

### Extending the Script

Add custom functionality by subclassing:

```python
class CustomAbletonPushSMK(AbletonPushSMK):
    def _init_mixer(self):
        super()._init_mixer()
        # Add custom mixer features
    
    def _build_session_control(self):
        super()._build_session_control()
        # Add custom session features
```

## References

- [Ableton Live Control Surface API](https://github.com/gluon/AbletonLive11_MIDIRemoteScripts)
- [MIDI CC Reference](https://www.midi.org/specifications-old)
- [SMK-37 ARBI MIDI Firmware](../README.md)
- [CSS SideshowFX Reference Implementation](../css_sideshowfx/)

## License

This script is provided as part of the ARBI MIDI firmware project. Use for personal and commercial purposes with proper attribution.

## Support

For issues or feature requests:
1. Check the Troubleshooting section above
2. Review Ableton's Error Console for Python errors
3. Test MIDI connectivity with MIDI monitor
4. Verify firmware version matches requirements

---

**Version:** 1.0.0  
**Last Updated:** 2026-12-15  
**Compatible with:** Ableton Live 11.0+
