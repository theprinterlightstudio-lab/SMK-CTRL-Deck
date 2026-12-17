# Quick Start - Ableton Push SMK-37

Get the Ableton Push custom script running in 5 minutes.

## 1. Prerequisites ✓

Before you start, verify you have:
- ✓ Ableton Live 11 or later
- ✓ SMK-37 controller connected
- ✓ ARBI MIDI firmware v1.0+
- ✓ Python 3.6+ (included with Ableton)

**Check SMK Firmware:**
1. Hold **GLOBE** button on SMK
2. Rotate **KNOB BANK (Knob 7)**
3. Display should show **"ABLETON PUSH"** mode
4. If not, [update firmware first](../README.md)

## 2. Install Script (Windows)

### Option A: Automatic (Easiest)

```powershell
# 1. Open PowerShell as Administrator
# 2. Navigate to project folder
cd "G:\FM1 Emulated\FM1 Dev\FM1 MPE\SMK37\ARBI-MIDI-CTRL"

# 3. Run installation script
.\install-ableton.ps1
```

**Output:** Script should copy to Ableton folder and show:
```
✓ Script copied to Remote Scripts
✓ Ableton version: 11.1 (detected)
✓ Ready to restart Ableton
```

### Option B: Manual

1. **Find your Ableton Remote Scripts folder:**
   - Press `Windows Key` + `R`
   - Paste: `%APPDATA%\Ableton\Live 11.1\Remote Scripts\`
   - Click OK (adjust version number as needed)

2. **Copy script folder:**
   - Copy `ableton_push_smk` folder
   - Paste into Remote Scripts folder
   - You should see: `Remote Scripts/ableton_push_smk/__init__.py`

3. **Restart Ableton Live**
   - Close Ableton completely
   - Reopen Ableton Live

## 3. Configure in Ableton

### Add Control Surface

1. **Open Preferences**
   - Ctrl+Comma (or Cmd+,)
   - Go to **Link, Tempo, MIDI**

2. **Add Control Surface**
   - Under "Control Surfaces", click **[+]** button
   - Wait for dropdown
   - Select **"Ableton Push SMK"**

3. **Set MIDI Ports**
   - Input: **ARBI MIDI (Port 2)**
   - Output: **ARBI MIDI (Port 2)**
   - **Important:** Use Port 2, not Port 1
   - Both should enable automatically

4. **Enable Remote Control**
   - ✓ Check "Track" under Remote Controls
   - ✓ Check "Device" (optional, for device control)
   - ✓ Check "Mixer" (optional, for mixer control)

5. **Click OK and restart Ableton**

### Verify Connection

After restart, you should see:
- SMK-37 listed under Control Surfaces ✓
- Status shows "Connected" or green indicator
- Pads illuminate when you press them

## 4. Test Clip Triggering

### Create a Test Session

1. **Create a new clip**
   - Click on a clip slot (intersection of track + scene)
   - Double-click to create audio clip
   - Or drag audio file into clip slot

2. **Arm recording** (optional)
   - Click track name on left
   - Check "Arm" checkbox
   - Pads now record audio

3. **Press a pad on SMK**
   - Use Pads 1-4 (Scene 1)
   - LED should illuminate (green for playing)
   - Clip should play in Ableton

4. **Try scene launch**
   - Press Pad 5 (Scene 1 launch)
   - All clips in Scene 1 should launch together
   - Scene indicator lights up

## 5. Control Reference

### Quick Commands

| Action | Control | Pad |
|--------|---------|-----|
| **Play Clip 1** | Press Pad 1 | P1 |
| **Play Scene 1** | Press Pad 5 | P5 |
| **Stop All** | Press Pad 7 | P7 |
| **Record** | Press Pad 15 | P15 |
| **Play/Pause** | Press Pad 14 | P14 |
| **Return to Start** | Press PATCH | - |
| **Next Track** | Rotate Knob 7 Right | K7 → |
| **Previous Track** | Rotate Knob 7 Left | K7 ← |

### Pad Layout Reference

```
Row 1 (Pads 1-8):
┌─────────────────────────────────────┐
│ P1  P2  P3  P4 | P5   P6   P7  P8   │
│ C1  C2  C3  C4 | Sc1  Arm  Stop Up  │
└─────────────────────────────────────┘

Row 2 (Pads 9-16):
┌─────────────────────────────────────┐
│ P9  P10 P11 P12 | P13  P14  P15 P16  │
│ C5  C6  C7  C8  | Sc2  Play  Rec Dn  │
└─────────────────────────────────────┘

Legend:
C1-C8: Clip triggers (Scenes 1-2)
Sc1,2: Scene launch buttons
Arm: Arm track for recording
Stop: Stop all clips
Up/Dn: Scene navigation
Play: Play/Pause toggle
Rec: Toggle record mode
```

## 6. Common Issues

### Script Not Appearing in Control Surfaces

**Problem:** Dropdown empty or "Ableton Push SMK" not listed

**Solution:**
1. Close Ableton completely (not minimize)
2. Check folder: `%APPDATA%\Ableton\Live 11.1\Remote Scripts\ableton_push_smk\`
3. Verify `__init__.py` exists
4. Reopen Ableton
5. Check Error Console: Ctrl+Shift+E
   - Look for red error messages
   - If errors, check Python syntax

### LEDs Not Lighting Up

**Problem:** Pads don't illuminate when pressed

**Solution:**
1. Test MIDI connection:
   - Open Preferences → Link, Tempo, MIDI
   - Toggle any control on SMK
   - Check "In:" light flashes blue
   - Check "Out:" light flashes blue
2. Verify MIDI channels:
   - SMK must send on Channel 9
   - Firmware default is Channel 9
3. Check Control Surface status:
   - Should show green indicator or "Connected"
   - If not, disable and re-enable

### Clips Don't Trigger

**Problem:** Pressing pads doesn't launch clips

**Solution:**
1. Verify clips exist:
   - Create new clip in first track, first scene
   - Drag audio file into clip slot
2. Check clip slot selection:
   - Click clip slot in Ableton (should highlight)
   - Press Pad 1
   - Clip should launch
3. Verify MIDI routing:
   - Preferences → Link, Tempo, MIDI
   - Check both Input and Output set to SMK-37

## 7. Next Steps

### Learn More
- Read [README.md](README.md) for full feature list
- Read [MIDI_SPEC.md](MIDI_SPEC.md) for detailed control mapping
- Review [DAW_MODE_FIX.md](../DAW_MODE_FIX.md) for protocol cycling

### Customize
- Edit `__init__.py` to change pad mappings
- Adjust LED feedback values for different colors
- Add more scenes or tracks

### Integrate with Workflow
- Create macro controls for your most-used parameters
- Set up custom clip names on SMK display
- Use grooves and variations

## 8. Getting Help

### Check Error Console
1. Ctrl+Shift+E (Error Console)
2. Look for red error messages
3. Copy error text
4. Search [Ableton Live Documentation](https://www.ableton.com/answers/)

### Verify Firmware
Check that SMK firmware supports ABLETON PUSH mode:
```
1. Hold GLOBE button
2. Rotate KNOB BANK (Knob 7)
3. Watch display: should cycle through modes
4. Must see "ABLETON PUSH" in list
5. If not: Update firmware with .\build-wsl.bat
```

### Test MIDI Directly
Use a MIDI monitor to verify message routing:
1. Preferences → Link, Tempo, MIDI
2. Enable "In:" and "Out:" indicators
3. Press SMK pad
4. Should see blue flash on "In:" indicator
5. When clip plays, blue flash on "Out:" indicator

## Workflow Tips

### Faster Clip Launching
1. Create clips in sequential tracks (1, 2, 3, 4)
2. Use Pads 1-4 for quick 1-shot launches
3. Use Pad 5 to launch entire Scene at once

### Live Performance
1. Set 2-3 scenes of different tempos
2. Use Pad 8/16 to scroll between scenes
3. Use Pad 7 to emergency stop all clips
4. Use Pad 15 to toggle record on-the-fly

### Session Recording
1. Create clips with audio input
2. Arm track with Pad 6
3. Toggle record with Pad 15
4. Press Pad 1-4 to launch recording into clips

---

**Version:** 1.0  
**Last Updated:** 2026-12-15  
**Estimated Setup Time:** 5 minutes
